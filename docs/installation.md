# Installation

This manual guide installs the receive-only FreeDV framework as two components:
a private Debian 11 or Debian 12 decoder guest and a versioned KiwiSDR firmware overlay. It is
written for Kiwi extension `0.1.46`, decoder service `0.1.40`, and KiwiSDR
upstream commit `c40ecb471dced33689e335689f8ffd35a54f47fa`.

> [!IMPORTANT]
> The validated reference deployment is a standard AM335x KiwiSDR plus an
> external Proxmox VM or unprivileged LXC. It is not an AI-64 installation.
> Select the external decoder path and keep all Codec2/RADEV1 processing in
> the decoder guest.

For a guided install with the same backup, zero-listener and automatic rollback
gates, use [the one-shot installer](one-shot-installer.md). This page remains
the detailed manual and troubleshooting reference.

The supplied automation requires site-specific addresses, VMID, storage,
template, MAC address and SSH host key as explicit parameters. The Proxmox
guest number used by one installation has no protocol significance.

## 1. Prerequisites

- A KiwiSDR running firmware 1.902 with 12 kHz receiver audio channels.
- Root SSH and Admin access to the Kiwi.
- Debian 11 or Debian 12 on the Kiwi host.
- A private Debian 11 or Debian 12 LXC/VM with at least 2 vCPU, 2 GB RAM and
  16 GB disk.
- The decoder guest must be able to connect outbound to the Kiwi TCP port
  (normally 8073). No inbound decoder port or public port-forward is needed.
- A supported Kiwi backup microSD, a verified streamed configuration archive,
  and a snapshot or backup of the decoder guest are strongly recommended.
- A clean checkout of this repository on both the decoder guest and the Kiwi,
  or a secure way to copy the checkout to each host.

The software rollback protects against a bad extension binary or configuration
change. It does not recover failed eMMC, a damaged bootloader or hardware. See
[rollback.md](rollback.md) before changing the receiver.

## 2. Back up before installation

Use **Admin > Backup > Click to write backup SD card** and remove and label the
completed card after the Kiwi is powered down. From the management workstation,
record the Kiwi's verified SSH host-key fingerprint, then run:

```powershell
$secure = Read-Host 'Kiwi root password' -AsSecureString
$env:KIWI_PASSWORD = [Net.NetworkCredential]::new('', $secure).Password
try {
    .\tools\backup-kiwi.ps1 -Kiwi '<kiwi-address>' `
        -KiwiHostKey 'SHA256:<verified-host-key>' `
        -BackupDestination '<optional-independent-storage-label>'
} finally {
    Remove-Item Env:KIWI_PASSWORD -ErrorAction SilentlyContinue
}
```

Confirm that the resulting ignored `backups/kiwi-config-*/` directory contains
`kiwi.config.tgz`, `manifest.json` and a matching SHA-256 file. Structurally
inspect the archive with `tar -tzf` before continuing. Snapshot the decoder
guest immediately before installing or upgrading its service.

Do not build or restart the Kiwi while it has active listeners. Check
`users=0` twice, at least ten seconds apart, before CPU-intensive build work and
again before candidate activation.

## 3. Create the decoder guest

Choose either a full Debian 11/12 VM or an unprivileged Debian 11/12 LXC. Debian 12 is the
preferred new-guest baseline; Debian 11 is supported. A VM gives
stronger kernel isolation and is a good default when the Proxmox host has ample
resources. An LXC has less overhead and is the form used by the current tested
deployment. The reasons, trade-offs, resource sizing, Proxmox VM wizard steps,
network rules and operating procedure are in
[external-decoder-vm.md](external-decoder-vm.md).

For the original Proxmox LXC layout, `deploy/provision-lxc.ps1` creates an
unprivileged, autostarting guest. The script deliberately requires the Proxmox
password through a temporary environment variable:

