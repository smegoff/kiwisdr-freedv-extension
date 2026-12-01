# Private camper transport

Kiwi listeners still use the normal receiver or Kiwi proxy. Only the
decoder-to-Kiwi audio and control link changes. A separate decoder uses a
point-to-point WireGuard link; a local decoder can use numeric loopback.
The service checks the OS route and refuses a plain Ethernet route. It
does not fall back to sending a receiver password over the LAN.

## Configure a separate guest

1. Take a decoder snapshot, copy and verify the Kiwi configuration, and retain
   the exact working Kiwi binary. A configuration archive is **not** a bootable
   microSD recovery card. Use an idle maintenance window.
2. Check that WireGuard, `wg-quick`, `iptables`, Python 3 and `ip` are
   available on both systems and supported by the host kernel. Choose two
   unused RFC1918 tunnel addresses which do not overlap other routes. Do not
   change the default route. Use an existing authenticated SSH connection for setup.
3. As root on each endpoint run `bash deploy/configure-camper-tunnel.sh public-key`.
   Only the **public** keys are exchanged. The helper refuses to replace an
   existing interface configuration. On the Kiwi run:

   ```sh
   bash deploy/configure-camper-tunnel.sh kiwi KIWI_TUNNEL_IP GUEST_TUNNEL_IP GUEST_LAN_IP GUEST_PUBLIC_KEY
   ```

   On the guest run:

   ```sh
   bash deploy/configure-camper-tunnel.sh decoder GUEST_TUNNEL_IP KIWI_TUNNEL_IP KIWI_LAN_IP KIWI_PUBLIC_KEY
   ```

4. Start `wg-quick@wg-freedv` on both endpoints. From the guest, verify
   `wget -qO- http://KIWI_TUNNEL_IP:8073/status` and
   `python3 deploy/verify-camper-link.py --source-for KIWI_TUNNEL_IP`.
   The latter must return the guest tunnel IP. Allow UDP 51874 **only from the
   guest to the Kiwi** if the local firewall requires it. No inbound guest
   service or router port forwarding is required. Enable both tunnel units at boot.
5. Set Kiwi `freedv.decoder_ip` to the guest tunnel IP, and decoder
   `FREEDV_KIWI_HOST` and `FREEDV_KIWI_TUNNEL_SOURCE` to the Kiwi and guest
   tunnel IPs, respectively. For the one-shot workflow, `--decoder-ip` is
   the management address, `--decoder-ssh` its trusted SSH target and
   `--kiwi-ip` the Kiwi tunnel address. The installer derives the Kiwi allowlist
   entry from the guest's verified WireGuard route. Keep dashboard access
   rules unchanged. Test the browser reference before reopening the receiver.

## Recovery

- If only the codec regresses, keep the secure link. Restore the **previous
  package and its matching units, Reporter client, configuration and dashboard
  assets** from the directory printed by the atomic installer. At zero sessions,
  run `bash tools/restore-decoder-package.sh /root/freedv-rollbacks/pre-vX.Y.Z-TIMESTAMP --check`,
  then repeat without `--check` to restore. The old binary
  must still resolve its original `librade` (`ldd`); do not redirect a global
  library symlink to roll back. Confirm the previous release in `/healthz`.
- For full rollback, stop the decoder guest and restore the immediate
  **pre-change** snapshot. On the Kiwi restore the matching pre-tunnel
  `kiwi.json` and activate the previous verified release with
  `bash tools/rollback-kiwi-release.sh PREVIOUS_RELEASE`. If reverting the
  tunnel, disable and stop its unit on the Kiwi after moving the decoder back.
  Start the guest; verify root HTML, `/status`, decoder `/healthz`, then a
  browser reference. Rolling back the guest alone cannot revert Kiwi settings.

## Administrative tools

The Windows Proxmox scripts require HTTPS, a certificate matching the
hostname, and a trusted certificate chain. Verify the cluster CA fingerprint
out of band before importing it into the Windows trust store. They do not
skip TLS checks or pass authentication material on a curl command line.
The Windows Kiwi backup helper expects a loaded Pageant key and a pinned
Kiwi SSH host key.
