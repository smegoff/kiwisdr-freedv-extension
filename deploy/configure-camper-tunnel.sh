#!/usr/bin/env bash
# Run as root on each endpoint. Exchange only the public keys using trusted SSH.
set -eu
umask 077
dir=/etc/wireguard/freedv-link
config=/etc/wireguard/wg-freedv.conf
[[ $EUID == 0 ]] || exit 2
install -d -m 0700 "$dir"
if [[ ${1:-} == public-key ]]; then
  if [[ ! -e $dir/private ]]; then (set -C; wg genkey > "$dir/private"); fi
  wg pubkey < "$dir/private"
  exit
fi
[[ $# == 5 && -s $dir/private && ! -e $config ]] || {
  echo 'usage: public-key | kiwi|decoder LOCAL_TUNNEL_IP PEER_TUNNEL_IP PEER_LAN_IP PEER_PUBLIC_KEY (fresh configuration only)' >&2; exit 2;
}
role=$1 local_ip=$2 peer=$3 lan=$4 pub=$5
[[ $role == kiwi || $role == decoder ]] || exit 2
[[ $pub =~ ^[A-Za-z0-9+/]{43}=$ ]] || exit 2
python3 - "$local_ip" "$peer" "$lan" <<'PY'
import ipaddress, sys
addresses = [ipaddress.IPv4Address(x) for x in sys.argv[1:]]
private = [ipaddress.ip_network(n) for n in ('10.0.0.0/8','172.16.0.0/12','192.168.0.0/16')]
if len(set(addresses)) != 3 or not all(any(a in n for n in private) for a in addresses):
    raise SystemExit('use three distinct RFC1918 IPv4 addresses')
PY
ip link show wg-freedv >/dev/null 2>&1 && { echo "interface already exists" >&2; exit 2; }
command -v iptables >/dev/null
stage=$(mktemp "$dir/config.XXXXXX")
trap 'rm -f "$stage"' EXIT
{
  echo '[Interface]'
  echo "Address = $local_ip/32"
  printf 'PrivateKey = '; cat "$dir/private"
  if [[ $role == kiwi ]]; then
    echo 'ListenPort = 51874'
    echo "PreUp = iptables -I INPUT 1 -p udp --dport 51874 ! -s $lan -j DROP"
    echo "PostDown = iptables -D INPUT -p udp --dport 51874 ! -s $lan -j DROP"
  fi
  echo 'PostUp = iptables -I FORWARD 1 -i %i -j DROP; iptables -I INPUT 1 -i %i -j DROP'
  echo 'PreDown = iptables -D FORWARD -i %i -j DROP; iptables -D INPUT -i %i -j DROP'
  if [[ $role == kiwi ]]; then
    allow="-i %i -s $peer -d $local_ip -p tcp --dport 8073 -j ACCEPT"
  else
    allow="-i %i -s $peer -d $local_ip -p tcp --sport 8073 -m conntrack --ctstate ESTABLISHED -j ACCEPT"
  fi
  echo "PostUp = iptables -I INPUT 1 $allow"
  echo "PreDown = iptables -D INPUT $allow"
  echo '[Peer]'
  echo "PublicKey = $pub"
  echo "AllowedIPs = $peer/32"
  if [[ $role == decoder ]]; then echo "Endpoint = $lan:51874"; fi
} > "$stage"
ln "$stage" "$config"
echo "Staged wg-freedv; start and test before enabling at boot."