```powershell
$secure = Read-Host 'Proxmox root password' -AsSecureString
$env:PVE_PASSWORD = [Net.NetworkCredential]::new('', $secure).Password
try {
    .\deploy\provision-lxc.ps1 -Api 'https://<proxmox>:8006/api2/json' `
        -Node '<node>' -Vmid 200 -Storage '<storage>' `
        -Template '<storage>:vztmpl/debian-12-standard_<version>_amd64.tar.zst' `
        -Mac '<locally-administered-mac>'
} finally {
    Remove-Item Env:PVE_PASSWORD -ErrorAction SilentlyContinue
}
```

Choose an unused Proxmox VMID in place of the example `200`. Before running it,
inspect the Debian template, storage pool, bridge, fixed MAC and TLS policy.
Reserve the resulting MAC in DHCP, start the
guest and make sure its address remains stable. A local DNS or mDNS name is
optional; a fixed private address is simpler for the Kiwi source-address check.

If you create a full VM instead, complete the Debian and QEMU guest-agent setup
in [external-decoder-vm.md](external-decoder-vm.md), then continue with the
same decoder installation below. The application, secret, camper protocol and
acceptance tests are identical for a VM and an LXC.

The separately documented
[BeagleBone AI-64 local option](ai64-local-decoder.md) uses the same service
over loopback when the Kiwi cape is already running on John's supported AI-64
platform. Do not substitute those instructions for this production VM/LXC
path until physical AI-64 CPU, thermal, RF and live-speech acceptance passes.

## 4. Install the decoder service

Clone the repository using a deploy key or copy a verified checkout to the
guest. Do not embed a GitHub token in the clone URL or shell history.

```bash
sudo apt-get update
sudo apt-get install -y git curl
sudo install -d -o "$USER" -g "$USER" /opt/kiwi-freedv
git clone git@github.com:smegoff/kiwisdr-freedv-extension.git /opt/kiwi-freedv
sudo /opt/kiwi-freedv/deploy/build-radae.sh
sudo /opt/kiwi-freedv/deploy/install-decoder.sh /opt/kiwi-freedv
```

`build-radae.sh` pins and installs the official V1-only portable C library plus
its FARGAN/Opus dependency. It does not enable RADEV1. Skip that command only
for a legacy-Codec2-only installation; CMake will then build the daemon without
the optional adapter and the Kiwi RADEV1 switch must remain off.

The installer adds the remaining Debian build dependencies, including FFTW3,
builds the C++17 daemon in Release mode, installs the versioned dashboard
assets and Reporter Python environment, creates the unprivileged `freedv`
service account and installs both systemd units. It enables the units but
deliberately does not start them until configuration and tests pass.

The installer checks Codec2 capabilities rather than relying on the Debian
release name. Debian 11's packaged Codec2 is normally too old for the complete
700E and reliable-text API, so the pinned Codec2 1.2.0 source is built and
installed under `/usr/local`. Debian 12 normally uses its packaged library.

The dashboard has no application login. Restrict its TCP 8076 listener to the
trusted management CIDR with the Proxmox or host firewall before starting it.
The separate spectator listener defaults off and to loopback; do not change its
bind address when using a same-guest HTTPS reverse proxy.

For an in-place upgrade, `tools/deploy-decoder-release.sh` records the previous
decoder, Reporter client, units, configuration and Python package set, then
restores them automatically if health checks fail. A Reporter-only release can
retain the existing decoder health version using the optional third argument,
for example `deploy-decoder-release.sh /opt/kiwi-freedv-v0-1-46 v0.1.40 0.1.40`.

Generate one 256-bit shared secret. Store the same 64 hexadecimal characters on
the guest and Kiwi, but never commit, paste into an issue, or print the value in
logs:

```bash
openssl rand -hex 32
sudoedit /etc/freedv-decoder/decoder.env
```

Set these decoder values:

```dotenv
FREEDV_SHARED_SECRET=<64-hex-character-secret>
FREEDV_KIWI_HOST=<kiwi-tunnel-address>
FREEDV_KIWI_TUNNEL_SOURCE=<decoder-tunnel-address>
FREEDV_KIWI_PORT=8073
FREEDV_KIWI_PASSWORD=<optional-Kiwi-receiver-password>
FREEDV_HEALTH_PORT=8074
FREEDV_DASHBOARD_ENABLED=1
FREEDV_DASHBOARD_BIND=0.0.0.0
FREEDV_DASHBOARD_PORT=8076
FREEDV_DASHBOARD_ASSET_DIR=/usr/local/share/freedv-dashboard/current
FREEDV_DASHBOARD_HISTORY_SECONDS=600
FREEDV_DASHBOARD_WATERFALL_FPS=10
FREEDV_PUBLIC_DASHBOARD_ENABLED=0
FREEDV_PUBLIC_DASHBOARD_BIND=127.0.0.1
FREEDV_PUBLIC_DASHBOARD_PORT=8077
FREEDV_PUBLIC_DASHBOARD_ASSET_DIR=/usr/local/share/freedv-public-dashboard/current
FREEDV_PUBLIC_DASHBOARD_MAX_CLIENTS=16
FREEDV_DIAGNOSTIC_CAPTURE_SECONDS=60
FREEDV_ENABLE_RADE=0
```

Remote installations require an encrypted camper path **before** running the
one-shot installer; see [Private camper transport and rollback](secure-camper.md).
Use the Kiwi's tunnel address for audio, the guest's tunnel address for Kiwi's
decoder allowlist, and its normal management address for SSH. Set
`FREEDV_KIWI_TUNNEL_SOURCE` to the guest's tunnel address. The dashboard
remains private; do not forward its ports through your router.

`FREEDV_KIWI_PASSWORD` is the ordinary receiver password used by the Kiwi Web
connection, not the Kiwi root or Admin password. Leave it empty when the
receiver connection does not require one. Preserve the file as
`root:freedv 0640`.

Leave `/etc/freedv-decoder/reporter.env` disabled for initial acceptance:

```dotenv
FREEDV_REPORTER_ENABLED=0
FREEDV_REPORTER_URL=https://qso.freedv.org
```

Build-time smoke tests confirm that all advertised libcodec2 mode identifiers
can be opened and reset. When the RADE library is present, generate and decode
a reference waveform before enabling it:

```bash
ctest --test-dir /opt/kiwi-freedv/build --output-on-failure
sudo rade_modulate_wav -v 0 /usr/local/share/freedv-rade/voice.wav \
    /tmp/radev1-reference.wav
