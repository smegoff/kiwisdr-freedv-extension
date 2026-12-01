#!/usr/bin/env bash
# Restore a package backup made by deploy-decoder-release.sh, not guest networking.
set -euo pipefail
src=${1:?usage: restore-decoder-package.sh /root/freedv-rollbacks/pre-vX.Y.Z-TIMESTAMP [--check]}
[[ $EUID == 0 && $(realpath -e "$src") == "$src" &&
   $src =~ ^/root/freedv-rollbacks/pre-v[0-9]+\.[0-9]+\.[0-9]+-[0-9]{8}T[0-9]{6}Z$ &&
   $(stat -c %u:%a "$src") == 0:700 ]] || exit 2
for file in freedv-decoder reporter.py freedv-decoder.service freedv-reporter.service config/decoder.env config/reporter.env; do
  [[ -s $src/$file ]] || { echo "Incomplete backup: $file" >&2; exit 2; }
done
if [[ ${2:-} == --check ]]; then echo "Package rollback files verified"; exit; fi
[[ $# == 1 ]] || exit 2
# A downgrade while a listener is using the decoder is not a safe manual operation.
metrics=$(wget -q -T 3 -O- http://127.0.0.1:8074/metrics || true)
if [[ -n $metrics ]]; then grep -qx 'freedv_sessions 0' <<< "$metrics" || exit 3; fi
systemctl stop freedv-decoder.service freedv-reporter.service
saved=$(mktemp -d /root/freedv-rollbacks/replaced-XXXXXXXX)
install -m 0755 "$src/freedv-decoder" /usr/local/bin/freedv-decoder
install -m 0755 "$src/reporter.py" /opt/freedv-reporter/reporter.py
for unit in freedv-decoder.service freedv-reporter.service; do
  install -m 0644 "$src/$unit" "/etc/systemd/system/$unit"
done
check=/usr/local/libexec/freedv-verify-link.py
if [[ -f $src/verify-link.py ]]; then install -D -m 0644 "$src/verify-link.py" "$check"; else rm -f "$check"; fi
restore_tree() {
  if [[ -e $2 ]]; then mv -T "$2" "$saved/$1"; fi
  if [[ -d $src/$1 ]]; then cp -a "$src/$1" "$2"; fi
}
restore_tree config /etc/freedv-decoder
restore_tree dashboard-assets /usr/local/share/freedv-dashboard
restore_tree public-dashboard-assets /usr/local/share/freedv-public-dashboard
systemctl daemon-reload
systemctl start freedv-decoder.service freedv-reporter.service
for i in {1..35}; do
  health=$(wget -q -T 3 -O- http://127.0.0.1:8074/healthz || true)
  if [[ $health == *'"kiwi_connected":true'* && $health == *'"status":"ok"'* ]] &&
      systemctl is-active --quiet freedv-reporter; then echo "$health"; exit 0; fi
  sleep 1
done
echo "Rollback health gate failed. Use the matching guest snapshot and Kiwi configuration." >&2
exit 5
