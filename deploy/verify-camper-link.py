"""Service preflight: no camper traffic over an unencrypted LAN route."""
import argparse
import ipaddress
import json
import os
import subprocess


def source_for(host, route_info, link_info):
    peer = ipaddress.ip_address(host)
    if peer.is_loopback:
        return str(peer)
    route, = route_info(str(peer))
    device = route["dev"]
    link, = link_info(device)
    if link.get("linkinfo", {}).get("info_kind") != "wireguard":
        raise ValueError("route is not WireGuard; use the Kiwi tunnel address")
    return str(ipaddress.ip_address(route["prefsrc"]))


def ip(*args):
    return json.loads(subprocess.check_output(["ip", "-j", *args], timeout=5))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-for", metavar="KIWI_IP")
    args = parser.parse_args()
    try:
        host = args.source_for or os.environ["FREEDV_KIWI_HOST"]
        src = source_for(host, lambda h: ip("route", "get", h),
                         lambda d: ip("-d", "link", "show", "dev", d))
        if args.source_for:
            print(src)
        elif not ipaddress.ip_address(host).is_loopback and src != os.getenv("FREEDV_KIWI_TUNNEL_SOURCE"):
            raise ValueError("FREEDV_KIWI_TUNNEL_SOURCE must match the WireGuard source")
    except (KeyError, OSError, ValueError, subprocess.SubprocessError) as exc:
        raise SystemExit(f"camper link preflight failed: {exc}")