/opt/kiwi-freedv/build/freedv-rade-reference-test /tmp/radev1-reference.wav
sudo /opt/kiwi-freedv/tools/test-radev1-load.sh /opt/kiwi-freedv 8 20
sudo systemctl start freedv-decoder.service freedv-reporter.service
sudo systemctl --no-pager --full status freedv-decoder.service freedv-reporter.service
curl --fail http://127.0.0.1:8074/healthz
curl --fail http://127.0.0.1:8074/metrics
```

The health endpoint intentionally binds to loopback. The decoder should show a
Kiwi monitor connection but zero sessions until a browser starts FreeDV.

Allow TCP 8076 only from the configured management CIDR. There is no dashboard
login, so every host admitted by that rule can view diagnostics. Do not expose
it to the public internet and do not open port 8074. Then open
`http://freedv-decoder.local:8076/` or use the guest's private address. Full
operation and security notes are in [dashboard.md](dashboard.md).

Kiwi extension 0.1.38 also shows **Decoder diagnostics (LAN)** beside the
dropped-frame counter when the receiver page was opened through loopback, an
RFC1918 address or a `.local` hostname. It deliberately omits the link on
John's public Kiwi reverse proxy. This is only a convenient link: firewall TCP
8076 restrictions remain the security boundary.

After local acceptance, the optional sanitized spectator page can be enabled
on loopback port 8077 and placed behind a separately configured HTTPS edge.
Do not add a direct firewall rule for 8077. See
[Public FreeDV signal monitor](public-dashboard.md) for the allowlisted API,
Nginx template and publication gate.

## 5. Prepare and build the Kiwi overlay

On the Kiwi, clone John Seamons' source at the exact supported commit and place
this repository at `/root/kiwi-freedv`:

```bash
git clone https://github.com/jks-prv/KiwiSDR.git /root/KiwiSDR
git -C /root/KiwiSDR checkout c40ecb471dced33689e335689f8ffd35a54f47fa
git clone git@github.com:smegoff/kiwisdr-freedv-extension.git /root/kiwi-freedv
```

Create the root-only Kiwi secret without putting its value in command history:

```bash
install -m 0600 /dev/null /root/decoder.env
read -rsp 'FreeDV shared secret: ' FREEDV_SECRET; echo
printf 'FREEDV_SHARED_SECRET=%s\n' "$FREEDV_SECRET" > /root/decoder.env
unset FREEDV_SECRET
```

Apply the overlay and build the production embedded binary:

```bash
/root/kiwi-freedv/tools/apply-kiwi-overlay.sh /root/kiwi-freedv /root/KiwiSDR
/root/kiwi-freedv/tools/run-kiwi-build.sh
```

The build runs in the background and records output in
`/root/freedv-build.log`. Wait for `/root/freedv-build.exit`, require its value
to be `0`, then record the candidate hash:

```bash
while test ! -f /root/freedv-build.exit; do sleep 5; done
test "$(cat /root/freedv-build.exit)" = 0
file /root/build/kiwid.bin
sha256sum /root/build/kiwid.bin
```

Do not deploy the development `kiwi.bin`. The build helper forces regeneration
of optimized web assets, their gzip packages, embedded data and the production
`kiwid.bin`.

## 6. Configure and activate the Kiwi candidate

In **Admin > Extensions > FreeDV**, set **Decoder LAN address** to the decoder
guest's private source address. This must match the address from which the
outbound camper connection reaches the Kiwi. Leave Reporter and RADEV1 off for
the first legacy test.

Reconfirm the configuration archive, current baseline health, two zero-listener
readings and the decoder guest snapshot. Activate with a unique release label:

```bash
/root/kiwi-freedv/tools/deploy-kiwi-release.sh /root/build \
    freedv-v0-1-33-$(date -u +%Y%m%dT%H%M%SZ)
```

The deployment script captures the current production executable as
`baseline-1.902`, switches an atomic active link, restarts `kiwid.service`, and
checks the service, `/status` and root HTML for up to 90 seconds. A failed
candidate check automatically restores the previous release.

## 7. Acceptance test

1. Load the receiver in a current Chrome, Firefox or Edge browser and verify
   that **FreeDV** appears in the normal extension menu.
2. Open it and press **help**. Require the modal to describe 1600, 700C, 700D,
   700E, 2400A, 2400B, 800XA, RADEV1, normal listening, Test mode, temporary
   noise-filter control and automatic/manual receiver filtering.
Before the modem tests, enter `14.236 MHz` in **Manual frequency**, press
**Tune**, and require the receiver to tune 14.236 MHz USB without using the
Kiwi's native frequency field. Confirm equivalent kHz and Hz input. Require the
calling-frequency selector to retain its static entries; any currently
advertised frequencies must be labelled **[Reporter live]** and must disappear
after the advertising station disconnects or the 120-second authenticated
cache expires.

3. With RADEV1 still disabled, select 700D and press **Test 700D**. Require
   `Reference: 100%`, `State: test passed`, backend `codec2`, sync, zero
   dropped frames and Reporter exclusion. After the legacy gate passes, enable
   RADEV1 in both the decoder environment and Kiwi Admin, reopen FreeDV, select
   RADEV1 and press **Test RADE**. It feeds a deterministic waveform generated
   by the pinned portable C `rade_tx_wav` utility through the normal Kiwi sound
   channel, external decoder and `rev_bin` return path. Require the same result
   with backend `rade-v1`. All other legacy selections deliberately use the
   established 700D reference.
   The v0.1.34 Kiwi path consumes at most one returned packet per normal sound
   cadence, while decoder v0.1.33 emits receiver-sized packets from a bounded
   circular queue. It starts after a configurable 280 ms target, retains a
   strict 500 ms cap and confirms a starvation event only if later speech
   resumes. This prevents burst delivery from overrunning the browser audio
   buffer without treating the normal end-of-over drain as a fault. The
   authenticated readiness handshake separately detects a stalled
   camper or reference-audio path.
4. Choose **700D** and press **Start**. On no signal, sync may remain `no`, but
   state must reach `running`, backend must read `codec2`, and ordinary
   analogue/static audio must be silent. Decoded PCM is audible only while the
   modem is synchronized.
5. On the decoder guest, require `freedv_sessions 1`, an active camper and
   increasing SND counters in `http://127.0.0.1:8074/metrics`.
6. Before opening FreeDV, select a non-Off Kiwi noise-filter algorithm. Require
   both mirrored Kiwi controls to show Off while FreeDV is open. Stop and close
   the extension; require the previous noise-filter algorithm to return, along
   with normal receiver audio. The noise-blanker setting must remain unchanged.
7. Verify **Flat (recommended)** selects the 300–3,000 Hz SSB path. Confirm the
   **Mode +350 Hz**, **Mode +200 Hz** and **Mode +50 Hz** overrides immediately
   apply their documented fixed passbands.
8. Require sessions and camper state to return to zero and Reporter to read
   `ready as <callsign> (<locator>)` when the listener remains opted in.
9. Confirm the Kiwi root receiver and Admin pages still load.
10. Open the decoder dashboard from the management LAN and verify direct access, a late
   connection to the running session, waterfall sequence growth, current
   backend and Reporter state. Stop FreeDV and require the session to clear
   without stale modem statistics.

After the legacy test passes, enable RADEV1 in this order:

```bash
# Run on the decoder guest. This backs up the environment and applies a
# service health gate before it returns success.
sudo /opt/kiwi-freedv/tools/set-decoder-radev1.sh 1
```

Then switch **RADEV1 on** in **Admin > Extensions > FreeDV**. Reopen the
extension and require RADEV1 to appear in the selector; it must remain absent
when the Admin flag is off. Start a no-signal RADEV1 session and require
`State: running`, backend `rade-v1`, one decoder session/camper and zero drops. With
no modem sync the Kiwi audio gate must remain silent. Stop and require the decoder
session/camper and Reporter presence to return to zero; the panel returns to
`ready as <callsign> (<locator>)` when the listener remains opted in. A live RF
speech check follows when a suitable RADE transmission is available.

Inspect both journals for authentication, watchdog, sequence or crash errors:

```bash
# Run on the decoder guest.
journalctl -u freedv-decoder.service -u freedv-reporter.service --since '-15 min' --no-pager

# Run separately on the Kiwi.
journalctl -u kiwid.service --since '-15 min' --no-pager
```

After this no-signal test, validate actual decoded speech with recordings or
known transmissions. The per-mode RF readiness and limitations are recorded in
[modes.md](modes.md).

## 8. Optional FreeDV Reporter

Only enable Reporter after decoding is stable. In **Admin > Extensions >
FreeDV**, switch on **Allow listener Reporter opt-in** and save/restart if the
Admin page requests it. The Admin switch is only a global permission gate; the
Kiwi owner does not configure the identity used by listeners.

Each listener then enters their own valid amateur callsign and four- or
six-character Maidenhead locator in the receiver panel. They may also enter an
optional Reporter message of up to 128 bytes, such as `Listening via KiwiSDR`.
They select **Report this receive session** and press **Start** (not **Test**).
Callsign, locator and message are stored only in that browser. Consent is not
persisted: it resets when the page or extension is reopened. The Kiwi owner's
old Reporter configuration is ignored and is never used as a fallback.

The sidecar creates an RX-only presence only while a normal opted-in FreeDV
session is running. The panel shows `disabled by owner` when the Admin gate is
off, `off (listener opt-in)` before the listener checks the box,
`off (test excluded)` in Test mode, and `connecting` then `online` during an
opted-in Start. `online` means the Reporter
server has sent its application-level acceptance event, not merely that a
Socket.IO transport opened. Stop or Close must return the panel and `/healthz`
to `disabled` and remove the presence.

Open [FreeDV Reporter](https://qso.freedv.org/) and find the exact station
callsign entered by the listener. The row should say **Receive Only**, show the
listener's locator and optional public message, and display the Kiwi's current tuned frequency even
before a modem synchronizes. **RX Mode** should show the selected codec within
ten seconds; **TX Mode** remains `N/A` because the integration never publishes
transmit events. The client version belongs to the Reporter sidecar, so it can
be newer than the version shown in the Kiwi extension heading.

Reporter makes the supplied callsign, locator and optional message public. The browser UI warns
listeners to use only an identity they are entitled to use. The Kiwi validates
format and the Reporter service validates again, but neither can prove license
ownership. Listeners should not put private information in the message. Browser
names and IP addresses are not included in Reporter events.

Start a FreeDV session and check the panel plus:

```bash
cat /tmp/freedv-reporter-state
journalctl -u freedv-reporter.service --since '-10 min' --no-pager
```

The Reporter virtual environment requires the asyncio-capable Socket.IO stack
from `reporter/requirements.txt` (`python-socketio` plus `aiohttp`). If the
panel remains off during a normal running session, first confirm that the Admin
gate is enabled, the listener checkbox is selected and the callsign/locator
validate. If it
reports `error`, inspect the sidecar journal and Python dependencies; turning
Reporter off does not interrupt decoding. Decoder v0.1.19 repeats the opt-in
identity in its private loopback status event, allowing a restarted Reporter
sidecar to reconstruct the active session and reconnect without a listener
Stop/Start cycle.

## 9. Rollback

To restore the stock Kiwi release explicitly:

```bash
/root/kiwi-freedv/tools/rollback-kiwi-release.sh baseline-1.902
```

To disable only RADEV1 while retaining all legacy FreeDV modes, switch it off
in the Kiwi Admin panel and run `sudo tools/set-decoder-radev1.sh 0` on the decoder
guest.

Verify root HTML and `/status` after rollback. Restore the pre-install decoder
snapshot independently if its service upgrade failed. Do not restore an older
decoder transport while leaving a protocol-incompatible Kiwi candidate active.
The full physical recovery procedure is in [rollback.md](rollback.md).
