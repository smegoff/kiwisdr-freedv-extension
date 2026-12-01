# Deployment status

Last verified: 2026-12-02 (NZDT); exact deployment and soak evidence is retained privately.

This page records the project's reference installation. Hypervisor guest IDs,
hostnames and LAN addresses are site-local operational details, not product
requirements; the portable documentation calls this system the **decoder
guest**.

The reference receiver is a standard AM335x KiwiSDR with all FreeDV modem
processing offloaded to the Proxmox decoder guest. It is not an AI-64 system,
and no AI-64 local-decoder service is enabled.

## Live state

- KiwiSDR 2 firmware: 1.902
- active Kiwi release: `freedv-v0-1-48`
- active Kiwi SHA-256:
  `76b0f43882e88f6aa53e9090144c24795b61b96b573cfcc51dc16dc03dc223f6`
- Kiwi BuildID: `1cee3d18e998afac54353521404e15467ddb8ed2`
- retained stock baseline SHA-256:
  `749c12e2a2f3aae284ebfea8b52f36a931e4949df9d464182836180aef824c90`
- decoder-guest release: `0.1.42`
- decoder binary SHA-256:
  `5947f30889d2075a6f2cf82e98499635c5046868963711cb4b4c984fea13e582`
- Reporter sidecar SHA-256:
  `9b8fd8ecd468d569e6abdd58443022a5b61542cd4bf393b7dbdbe71b3441c27b`
- Reporter client: `KiwiSDR-FreeDV/0.1.37`
- decoder dashboard assets: management and public `0.1.42`
- immediate pre-change decoder snapshot retained; the previous binary and its original codec library remain recoverable
- RADEV1: compiled and enabled by matching decoder/Kiwi gates
- RADEV2: experimental recorded-reference option enabled on this installation;
  independently off by default for new installations; RADEV1 remains default
- normal idle state: Kiwi connected, not camped, zero sessions; decoder health
  reports the Reporter sidecar disabled while the opted-in extension panel shows
  `enabled (idle)` and no station presence is published

## Security and RADE receiver update (December 2026)

The active decoder uses the [new RADE pin](radev2.md) and its own versioned
shared library. The previous library and decoder were kept. The receiver-to-guest
link now uses WireGuard; the decoder's systemd startup checks its route. The
dashboard remains private. Reporter identity submission was not exercised
against the public service; reference mode intentionally excludes reporting.

Chromium passed the 700D and RADEV2 reference tests on the LAN. Two simultaneous
41-sample, 10-minute soaks covered the Kiwi and an active RADEV2 camper session:
zero decoder drops, underruns or reconnects, zero critical journal matches,
and zero orphan deployment wrappers. Stop returned the session count to zero.
The previous 0.1.41 decoder package was then **restored and health-tested**
on the encrypted link, followed by a successful update back to 0.1.42. The
immediate pre-change guest snapshot, working Kiwi binary and configuration
archive were retained. See [rollback procedure](secure-camper.md#recovery).

The public proxy returned the correct live firmware at `/status`. Automated
Chromium navigation to its plain-HTTP receiver URL was blocked by the client
in this environment, so this release does not claim a new external playback test.

## Kiwi-proxy diagnostics v0.1.47 / decoder v0.1.41

The read-only in-extension view was exercised through John’s public Kiwi
proxy in Chromium. Both 700D and RADEV1 reference tests passed, with local SNR
around 30.6 dB and 35.4 dB respectively. The bounded spectrum/waterfall rendered,
collapse paused rendering, and the camper recovered after a controlled decoder
restart without restarting Kiwi. No browser warnings/errors were recorded.

There are no new decoder listeners or firewall rules. Health and standalone
spectator listeners remain loopback-only; the full management dashboard remains
LAN-only. The new view uses the authenticated, generation-checked status path.

Both 41-sample ten-minute active-session soaks passed on 2026-10-15 NZDT
(2026-10-14 18:20:35–18:30:35 UTC for the decoder, 18:20:50–18:30:50 UTC
for Kiwi). All audio input/return drop, underrun and reconnect counters stayed
zero; services, root HTML, `/status`, camper state and version checks stayed
healthy, with no critical journal matches or orphan deployment wrappers.
Stop/Close returned the decoder to zero sessions and no camper. The public
browser had no warnings/errors. The final decoder binary checksum above
includes restart-safe relay sequences.

Sampled daemon RSS was approximately 10 MB and total process CPU under 2% of
one core during this 700D session; this is not a formal incremental overhead
benchmark. Firefox/Edge, mobile widths and multi-user load testing have not
been claimed for this update. The previous accepted Kiwi and the decoder
0.1.40 rollback snapshot are retained; the superseded pre-0.1.40 snapshot was
removed after acceptance.

## Diagnostics v0.1.40 and Reporter reception acceptance

The management dashboard refresh was accepted on 2026-10-15 NZDT without a
Kiwi rebuild or restart. It separates local synchronized modem SNR from public
Reporter reception SNR, identifying both heard and receiving callsigns. The
live browser displayed VK3YSA hearing VK5AG at 18 dB on RADEV1 while the local
recorded reference showed about 35 dB. Transmitter chips, frequency filtering,
unknown-field display and expiry were exercised against live public activity.
Publication of a test Reporter identity remained disabled.

All 67 tracked Python tests, JavaScript source-separation/frequency/history
checks and five C++ test groups passed. C++ tests also confirm transient decoded
callsign retention and that the spectator API excludes both retained callsigns
and the new Reporter data. The final RADEV1 browser reference passed with zero
dropped frames and no console warnings/errors.

Separate 41-sample active-session soaks covered 11:13:19–11:23:19 UTC for the
dashboard and 11:13:29–11:23:29 UTC for the decoder on 2026-10-14. The dashboard
remained connected at 10 fps; its feed stayed online, receptions updated, and
visualization drops remained zero. Decoder input/return drops, underruns,
reconnects, critical journal matches and restarts remained zero. A sampling
point showed about 17 MB daemon RSS and 5% total CPU of one guest core; this is
not a formal baseline-versus-client CPU overhead measurement.

Stop/Close left zero sessions, zero dashboard/public clients, no camper and
healthy control connectivity. The immediate snapshot `pre-decoder-v0-1-40`
retains the accepted v0.1.39 service/assets; the superseded pre-v0.1.39 snapshot
was removed after acceptance. OS and RADEV1 architectural checkpoints remain.
Original v0.1.39 file rollback is also preserved at
`/root/freedv-rollbacks/pre-v0.1.40-20261014T110152Z`.

Desktop browser validation used the app's default Chromium viewport. An
explicit narrow viewport override did not apply, so a narrow-device browser
check and Firefox/Edge acceptance remain unclaimed. Responsive CSS is retained.
See [dashboard documentation](dashboard.md) for data semantics and access.

## October 2026 RADEV2 and station-selector acceptance

Kiwi v0.1.46 and decoder v0.1.39 passed separate 41-sample, ten-minute active
soaks on 2026-10-14. The Kiwi run covered 10:36:01–10:46:01 UTC; the decoder
run covered 10:36:06–10:46:06 UTC. Every sample retained a healthy root page,
status endpoint, service and authenticated camper. Decoder dropped frames,
return-sample drops, underruns and reconnects stayed at zero; critical journal
matches and orphan deployment wrappers stayed at zero. The decoder process
did not restart during the soak. Intentional Kiwi initialization before the
soak did trigger the existing stalled-bootstrap watchdog; it recovered the
decoder automatically and those events are retained in private journals.

The final browser test completed the distinct RADEV2 reference with sync,
`rade-v2`, about 20–23 dB SNR and zero dropped frames. 700D and RADEV1 reference
tests also passed using the same decoder/core transport during candidate
acceptance. RADE V1/V2 adapter WAV output was byte-identical to the pinned
official tools, with reference real-time factors 0.0200/0.0161 and zero cadence
underruns. All 64 tracked Python tests, JavaScript behavior tests and five C++
test groups passed. This does not establish live-RF V2 performance or acceptance
in Firefox/Edge.

Live public TX rows were observed by callsign/mode/frequency. Selecting a
RADEV1 transmitter tuned 7.167 MHz LSB and selected RADEV1 without starting
the stopped session. Expanded optional sections were scrollable while Help and
Close stayed clear. Stop/Close returned the guest to zero sessions, no camper
and no Reporter presence. Reporter publication was deliberately not enabled
for validation; the read-only public station feed remained available.

Initial rollout exposed old/new station-feed framing incompatibilities and
was rolled back. Capability negotiation and a directly tested shared Kiwi
scanner fixed them before acceptance. Failed candidate evidence was preserved.
After acceptance, superseded Kiwi test releases were removed, retaining stock
baselines, prior accepted v0.1.41, immediate v0.1.45 and active v0.1.46. Kiwi
free space rose from 288 MB to 436 MB. The superseded decoder snapshot was
removed; clean OS, RADEV1 checkpoint and immediate pre-v0.1.39 rollback remain.
Configuration archives and deployment journals remain private, not in Git.

See [review notes](review-2026-10.md) and [experimental RADEv2](radev2.md).

## Decoder v0.1.37 mode-aware modem statistics

Decoder v0.1.37 replaces the misleading all-`Not available` RADEV1 grid with
mode-specific diagnostics. RADEV1 now shows sync, SNR, frequency offset,
decoded speech frames and a decoder-local resynchronization counter. The
dashboard explains that the public RADE C API does not supply Codec2-style bit,
packet, clock or timing counters. Codec2 modes retain bits, bit errors, packets,
packet errors, resyncs, clock offset, timing delta and sync metric. The unused
Codec variance tile is hidden until a trustworthy backend supplies it.

The candidate passed all four CTest targets. Additional backend assertions
confirmed that every production Codec2 mode populates its documented modem
fields. The official RADEV1 reference synchronized, returned 150,880 speech
samples with no cadence underruns and ran at real-time factor 0.0230. Wrapper
and official decoder output remained byte-identical at SHA-256
`7997f3cb6c3b573e6f5e8272cb151b8fe1983fcd7955320bed5c67e67d2f2aeb`.

The live RADEV1 API published `decoded_frames` and a non-null `resyncs` value;
normal session transitions advanced the latter from zero to one. A final
transition-aware 41-sample, ten-minute soak covered 30 active samples, five
idle samples and six further active samples. Every sample reported release
0.1.37, a healthy Kiwi control path, zero decoder and visualization drops, zero
critical journal matches and a history ring capped at 600 entries. With one
management dashboard client and active RADEV1, daemon RSS settled near 19.6 MB
and CPU remained about 4.8--5.9 percent of one guest core.

The atomic deployment retained the previous binary, dashboard assets,
configuration and service files beneath
`/root/freedv-rollbacks/pre-v0.1.37-20260816T075301Z`. The immediate Proxmox
rollback snapshot is `pre-decoder-v0-1-37`.

## Decoder v0.1.36 sanitized spectator surface

Decoder v0.1.36 adds a second read-only listener for a future public signal
monitor. It reuses the existing FFT frame and does not add another audio tap or
transform. The active reference configuration binds it only to
`127.0.0.1:8077`; connection attempts to the decoder guest's private address
on 8077 are refused and the Proxmox firewall contains no matching allow rule.

The public status object contains exactly `version`, `release`,
`kiwi_connected` and `session`. Session fields are allowlisted to active, mode,
frequency, input rate, test/live state, sync, SNR and frequency offset. Public
history contains only timestamp, sync, SNR and offset. Capture, service
counters, backend, callsign/text, Reporter, authentication and control data are
absent, and `/api/v1/capture.wav` returns 404. A configurable WebSocket ceiling
defaults to 16; request-rate and per-address connection limits are specified at
the HTTPS reverse proxy where the actual client address is visible.

All four C++ tests passed, including public-route isolation and the viewer
ceiling. RADEV1 remained byte-identical to the official C decoder at real-time
factor 0.0200 with no cadence underruns. Real-browser acceptance displayed a
synchronized RADEV1 reference at 14.236 MHz with the public automatic range at
-88.5 to -18.5 dBFS. It exposed only the intended session fields and returned
cleanly to idle with zero public clients.

The public-specific stability gate passed 41/41 samples over ten minutes. Each
sample verified the exact JSON allowlists, capture 404, loopback bind, capped
600-entry history, zero decoder drops and zero critical log matches. Daemon RSS
settled at about 17.6 MB and CPU at 0.1 percent. Snapshot cleanup retained only
`clean-debian12`, architectural checkpoint `pre-radev1-v0-1-15`, and immediate
rollback `pre-decoder-v0-1-36`; superseded v0.1.35 candidate/assets and its
snapshot were removed.

Internet ingress is not active. No DNS, TLS certificate, tunnel, router
forward or public firewall rule was added. Publication awaits an owner-selected
hostname and HTTPS ingress path; the repository includes a rate-limited Nginx
template and acceptance procedure.

## Decoder v0.1.35 automatic diagnostic levels

Decoder v0.1.35 adds browser-side automatic floor and ceiling tracking to the
audio-band waterfall and spectrum. It estimates the noise floor at the 20th
percentile and the signal peak at the 99.5th percentile, adds 6 dB below and
3 dB above those estimates, and constrains the displayed span to 30--70 dB.
Expansions use a faster smoothing factor than contractions so an arriving
strong signal is not clipped while quiet changes do not make the display pump.
The current range is shown in the toolbar. Auto is the default and Clear resets
its estimator; disabling it restores the browser's saved manual values.

The dashboard asset tests passed 5/5 and the decoder candidate passed all four
C++ test targets. Its RADEV1 reference synchronized with no cadence underruns
at real-time factor 0.0216, and the wrapper output remained byte-identical to
the official C decoder. In a real browser, **Test RADE** synchronized at 32.8
dB SNR and automatic levels settled at -90 to -20 dBFS. Switching Auto off
immediately restored enabled manual -100/-20 dBFS controls.

The deployed release then passed 41/41 samples over ten minutes with five
diagnostics clients connected: zero visualization drops, zero decoder drops,
zero critical journal matches and the history ring capped at 600 entries.
Daemon RSS rose from about 16 to 21 MB while the clients and history were
active, and steady-state CPU settled at about 0.5 percent. After acceptance,
all validation clients were closed and dashboard client count returned to
zero. Snapshot cleanup retained only `clean-debian12`,
`pre-radev1-v0-1-15` and immediate rollback `pre-decoder-v0-1-35`; the
superseded v0.1.34 candidate and dashboard assets were removed.

Port 8076 remains management-LAN-only. Its internal service counters and
bounded modem-audio download were not added to the later public listener.

## Decoder v0.1.33 return-audio pacing

Decoder v0.1.33 replaces per-sample deque operations with a fixed circular
return-audio queue, reuses resampler buffers, and reserves RADE working storage
outside the hot path. A configurable 280 ms start target smooths modem-sized
speech bursts while preserving enough of the 500 ms queue cap for 700D's
larger output frames. Starvation is counted only when later speech actually
re-primes, so an orderly end-of-over drain is not reported as an audible fault.

The pinned official RADE C decoder remained unchanged. The wrapper decoded
150,880 samples byte-for-byte identically to `rade_rx_wav` (both WAV files
SHA-256 `7997f3cb6c3b573e6f5e8272cb151b8fe1983fcd7955320bed5c67e67d2f2aeb`)
at real-time factor 0.0209. All four CTest targets, the standalone 700D test and
all 12 transport byte-order/rate/first-packet variants passed.

A real browser then completed **Test RADE** at 35.3 dB SNR and **Test 700D** at
31.3 dB SNR. Both reached 100 percent, synchronized and returned through their
expected `rade-v1` and `codec2` backends. Combined metrics recorded zero
dropped audio samples, zero dropped frames and zero confirmed underruns or
re-primes; queue high-water was 402 ms, below the 500 ms cap.

The Kiwi passed 41/41 root and `/status` checks over ten minutes with firmware
1.902, active status and zero listeners. The decoder guest separately passed
41/41 checks: both services active, authenticated Kiwi control healthy, port
8074 loopback-only, zero sessions/campers and zero critical journal matches.
Reporter remained disabled at the decoder service and no public presence was
published. Snapshot cleanup retained only `clean-debian12`, the RADEV1
architectural checkpoint `pre-radev1-v0-1-15`, and immediate rollback
`pre-decoder-v0-1-33`.

## v0.1.38 LAN-only diagnostics link

Kiwi v0.1.38 adds a compact **Decoder diagnostics (LAN)** link beside Dropped
frames. It points to `http://freedv-decoder.local:8076/` only when the receiver
page hostname is loopback, RFC1918 or `.local`. It is not rendered for public
reverse-proxy listeners, and no decoder port or browser-to-decoder transport is
added.

The pre-change Kiwi configuration archive contains 41 structurally verified
entries, is 31,931,533 bytes and has SHA-256
`542e73131bab87121eabb197243dc44beeb201c60ef9cc15a056241f65006ce7`.
The production binary checksum and BuildID are recorded above. Real-browser
acceptance verified that the exact dashboard link is visible at the local Kiwi
address, the Help modal explains its LAN-only scope, and a fresh session through
`21996.proxy2.kiwisdr.com` still exposes FreeDV and Open Reporter but contains
no diagnostics link. The dashboard hostname returned HTTP 200 with its expected
diagnostics page.

The deployment then passed 21/21 post-restart samples. Every sample returned
healthy Kiwi root HTML and firmware 1.902 plus decoder 0.1.26 with authenticated
control-response age no greater than one second, zero control stalls, zero
decoder sessions and zero dashboard clients. The evidence log SHA-256 is
`2c635beca9ed24973dea9da3b6309dd23dc63c91454f15062f7f48b36e59242a`.
No Kiwi watchdog, crash, authentication or audio-sequence matches and no orphan
deployment wrapper were found. v0.1.37 is retained as the immediate custom
rollback; superseded v0.1.34 and temporary candidate artifacts were removed,
leaving about 505 MiB free on the Kiwi.

## v0.1.37 compact extension layout

Kiwi v0.1.37 fixes the manual-frequency field occupying the full panel width
and pushing Reporter and decoder status below the modal. The field is now 245
pixels wide with Tune on the same row. Redundant vertical spacing is reduced,
the receiver-filter hint is shorter, and the public Reporter link sits beside
the one-line live-frequency count. The two status cards and Dropped frames
remain visible inside the original 560 by 570 pixel panel.

The root cause was a stale `FreeDV.min.css`: v0.1.34 had the correct source CSS
but the optimized stylesheet embedded in the production binary was from the
previous release. The build and candidate gates now require source and
optimized CSS to be byte-identical, verify the gzip package, and check for the
manual-row marker. Unit tests enforce the same relationship. Rejected layout
candidates v0.1.35 and v0.1.36 were inspected in a real browser and removed
after the final candidate passed.

A fresh streamed pre-change Kiwi configuration archive contains 41
structurally verified entries and has SHA-256
`44eb718825c56e61f97cdbfbe6517d7b9e4b71fd5a8258c288f0c83a75408e17`.
The production binary checksum and BuildID are recorded above. Real-browser
acceptance measured the controls at 540 pixels high inside a 550-pixel content
area; the 245-pixel input, Tune button, Open Reporter link and Dropped frames
were all visible. Manual tuning reached 14.236 MHz. Test 700D completed with
Codec2, synchronization, about 31.4 dB SNR, -0.2 Hz offset and zero dropped
frames, with no browser warnings or errors.

The CSS-only release then passed 21/21 Kiwi and 21/21 decoder idle samples at
15-second intervals. Every Kiwi sample reported firmware 1.902, active v0.1.37,
healthy service/status/root UI, zero listeners, zero wrappers and zero critical
log matches. Every decoder sample reported release 0.1.26, authenticated Kiwi
control, zero stalls, zero sessions/campers and zero critical matches. Evidence
SHA-256 values are
`09d0949a032566e58bfb92b8b63ee392aa4876e1b4a8d39a93adc7960fedad93`
and
`a4db354d994754ca82f523030f856abcde5fd0de218d2b3fa619a357d22fce5a`.
Rejected releases and temporary build artifacts were removed; v0.1.34 remains
the known-good custom rollback and Kiwi free space is about 506 MB.

## v0.1.34 manual and live Reporter frequencies

Kiwi v0.1.34 adds a FreeDV-owned manual frequency field, so a listener can
enter values such as `14.236 MHz`, `14236 kHz` or `14236000 Hz` without using
the receiver's native frequency field. Unitless values below 1000 are treated
as MHz and larger values as kHz. The extension validates the configured Kiwi
range, tunes the receiver and applies the amateur voice sideband convention
automatically.

Decoder v0.1.26 adds a separate read-only FreeDV Reporter viewer connection.
It retains only the currently advertised numeric receive frequencies and
writes no station names, callsigns, locators, messages, browser identifiers or
Reporter session identifiers to the relay cache. The frequencies are carried
inside the existing HMAC-authenticated decoder poll, cached on the Kiwi for at
most 120 seconds and delivered to every browser through the normal extension
WebSocket. Browsers never connect to the decoder guest or Reporter directly.
The calling-frequency selector merges the static operating list with these
dynamic entries, marking each one **[Reporter live]** and retaining the static
list during Reporter outages.

The production decoder candidate passed all four CTest targets and its RADEV1
reference decoded 150,880 synchronized speech samples at about 0.020 real-time
factor. The local automated suites passed 63 tests covering the extension,
Reporter cache and decoder protocol. A fresh local browser rendered FreeDV
v0.1.34, 13-14 changing live Reporter entries, the manual field and updated
Help. Manual tuning selected 7.177 MHz LSB. Test 700D completed with Codec2,
sync, about 31 dB SNR, near-zero offset and zero drops; Test RADE completed
with the RADE v1 backend, sync, about 35 dB SNR, near-zero offset and zero
drops.

The same checks were repeated through John's public Kiwi reverse proxy. A
fresh ordinary-listener session received the dynamic Reporter list through the
private relay, manually tuned 14.236 MHz USB and completed Test RADE with the
normal Kiwi return-audio path. No browser warning or error was recorded. A
The final deployment gate passed 41/41 Kiwi samples and 41/41 decoder samples
at 15-second intervals. Every Kiwi sample reported firmware 1.902, active
release v0.1.34, a healthy service, `/status`, root UI, embedded browser assets,
zero deployment wrappers and zero critical journal matches. After browser
cleanup the receiver stayed at zero listeners. Every decoder sample reported
release 0.1.26, authenticated Kiwi control with zero stalls, zero sessions and
campers, two active services, loopback-only port 8074 and zero critical journal
matches. The Kiwi evidence SHA-256 is
`1161b5c968862d2bcef72216f550b7b79f598676e7ee017bc9cf5402529ca0c8`;
the decoder evidence SHA-256 is
`ceadb9a0e51fe6fe77ee13969ad23e6ca0cabdc025a6defca86225407c7968f0`.

After acceptance, the superseded decoder snapshot
`pre-decoder-v0-1-25`, inactive Kiwi release `freedv-v0-1-32`, verified build
copy and temporary transfer archives were removed. The Kiwi retains the stock
1.901 and 1.902 baselines, active v0.1.34 and immediate custom rollback
v0.1.33; free storage increased to about 509 MB. The decoder guest retains the
clean OS baseline, RADEV1 architectural checkpoint and immediate rollback
snapshot `pre-decoder-v0-1-26`.

## Public reverse-proxy acceptance and decoder v0.1.25 liveness

The receiver was opened as an ordinary internet listener through
`http://21996.proxy.kiwisdr.com:8073/`; John's service redirected the browser to
`proxy2.kiwisdr.com` while retaining the normal receiver and extension
WebSockets. FreeDV v0.1.33 was present in the normal extension menu. The panel,
mode and calling-frequency selectors, receiver filter, Help control and
Reporter link all rendered without developer mode.

The first public **Test RADE** exposed a stale decoder control connection: the
old v0.1.24 dashboard said `kiwi_connected=true`, but its authenticated poll
counter did not advance and the test could not arm. Restarting only the idle
decoder restored polling and immediately proved that the public proxy was not
the cause. This fault led to decoder v0.1.25, which records the age of the last
authenticated job response. A connection with no response for more than ten
seconds becomes unhealthy and is torn down for the existing bounded reconnect
loop. New `control_response_age_seconds` and `control_stalls_total` fields are
available in health, metrics and dashboard status.

The v0.1.25 candidate passed all four CTest targets. Its RADEV1 reference
decoded 150,880 synchronized speech samples with a real-time factor of about
0.022. The binary SHA-256 is recorded above. It was installed through the
atomic decoder deployment gate after creating snapshot
`pre-decoder-v0-1-25`; rollback files are in the guest's root-only release
rollback directory.

A fresh public browser session then passed **Test RADE** with backend
`rade-v1`, sync, 100 percent reference progress and zero drops. **Test 700D**
passed with backend `codec2`, sync, about 28.5 dB SNR, -0.2 Hz offset, 100
percent and zero drops. The decoder returned 261,632 PCM samples in 505 paced
packets with no dropped frames or returned samples, no authentication failures
and no browser console warnings or errors. After both tests, session and camper
counts returned to zero, authenticated poll responses continued at the idle
cadence and the control-response age was zero seconds.

The deployed service then passed 41/41 idle health samples at 15-second
intervals. Every sample reported release 0.1.25, a healthy authenticated Kiwi
control connection, zero sessions, no diagnostic drops and no critical journal
matches. RSS settled at about 17.6 MB and decoder CPU was effectively idle. A
final fresh public-proxy session after the asset publication again completed
**Test RADE** at 100 percent with backend `rade-v1`, synchronization and zero
drops.

After acceptance, the superseded `pre-decoder-v0-1-24` snapshot was removed.
The retained guest checkpoints are the clean Debian baseline, the RADEV1
architectural checkpoint and immediate rollback snapshot
`pre-decoder-v0-1-25`.

The proxy does not expose any decoder-guest service. Browser identity remains
separate from the configured owner identity used by the RX-only Reporter, and
reference tests remain excluded from Reporter publication.

## v0.1.33 dual 700D and RADEV1 reference tests

Kiwi v0.1.33 adds a second deterministic waveform without changing decoder
service 0.1.24. With RADEV1 selected the extension shows **Test RADE** and uses
`FreeDV.rade.au`; every legacy selection shows **Test 700D** and uses the
established clean 700D reference. The server selects the waveform per receiver
session and does not arm it until the authenticated camper readiness
handshake completes.

The RADEV1 waveform was generated from the pinned portable C
`freedv/rade_c` `input_sample.wav` using `rade_tx_wav -v 0`, then resampled
and packaged as 12 kHz mono big-endian AU. Its SHA-256 is
`85ff073a2cc67c348b5ac956bea9b6bd028dacab00e8e7333dc29a73788e8c86`.
The source 8 kHz waveform passed `freedv-rade-reference-test`, producing
150,880 synchronized speech samples with real-time factor about 0.021.

Before deployment, a fresh 31,707,198-byte Kiwi configuration archive with 40
structurally verified entries was streamed directly to ignored local storage.
Its SHA-256 is
`b6b03c9297876c62503eb174129936200bfe6fc1320f81fe7b0e4da25c7e820a`.
The production build contained a 639,117-byte main browser application and a
matching 212,901-byte gzip package. Candidate verification recorded the binary
and BuildID shown above. Atomic deployment retained `freedv-v0-1-32` as the
immediate custom-release rollback.

A real browser loaded the complete receiver, found FreeDV in the ordinary
extension menu and rendered the v0.1.33 panel with RADEV1 selected by default.
**Test RADE** reached `rade-v1`, synchronization, about 35.4 dB SNR, -0.1 Hz
offset, 100 percent progress, `test passed` and zero dropped frames. Switching
to 700D changed the button to **Test 700D**; that reference reached `codec2`,
sync, about 31.2 dB SNR, -0.2 Hz offset, 100 percent, `test passed` and zero
drops. Help was opened in the live browser and verified to describe both
references, expected 700D/RADE speech character, receiver filters, Reporter
exclusion and the public project links.

A normal RADEV1 session then passed 41/41 Kiwi and 41/41 decoder samples at
15-second intervals. Every decoder sample had one authenticated camper, one
session, release 0.1.24, Reporter online and no critical journal matches.
Every Kiwi sample had firmware 1.902, v0.1.33 active, receiver/root UI present,
no deployment wrapper and no critical journal match. Stop returned the decoder
to zero sessions/campers and removed Reporter presence. The accepted soak logs
have SHA-256
`6dfd9d906272defaa309ad0d96c2a357a12c67f914a679a3ea7915eee140aa2f`
and
`b2b07cfc95a0ebcea29381a3a07f9774f04f34d6a7bed6ae13a92982f8944eb9`.

## v0.1.32 / decoder v0.1.24 returned-audio pacing

The prior decoder returned each complete Codec2 speech frame immediately.
Those modem-sized bursts were about 1,920 samples for 700D, and multiple
WebSocket replies could arrive together. Kiwi then drained every queued reply
during one sound callback, delivering more audio than elapsed wall-clock time
and causing browser buffer overrun/dropout cycling. This could make a clean
synchronized signal sound broken even though decoder CPU headroom was ample.

Decoder 0.1.24 places decoded speech in a 500 ms bounded queue and emits at
most one input-sized packet for each incoming Kiwi SND packet. Kiwi v0.1.32
also consumes at most one return packet per normal sound cadence and discards
stale excess instead of draining a network burst. A packet capture confirmed
512-sample returned packets. The deterministic test now uses
`FreeDV.clean.au`, a continuous 700D reference generated from the
BSD-licensed speech sample in the pinned FreeDV RADE C repository. Its
SHA-256 is
`426dcc677932903d863fa266fc3acfc0bbcafc63906e231a9b16fc4429e6d37a`.

Before deployment, a 31,481,480-byte Kiwi configuration archive was streamed
directly to the ignored project backup directory, structurally inspected and
verified with SHA-256
`aa4265adc0bf0f022d0ff8b5753daccaebeefcbaf963e6927ebed99c7c0cb498`.
The production candidate contained a 639,117-byte browser application and a
valid matching 212,901-byte gzip package. Atomic activation retained
`freedv-v0-1-31` as the immediate custom-release rollback.

A real browser found FreeDV in the ordinary extension menu and verified the
spaced v0.1.32 panel, inline Reporter link and Help coverage for receiver
filters, DRM contention, the clean Test, Reporter and the public repository.
The clean 700D Test reached sync at about 31 dB SNR with near-zero frequency
offset, advanced to 100 percent and ended at `test passed`. The decoder
returned about 11.5 seconds of speech in receiver-sized packets with zero
dropped samples or frames.

A normal 700D session then passed 41/41 Kiwi and 41/41 decoder samples at
15-second intervals. Every sample had firmware 1.902, the full receiver UI,
v0.1.32 active, decoder 0.1.24 healthy, one authenticated camper and Reporter
online. Critical journal searches remained empty. Stop returned to zero
sessions, no camper, Reporter disabled and a zero audio queue. The accepted
soak logs have SHA-256
`a3408237f365aa30aaf88874cae32dc6c5ca242d22f5dba40e858b8f60f49cd9`
and
`275a00ead7e8c9e17c2cb041ce2b78ba62d4275edfdd121fe44b20342cbe932f`.

After acceptance, the superseded `pre-decoder-v0-1-23` snapshot was removed.
The clean Debian baseline, RADEV1 architectural checkpoint and
`pre-decoder-v0-1-24` immediate rollback remain.

## v0.1.31 / decoder v0.1.23 reliability recovery

The decoder v0.1.21/v0.1.22 synchronous WebSocket loop could remain blocked
while idle. Beast may also read the Kiwi's first `MSG monitor` frame into its
internal buffer during the client handshake, where a later native-socket
`poll()` cannot see it. The live v0.1.22 service accumulated watchdog restarts
and the browser Test remained at zero percent despite showing the transport as
connected.

Decoder v0.1.23 consumes the bounded authentication/monitor bootstrap before
entering the 100 ms socket-polling control loop. Kiwi extension v0.1.31 keeps
the deterministic waveform disarmed until the authenticated second job poll
confirms that the camper is ready. The default receive path is now flat
300–3000 Hz, with only explicit mode-shaped manual overrides, and the current
official `freedv/rade_c` real-audio input scale is used for RADEV1.

All 39 repository regression tests and the decoder's three CTest targets
passed. The generated RADEV1 reference synchronized with real-time factor
0.02098, and the resampled official `FDV_offair.wav` synchronized with
real-time factor 0.02099. The deployed decoder binary has the SHA-256 recorded
above.

A real browser loaded the complete Kiwi UI, found FreeDV in the ordinary
extension menu, selected 700D and ran the bundled reference Test. The waveform
advanced from 0 to 100 percent, reached Codec2 sync and ended at `test passed`.
The decoder received 1,179 SND frames, produced 28 decoded frames, recorded
zero drops and made a valid 812,446-byte diagnostic WAV available. Reporter
was correctly excluded from the Test.

A deliberate decoder-service restart recovered the same normal 700D browser
session with an authenticated camper and Reporter online. The final
active-session soak passed 41/41 samples over 667 seconds: every sample had
healthy Kiwi pages, decoder v0.1.23 connected, one camper session, zero auth
failures, zero drops, no crash restarts and main-loop age 0–1 seconds. The open
dashboard advanced by 5,703 waterfall frames. Final Stop returned to zero
sessions, no camper and Reporter disabled; both Kiwi and decoder critical-log
searches were empty.

After acceptance, snapshot retention was reduced to the clean Debian baseline,
the RADEV1 architectural checkpoint and `pre-decoder-v0-1-23` as the immediate
rollback. The superseded OpenWebRX palette and v0.1.22 reliability snapshots
were removed.

## v0.1.30 browser-bundle recovery

v0.1.30 is the accepted replacement for the withdrawn v0.1.29 candidate. The
build now creates `file_optim` in a separate Make invocation before the web
Makefile evaluates its optimized input list. Candidate verification rejects a
main JavaScript bundle smaller than 100,000 bytes, a gzip package smaller than
10,000 bytes, invalid or non-matching gzip content, and an optimized bundle
that does not contain the FreeDV-only publication change. Deployment, explicit
rollback and soak gates also fetch the served main UI bundle and reject a
short response.

The rebuilt production bundle is 639,117 bytes with SHA-256
`8e9ac919b37b42844c7705206b405a84e86d92dbcac8413ad5da06d619e4810a`.
Its 212,901-byte gzip package has SHA-256
`34e7848f54c37e1d721caa9dfc8bf0e50b065d2f634f16221732ef39f1f957ea`
and decompresses byte-for-byte to the main bundle. An independent Node syntax
check passed. The resulting 32-bit ARM production binary has SHA-256 and
BuildID recorded in the live-state section above.

Atomic activation selected `freedv-v0-1-30` with stock
`baseline-1.902` as the previous release. Root, Admin, `/status`, the served
main UI and the FreeDV v0.1.30 asset passed the activation gate. The owner then
accepted the restored browser interface before requesting publication and
merge.

John's KiwiClient opened the ordinary SND and EXT connections for a normal
700D session. The decoder reached one authenticated Codec2 camper, synchronized
on received audio, advanced to 14 decoded frames and reported zero dropped
frames or authentication failures. The RX-only Reporter moved from connecting
to online. Closing the client returned to zero sessions and no camper, and the
15-second stale-session safety gate removed Reporter presence.

The final idle soak passed 41/41 Kiwi samples and 41/41 decoder samples at
15-second intervals. Every Kiwi sample reported v0.1.30 active, firmware 1.902,
healthy service/status/root HTML, a 212,988-byte served main UI response, zero
deployment wrappers and zero critical log matches. Every decoder sample
reported release 0.1.21, a fresh and connected Kiwi control loop, zero
sessions/campers, Reporter disabled, zero authentication failures and zero
dropped frames. The Kiwi and decoder soak-log SHA-256 values are respectively
`bcaaee680f204a56ae419ea3d6cdfd871331c937314690100bdf7aa223d664db`
and `023fac8240a76d9085d411a2f96aec131b391f0ca14783e9b05df0187eaa5787`.
The final Kiwi error-priority journal was empty and `kiwid.service` had zero
restarts. No decoder change or decoder snapshot was required for this release.

## v0.1.29 KiwiSDR 1.902 redeployment

**Withdrawn after visual failure.** The receiver and Admin root documents,
service, `/status`, FreeDV asset, decoder transport, Reporter check and idle
soaks all passed, but the browser application itself rendered blank. The
previous acceptance incorrectly treated the automated browser's blank page as
a control-channel limitation. The owner's independent browser report proved it
was the deployed page. The Kiwi was immediately and successfully rolled back
to the checksum-verified stock `baseline-1.902`.

Post-rollback inspection found `/root/KiwiSDR/web/kiwisdr.min.js` was zero bytes
and its gzip package was only 35 bytes. `web/Makefile` evaluates the main bundle
input list by running `file_optim` while Make parses the file. The build helper
removed the old bundle and invoked that target before `file_optim` existed, so
the suppressed lookup failure produced an empty input list and a formally
successful empty bundle. The binary then embedded that bundle. v0.1.30 builds
`file_optim` in a separate Make invocation and requires a non-trivial main
bundle, a valid matching gzip, the expected patched extension list, and a
served main bundle of at least 100,000 bytes in candidate, activation, rollback
and soak gates.

John's v1.902 updater correctly installed its stock server and, as expected,
replaced the custom FreeDV executable. The old `active` symlink still named
v0.1.28, so the deployment guard now compares that release's checksum with the
actual live executable before choosing a rollback target. A stale link after an
official update selects a freshly captured stock `baseline-1.902`; it cannot
silently roll back to a v1.901 custom binary.

The overlay is pinned to upstream commit
`c40ecb471dced33689e335689f8ffd35a54f47fa`. All four publication, monitor
control, returned-audio silence and direct-status patches applied to that tree.
The build regenerated optimized web assets, embedded data and the 32-bit ARM
production server. Candidate verification confirmed FreeDV was removed only
from the developer exclusion list, `FreeDV_main` was registered and exported,
and the embedded extension identified itself as v0.1.29. The official v1.902
change log is preserved upstream in
[John's KiwiSDR repository](https://github.com/jks-prv/KiwiSDR/blob/master/CHANGE_LOG).

The fresh pre-deployment recovery archive contains 50 entries and has SHA-256
`7bce0fe2176756feec865a1728362caa4c508a4a1d09e4e19c01d3f29a1e21ea`.
It records the v1.902 source commit, configuration, service definition, host
fingerprint and stock executable. The source rollback copy is
`/root/freedv-rollbacks/20260722T192945Z`. Software/configuration rollback is
verified; physical eMMC recovery still requires a supported backup microSD.

The first activation invocation stopped before changing the active link or
restarting the service because Bash rejected a multi-line checksum condition.
The stock baseline and candidate had already been staged; both hashes matched
their independently verified sources. The condition was rewritten to calculate
the hashes before comparison, the deployment script was added to the `bash -n`
regression set, all 37 tests passed, and the controlled activation then
completed normally. No rollback was required.

After atomic activation, root, Admin and the FreeDV asset returned HTTP 200;
the asset contained v0.1.29 and RADEV1. John's current
[KiwiClient](https://github.com/jks-prv/kiwiclient) independently opened the
normal SND and EXT WebSockets and received protocol 2, external backend,
v0.1.29, RADE enabled, Reporter enabled and test available. A 700D reference
session reached one authenticated camper/session, backend `codec2`, sync true,
returned audio and ten decoded frames with zero drops. Teardown returned to
zero sessions and no camper. A normal 700D session then moved Reporter from
connecting to online and cleanly removed its presence on teardown, with zero
authentication failures.

The in-app automated browser backend could open the LAN URL but its page-control
channel timed out before rendering, so this release does not claim a fresh
visual screenshot. The unchanged UI is covered by the packaged-asset tests and
the independent SND/EXT protocol acceptance above; a manual visual menu check
is the only remaining acceptance item.

The post-deployment soak passed 41/41 Kiwi samples and 41/41 decoder samples at
15-second intervals. Every Kiwi sample reported active v0.1.29, firmware 1.902,
healthy service/status/root HTML, zero deployment wrappers and zero critical
log matches. Every decoder sample reported release 0.1.21, Kiwi connected,
zero sessions, no camper, Reporter disabled, zero authentication failures,
zero dropped frames and a fresh main-loop heartbeat. No decoder upgrade or new
decoder snapshot was involved in this redeployment.

## v0.1.28 reversible DSP and synchronized filtering

Opening the FreeDV panel now saves the current Kiwi spectral-noise-filter
algorithm, denoise/autonotch state and stored preference, then selects Off for
the active receiver. Closing the extension restores those exact values. The
noise blanker is deliberately not changed. The UI shows this temporary state
so listeners are not left guessing which DSP is feeding the modem.

The new receiver-filter selector defaults to **Auto (lock on sync)**. It begins
with 200 Hz of acquisition allowance on each side of the documented modem
bandwidth, tightens to 50 Hz on the first sync, and stays locked until a retune,
mode change or session restart. Tight, Normal and Wide provide fixed 50, 200
and 350 Hz manual allowances. The existing amateur LSB/USB selection and
1,500 Hz modem centre remain unchanged.

The first v0.1.27 browser candidate correctly controlled the receiver but left
one of Kiwi's mirrored noise-filter selectors visually stale. It was not
accepted. v0.1.28 updates every mirrored selector and is the deployed release.
A real browser verified both selectors changing from the test setting to Off
on open and restoring on close, all four receiver-filter profiles, the updated
help panel and the ordinary extension menu. The bundled 700D test completed at
100 percent with backend `codec2`, zero dropped frames and Reporter correctly
excluded from the local test.

The production binary SHA-256 and BuildID are recorded above. The streamed
pre-deployment configuration archive contains 39 entries and has SHA-256
`f634034b049588ec0a06091964922942caf88a494757755470676050be50ebaf`.
The first-sync lock transition has regression-test coverage; a synchronized
live-RF transmission is still required to record an on-air visual observation.

The post-deployment soak passed 41/41 samples. Every sample reported active
v0.1.28, firmware 1.901, healthy service/status/root HTML, zero users, zero
deployment wrappers and zero critical Kiwi log matches. The decoder finished
connected to the Kiwi, idle and uncamped with zero sessions, drops, reconnects
or malformed jobs; both decoder services were active and their soak-period
journal contained no warnings. Its earlier watchdog recoveries occurred only
while the deliberate Kiwi candidate restart made the receiver endpoint
unavailable, and systemd restored the outbound camper automatically. Ignored
evidence is stored under
`backups/freedv-v0-1-28-deployment-20260717T075200Z/`; the soak log SHA-256 is
`6b75fcab7efdc59109fa0d40f1ebeb43f5d478999ada280313e54aafb2242a45`.
After acceptance, superseded Kiwi candidates v0.1.22 through v0.1.26 were
removed. The stock baseline, active v0.1.28 and immediate v0.1.27 rollback are
retained; free eMMC space increased from 514 MB to 651 MB. No decoder upgrade
or new decoder snapshot was involved in this release.

## Decoder dashboard v0.1.21

Decoder v0.1.21 removes the dashboard token, login form, session cookies and
authentication endpoints. Any host that can reach TCP 8076 can open the
read-only dashboard and its status, history and waterfall APIs directly. The
security boundary is therefore the Proxmox firewall: the reference policy
permits TCP 8076 only from `192.168.10.0/24`. Health and metrics on TCP 8074
remain bound to loopback, and no public forwarding is configured.

The upgrade retained the existing atomic binary and asset rollback behavior.
The live decoder environment no longer contains the legacy dashboard-token
setting, and `POST /api/v1/login` returns HTTP 404. A real browser loaded the
dashboard without a login or sign-out control and established the waterfall
WebSocket immediately. The published token-free dashboard screenshot has
SHA-256
`08d8945dc35cbf47d2bc4440e604a04da49a155747074a235174a0327ce29ffc`.

A real Kiwi browser session started 700D and reached `running`, backend
`codec2` and Reporter `online`. The dashboard simultaneously showed one
session and one client. A three-sample active soak advanced the waterfall from
567 to 855 frames with zero visualization drops and daemon RSS from 10,484 to
10,548 KiB. Stop returned the extension to `stopped`, Reporter to
`enabled (idle)`, and the decoder to zero sessions. A following three-sample
idle check held at zero sessions, one dashboard client and a stationary
waterfall sequence. All C++ tests and all 17 Python tests passed.

The following asset-only update adds the exact OpenWebRX Google Turbo default,
original teejeez/Classic and historical HA7ILM waterfall schemes alongside
Cividis, Viridis and greyscale. All schemes are expanded once into 256-colour
lookup tables, so selecting an additional palette does not add interpolation
work to the live rendering loop.

The assets were activated through the versioned dashboard symlink after a
decoder-guest snapshot. A real browser exposed all six choices, selected each
one, retained HA7ILM after reload and continued receiving a live 700D stream.
The three-sample active check advanced waterfall frames from 1,976 to 2,064
with zero visualization drops; Stop returned Reporter to `enabled (idle)` and
the following three idle samples held at zero sessions and a stationary
waterfall sequence. Eighteen Python tests and the JavaScript syntax check pass.

Extended RADEV1 no-signal testing separately exposed an existing decoder
main-loop watchdog after roughly nine minutes. The isolated dashboard worker,
ring buffer and WebSocket path remained responsive and drop-free before the
watchdog recovery. RADEV1 remains experimental; this is recorded as a backend
follow-up and is not presented as a dashboard failure.

## v0.1.26 panel spacing and RADEV1 default

The receiver panel continues to inherit Kiwi's native typography (`DejaVu
Sans`, with Verdana, Geneva and generic sans-serif fallbacks). Its content is
now grouped into intro, action, tuning, receiver, decoder-status and footer
sections. The panel adds modest 8-12 px section gaps, 3 px status-row spacing,
12 x 14 px internal padding and a subtle one-pixel divider above decoder
status. No independent font or global Kiwi style is introduced.

Kiwi's `w3_*` helpers emit `id-*` style tokens as classes. v0.1.26 therefore
uses class selectors so both the new layout and the extension's existing aqua
status-value rules actually apply. RADEV1 is the initial mode when its Admin
feature gate is on; a Kiwi with RADEV1 disabled automatically falls back to
700D. The fixed 700D reference Test remains unchanged.

A real browser verified v0.1.26 in the ordinary extension menu, RADEV1 selected
by default, the native font stack, all computed spacing values and the rendered
status divider. A RADEV1 session reached backend `rade-v1`, Reporter `online`
and zero dropped frames. Stop returned Reporter to `enabled (idle)` and the
decoder guest to zero sessions and no camper. Fourteen Kiwi-overlay tests and
15 Reporter tests pass. The production binary SHA-256 and BuildID are recorded
above; v0.1.25 is retained as the immediate atomic rollback.

The post-deployment soak passed 41/41 samples. Every sample reported active
v0.1.26, firmware 1.901, healthy service/status/root HTML, zero users, zero
deployment wrappers and zero critical log matches. The pre-change streamed
configuration archive contains 39 entries and has SHA-256
`019d115f294d086a537b2b37f6b0a007928ebf69a0b13a5c79876ffcbbb01252`.
Ignored evidence is stored under
`backups/freedv-v0-1-26-deployment-20260716T085800Z/`.

## Reporter v0.1.28 RX codec publication

The RX-only Reporter sidecar now publishes the selected FreeDV codec as an
empty-callsign `rx_report`. Frequency changes use a Socket.IO acknowledgement
before the codec report, preventing the Reporter server's frequency-change RX
reset from racing and clearing the mode. A ten-second activity refresh handles
the server's current behavior of not replaying the last RX report to web
viewers who open the page after the decoder session starts. No `tx_report` is
sent.

The stale-session safety timeout is 15 seconds. Decoder status is normally
delivered every 250 ms with incoming Kiwi audio; the longer grace period avoids
dropping Reporter presence during a brief sound-stream gap while still cleaning
up a lost local Stop event promptly.

A real browser started a normal 700D session and verified the public ZL1SXG row
as `Receive Only`, client `KiwiSDR-FreeDV/0.1.28`, RX Mode `700D`, RX callsign
`--` and TX Mode `N/A`. The same RX Mode appeared after reloading the Reporter
page mid-session and waiting for the refresh. Stop removed the public presence.
Fifteen Reporter unit tests cover identity, RX-only authentication, session
precedence, restart recovery, stale-state expiry, codec payload and publication
ordering; all 13 Kiwi-overlay regression tests also pass.

The final 41-sample, ten-minute decoder-guest soak passed while a real listener
used FreeDV for most of the window. Active samples consistently showed one
session, camper connected and Reporter online; the listener's Stop transitioned
cleanly to zero sessions, no camper and Reporter disabled. Both services stayed
active, health remained `ok`, the health listener remained loopback-only and no
critical decoder or Reporter log matches occurred. A final v0.1.28 browser test
reconfirmed immediate and late-viewer RX Mode `700D`, then removed the public
presence on Stop.

## v0.1.24 returned-status relay and Reporter cleanup

The decoder was healthy, camped and processing audio while the browser remained
at `waiting-for-decoder`. The failure was isolated to the Kiwi's `rev_txt`
handoff: the generic receiver callback could be replaced during the
monitor-to-camper transition, so valid decoder status was silently lost.
v0.1.24 routes the authenticated camper's FreeDV `rev_txt` directly to the
FreeDV handler, retains generation and payload validation, and records one
bounded diagnostic per outcome and generation without logging status payloads
or secrets.

A real browser reproduced the old failure on v0.1.23, then verified v0.1.24.
RADEV1 reached `running`, backend `rade-v1` and Reporter `online` in under three
seconds with one decoder session and zero dropped frames. Stop returned the
decoder to zero sessions and no camper. The bundled 700D Test progressed from
6% to 81% and completed at `100% / test passed`; Reporter correctly showed
`enabled (test excluded)` during the test. A normal 700D session reached
backend `codec2` and Reporter `online`.

The public Reporter page listed ZL1SXG at 7.0200 MHz as `Receive Only` with
client `KiwiSDR-FreeDV/0.1.24`, then removed the row after Stop. The Reporter
sidecar now expires session state after three seconds without decoder events,
so a lost local UDP stop datagram cannot leave a stale public presence. The
stale-session behavior and the existing identity, RX-only, precedence,
reconnect and duplicate-suppression behavior are covered by 12 Reporter unit
tests; 13 Kiwi-overlay regression checks also pass.

The pre-change streamed archive is
`backups/kiwi-config-20260716T054648Z/kiwi.config.tgz`. It contains 39 entries
and has SHA-256
`01123957d3d9e2c5d561ea44db914f7f36d22da9d059e2f617e1416e62236e9d`.
The source rollback copy is `/root/freedv-rollbacks/20260716T055500Z`.

The post-deployment idle soak passed 41/41 Kiwi samples and 41/41
decoder-guest samples. Every Kiwi sample reported active v0.1.24, firmware
1.901, healthy service/status/root HTML, zero listeners, zero deployment
wrappers and zero critical log matches. Every decoder sample reported both
services active, private loopback health only, Kiwi connected, no camper, zero
sessions, Reporter disabled and zero critical matches. The ignored evidence is
stored under `backups/freedv-v0-1-24-deployment-20260716T062850Z/`.

FreeDV remains visible to ordinary users without developer mode. Only FreeDV
was removed from `extint.excl_devl`; the other developer extensions remain
hidden. RADEV1 is separately hidden from the mode selector whenever its Kiwi
administrator flag is off.

## v0.1.23 Help guide

The built-in Help modal now explains the experimental RADEV1 receive path,
including the external decoder guest, portable RADE implementation, FARGAN
speech synthesis, 8 kHz modem input, 16 kHz decoded speech and the separate
decoder/Kiwi feature gates. The Calling frequencies section is generated from
the same data as the extension selector and lists all 18 common entries from
160 metres through QO-100. The modal also links directly to the public GitHub
repository for installation, architecture, mode and rollback documentation.

A real browser loaded FreeDV from the normal extension menu, confirmed version
0.1.23, opened the scrolling Help modal and observed the complete RADEV1 text,
all calling-frequency entries and the correct public repository URL. The
decoder service was unchanged for this Help-only release, so its retained
snapshot set was left unchanged. The post-deployment idle soak passed 41/41
Kiwi samples and 41/41 decoder-guest samples with no service failures, critical
log matches, sessions, campers or orphan deployment wrappers.

## Kiwi storage cleanup

The Kiwi eMMC cleanup on 2026-07-16 reduced filesystem use from 94% to 80%,
increasing available space from 226 MiB to 683 MiB. Before deletion, the active
v0.1.23 binary, immediate v0.1.22 rollback and stock 1.901 baseline were checked
against their recorded SHA-256 values. The same checks passed after cleanup.

The cleanup removed superseded v0.1.20 and v0.1.21 release binaries, obsolete
FreeDV staging and transfer directories, two sparse core files and a temporary
configuration archive whose SHA-256 exactly matched the verified local backup.
It retained the current release, immediate rollback, stock baseline, Kiwi
source tree, build tree, configuration, rollback archive and deployment
evidence.

Persistent system journal use was reduced from 352 MiB to 64 MiB and capped at
64 MiB with 256 MiB reserved free. `/tmp` fell from 113 MiB to 112 KiB. Five
post-cleanup receiver samples verified the service, root page, Admin page,
`/status`, firmware version and zero-listener state. Decoder health remained
OK with zero sessions and no camper. The ignored operational manifest is stored
under `backups/kiwi-storage-cleanup-20260716T020214Z/`.

## v0.1.22 Test and Reporter state reliability

The browser Test timeout is now split into two observable stages. The first
watchdog waits for the authenticated decoder camper to report `running`; that
state marks the deterministic reference signal as armed. A separate five-second
watchdog then checks that Kiwi reference-audio progress actually begins. This
prevents a late but healthy camper acknowledgement from producing the previous
generic "did not arm" message, while still detecting a stalled Kiwi audio path.

Reporter state now distinguishes configuration from presence. An opted-in but
stopped extension shows `enabled (idle)`, Test shows
`enabled (test excluded)`, and normal Start progresses through `connecting` to
`online`. A real browser observed the v0.1.22 Test reach running in 0.5 seconds,
begin reference progress within one second, and finish at `100% / test passed`
with no timeout. A normal 700D Start reached Reporter `online` in 1.5 seconds.
The public FreeDV Reporter page showed the configured station as `Receive Only`,
client `KiwiSDR-FreeDV/0.1.22`, at 7.0200 MHz, and removed the row immediately
after Stop. The panel then returned to `enabled (idle)`.

The post-deployment idle soak passed 41/41 Kiwi samples and 41/41 decoder-guest
samples. Kiwi firmware 1.901, root HTML, `/status`, both services, the private
health listener and outbound Kiwi connection remained healthy; users, sessions,
campers, wrappers and critical log matches remained zero.

## v0.1.18 Reporter correctness and recovery

The earlier sidecar treated the generic Socket.IO connection callback as proof
that FreeDV Reporter had accepted the station. The upstream server uses
`always_connect`, so transport connection can occur before authentication and
application registration finish. v0.1.18 waits for the server's explicit
`connection_successful` event; a rejection, disconnect or timeout now becomes
an error instead of a false `online` state.

Frequency publication no longer waits for modem sync. The current receiver
frequency is sent as soon as a normal FreeDV session starts; a synchronized
session still wins selection if multiple sessions are later enabled. Periodic
private status events now repeat the administrator-owned Reporter settings so
an independently restarted sidecar reconstructs the session and reconnects.
No listener name, browser identity or listener address is included.

A real browser and the public Reporter page confirmed the configured RX-only
station with decoder version `KiwiSDR-FreeDV/0.1.18`, its locator/message and
`7.0200 MHz`. Restarting `freedv-reporter.service` while the decoder remained
active restored `online` and the same listing within five seconds. Stop changed
the panel and health endpoint to `disabled` and removed the public row.

## Backup and rollback gate

The current pre-deployment streamed archive is
`backups/kiwi-config-20260716T005715Z/kiwi.config.tgz`. It contains 39 entries
and has SHA-256
`3011117b81693c752c813bfaf55dec361ebdaceff17b21d86e8c0f701841c499`.
The stock baseline checksum, root page, `/status`, two zero-listener readings,
decoder snapshot and shared-secret hash match all passed before activation. The
secret itself was never displayed or copied into the repository.

Software and configuration rollback are available. Physical eMMC recovery is
still unavailable until a supported Kiwi backup microSD card is created.

The v0.1.19 pre-change streamed archive is
`backups/kiwi-config-20260715T161826Z/kiwi.config.tgz`. It contains 39 entries
and has SHA-256
`a96ffe3d796905001748cc4ed46ceadc48a33c7da6bac419fb0cca91463dc9f9`.
The deployment preserved v0.1.16 as the immediate atomic rollback and created
source rollback copy `/root/freedv-rollbacks/20260715T162237Z` before applying
the overlay.

The v0.1.20 pre-change streamed archive is
`backups/kiwi-config-20260715T184611Z/kiwi.config.tgz`. It contains 39 entries
and has SHA-256
`e023f564a7192d4628f733dc8255b57ecf2d355da815cb09c5d52e45fe704483`.
The deployment preserved v0.1.19 as the immediate atomic rollback and created
source rollback copy `/root/freedv-rollbacks/20260715T184843Z` before applying
the overlay. The candidate passed the pinned-source, ordinary-menu,
optimized-asset, embedded-data and production-ARM checks before activation.

The v0.1.21 pre-change streamed archive is
`backups/kiwi-config-20260715T193403Z/kiwi.config.tgz`. It contains 39 entries
and has SHA-256
`52e68b629928b2f5801a6d4c4571c0b713b765bd313750bac4dd5f070c357dee`.
The deployment preserved v0.1.20 as the immediate atomic rollback and created
source rollback copy `/root/freedv-rollbacks/20260715T193603Z` before applying
the overlay. Decoder snapshot `pre-test-race-v0-1-19` was taken before the
v0.1.19 service upgrade.

The v0.1.22 pre-change streamed archive is
`backups/kiwi-config-20260715T235938Z/kiwi.config.tgz`. It contains 39 entries
and has SHA-256
`e71c72ef44ce379675e6ec18cd992a322720bce33299796e5b065ae9db7c8a33`.
The deployment preserved v0.1.21 as the immediate atomic rollback and created
source rollback copy `/root/freedv-rollbacks/20260716T000329Z`. Decoder snapshot
`pre-reporter-v0-1-22` was taken before the Reporter-only sidecar upgrade.

## v0.1.21 deterministic Test handshake

The reported failure was reproduced in a real browser: the panel remained at
`Test: 0% / State: testing`, the decoder camped and received SND packets, but
the reference signal never armed and decoded frames remained zero. Repeating
the decoder's running status alone did not resolve it; 233 status updates were
sent while the test remained stuck. This proved the failure was a routing race,
not insufficient decoder CPU.

The first `rev_txt` running status could arrive while Kiwi was still changing
the connection from MON to SND, before returned-status routing was ready. The
final handshake now uses the already authenticated job-control path: the first
response advertises `test_ready=false`; after the decoder processes the camper
acknowledgement and polls again, Kiwi queues `test_ready=true` and then starts
the reference recording. Decoder v0.1.19 also repeats running status while
waiting, and the v0.1.21 panel fails clearly after 15 seconds if arming does not
begin instead of waiting indefinitely.

Three consecutive real-browser tests then armed in 1.3-2.4 seconds and each
reached `100% / test passed`, with 85 decoded frames in total, zero dropped
frames and Reporter disabled. Each completion returned the decoder to zero
sessions and no camper.

After acceptance, inactive Kiwi releases v0.1.13-v0.1.16 and v0.1.19 were
archived locally as
`backups/retired-kiwi-releases-before-v0-1-21-cleanup.tgz` (SHA-256
`ce231054086c5d96541da9a4570bd5c9a4f96b513cc65b220759846494950bef`)
and removed from eMMC. The stock baseline, active v0.1.21 and immediate v0.1.20
rollback remain on the Kiwi; free space increased from 147 MB to 284 MB.

## Decoder snapshot retention

After v0.1.19 passed browser acceptance and the 41-sample soak, 17 superseded
decoder-guest snapshots were removed. The guest now retains only:

- `clean-debian12` - clean operating-system baseline;
- `pre-radev1-v0-1-15` - architectural checkpoint before RADEV1; and
- `pre-dashboard-openwebrx-palettes` - immediate rollback for the active
  OpenWebRX palette assets and decoder service.

The cleanup did not stop or modify the active guest. Post-cleanup checks showed
both services active, decoder v0.1.19 healthy and connected to the Kiwi, zero
sessions and Reporter disabled. After v0.1.22 acceptance, the superseded
`pre-test-race-v0-1-19` snapshot was also removed. After v0.1.24 acceptance,
`pre-reporter-v0-1-22` was superseded by `pre-reporter-v0-1-24` and removed.
After Reporter v0.1.28 acceptance, the v0.1.24-v0.1.27 Reporter snapshots were
superseded by `pre-reporter-v0-1-28` and removed.
After decoder v0.1.21 acceptance, `pre-dashboard-v0-1-20` was superseded by
`pre-dashboard-lan-v0-1-21` and removed. The Reporter sidecar itself was
unchanged and remains covered by the new immediate rollback snapshot.
After the OpenWebRX palette acceptance, `pre-dashboard-lan-v0-1-21` was
superseded by `pre-dashboard-openwebrx-palettes` and removed.
Future decoder deployments use the dry-run-first
`tools/prune-decoder-snapshots.ps1` helper after acceptance and soak testing.

## v0.1.20 common calling frequencies

The extension panel now provides 18 common FreeDV activity frequencies from
160 metres through QO-100. Each entry tunes the displayed RF frequency and
applies its listed sideband. The automatic profile also handles the 60-metre
USB exception rather than applying the general below-10-MHz LSB rule there.

A real browser verified:

1. The normal extension menu exposed FreeDV v0.1.20 and the selector contained
   all 18 supplied entries.
2. Selecting 5.4035 MHz tuned the receiver to 60 metres USB with the 700D
   800-2,200 Hz filter.
3. Selecting 7.177 MHz tuned the receiver to 40 metres LSB with the 700D
   -2,200 to -800 Hz filter.
4. On this normal 0-30 MHz Kiwi, selecting 10489.640 MHz QO-100 showed the
   downconverter/transverter guidance, reset the selector and left the
   existing 7.177 MHz tune unchanged.
5. Selecting the most-common 14.236 MHz entry tuned USB and Help documented
   the list, 60-metre exception, QO-100 offset requirement and Start behavior.
6. The bundled 700D test reached `100% / test passed`, returned decoded audio,
   reported zero dropped frames and kept Reporter disabled. Closing the
   extension restored normal USB receiver mode and returned the decoder to
   zero sessions with no camper.

## v0.1.19 sideband and filter profiles

The extension now follows the amateur HF voice convention automatically:
below 10 MHz it selects LSB, covering 40 metres and the lower-frequency bands;
at 10 MHz and above it selects USB. A retune or manual receiver-mode change
reapplies the correct sideband while FreeDV is open. Closing the extension
restores the receiver mode and passband that were active before it opened.

Each HF mode uses its upstream occupied bandwidth centred at 1,500 Hz, plus
200 Hz of tuning/acquisition headroom on each edge. The panel displays the
active sideband and signed filter limits. A real browser verified:

1. At 7.020 MHz, 700D selected LSB with a -2,200 to -800 Hz filter.
2. At 14.236 MHz, 700D selected USB with an 800 to 2,200 Hz filter.
3. At 14.236 MHz, selecting 1600 changed the filter to 725-2,275 Hz and
   selecting 700E changed it to 550-2,450 Hz.
4. Help documented the 10 MHz sideband boundary, occupied-bandwidth profiles,
   filter headroom and the 2400A/2400B integration limitation.
5. The bundled 700D test reached `100% / test passed`; the decoder showed one
   camper/session, returned 24 decoded frames, zero dropped frames and
   Reporter disabled. Completion and Close returned it to zero sessions,
   un-camped and Reporter disabled.
6. Closing at 14.236 MHz restored the pre-extension USB mode.

The v0.1.19 Kiwi build passed the pinned-source, extension-registration,
ordinary-menu, optimized-asset and production-ARM candidate checks before the
atomic restart. No automatic rollback occurred.

## v0.1.16 reliability changes

The v0.1.15 decoder could remain connected but stop making progress when its
synchronous Kiwi WebSocket read blocked after a lost response. Its independent
watchdog thread continued notifying systemd, so the service and old health
endpoint incorrectly remained green. Additional CPU cores could not resolve
that blocked control path.

v0.1.16 ties `/healthz`, metrics and watchdog notification to a monotonic
heartbeat updated by the real Kiwi control loop. A loop older than 15 seconds
is degraded and causes the process to exit for systemd recovery. A deliberate
`SIGSTOP` test replaced the frozen decoder and restored a connected, idle
service in approximately 32.5 seconds. The resulting intentional restart count
is one and did not increase during the following soak.

The Kiwi now installs its reverse-status callback defensively on Setup, Start
and Test, and relays decoded `rev_txt` through the standard encoded extension
helper. A `test_ready` handshake prevents the decoder guest from consuming live receiver noise
before the bundled recording is armed. Reference transport tests passed all 12
byte-order/rate/first-packet combinations, and the standalone 700D and RADEV1
reference decoders both passed.

## Legacy v0.1.16 RADEV1 build evidence

- RADE C pin:
  `peterbmarks/radae_nopy@6e6fff3fc0546363693b60b52f463e08c71117e6`
- FARGAN/Opus pin:
  `940d4e5af64351ca8ba8390df3f555484c567fbb`
- decoder source archive SHA-256 used for the v0.1.16 build:
  `74787486ed812c7783a3c35bb15e2662a7931a9b0dc00cdb419cda3298e194ae`
- Kiwi overlay archive SHA-256:
  `10672107cd2d061f3b52b375549fed68b86ba9185fdd94f89f66ba60ee1188ba`
- RADEV1 reference test executable SHA-256:
  `0b1b33467c441fe4d191374461adf66136b56b0d3441dbab55382a5ed33a11cc`
- generated reference waveform SHA-256:
  `41352c3d6d7c97966a1f8646420aac83f8594b8ecc35c81d632f66b9ed6dc578`

The pinned reference synchronized, produced 181,600 samples of 16 kHz speech
and decoded at real-time factor 0.0216. The queue-overflow/reset and
between-frame status persistence checks also passed. An eight-worker,
20-repetition stress run passed the 0.50 headroom gate at per-worker real-time
factor 0.0855 with peak container memory 385,695,744 bytes.

After acceptance, the obsolete 667 MB `/opt/radae_decoder` tree, old
`webrx_rade_decode` tool and legacy commit marker were removed. They remain
recoverable from snapshot `pre-radev1-v0-1-15`. That release used
`radae_nopy`; decoder v0.1.23 subsequently migrated the live service to
`freedv/rade_c@a36161bce0fb37daf3f4602344b095f6817dddb1`, as recorded in the
current reliability section.

## v0.1.16 browser and transport acceptance

A real browser confirmed:

1. FreeDV v0.1.16 appears in the normal extension menu and visibly credits and
   links to the FreeDV project, Codec2 and RADE.
2. With the admin flag off, the selector contains only the seven legacy modes.
3. Help opens and includes the RADEV1 bandwidth, sample-rate, sync-gate and
   enablement guidance.
4. After enabling both gates, RADEV1 appears in the selector.
5. A normal RADEV1 session reached `running / rade-v1 / sync no`; the decoder moved to
   one camper/session, Reporter reached online and dropped frames remained 0.
6. With no synchronized RADE signal, no decoded frames were returned; the
   Kiwi return-audio gate therefore supplied silence instead of
   analogue/static audio.
7. Stop returned the browser to `stopped`, the decoder to zero/un-camped and Reporter to
   disabled. A following deterministic 700D bundled test reached
   `100% / test passed`, with zero drops and Reporter disabled.

Live on-air RADEV1 speech remains to be validated when a suitable transmission
is available; the codec itself has passed the generated reference waveform.

## Stability evidence

From 2026-08-27 10:11:13 UTC through 10:21:18 UTC, the optional per-listener
Reporter-message release completed parallel 41-sample soaks at 15-second
intervals:

- Kiwi: 41/41 samples passed with `freedv-v0-1-41` active on firmware 1.902,
  healthy service/status/root HTML, the complete 212,988-byte browser bundle,
  no deployment wrappers and zero critical journal matches. A brief normal
  public connection did not affect health or create a FreeDV job.
- Decoder guest: 41/41 samples passed with decoder 0.1.38 connected, both
  services active, zero sessions, no camper, Reporter disabled and zero
  critical matches.
- A real browser confirmed the optional message renders without clipping,
  persists only in that browser and leaves per-page Reporter consent off after
  reload. A non-reporting RADEV1 smoke session reached the external backend
  with zero dropped frames and returned to zero sessions on Stop.
- Kiwi binary SHA-256:
  `4cb6f4bd47b418d92fa8e0153a0c1443098cd7fc19bc16c93dff5a5f3fab0c98`.
- Kiwi BuildID: `3a09354442c0cb2aa025c2effe0fd6eca12dc84a`.
- Pre-change streamed configuration archive SHA-256:
  `a21dbc8751f8d8538798a00e75d4caab75bb4b181018a46e2ab07a0ed020a9c0`.
- Kiwi soak log SHA-256:
  `bc8fe701cb8be829da00f15f5a87f2442fb9ecd4af264ee452c0c9e8ff05763a`.
- Decoder soak log SHA-256:
  `074639ce9f605c7d9b6dce441ace51f0df9a6523f8665698e06259a3f0c30ff9`.
- Ignored evidence directory:
  `backups/listener-reporter-message-v0-1-41-20260827T102118Z/`.
- Post-acceptance cleanup retained v0.1.40 as the immediate Kiwi rollback and
  both stock baselines. Superseded v0.1.39 and v0.1.41 build staging were
  removed, leaving 496 MB free. No decoder snapshot was added or removed
  because the deployed decoder and Reporter sidecar were unchanged.

No test identity or message was submitted to the public Reporter during
acceptance. The existing Reporter mock suite verifies `message_update`; final
public rendering is left to a listener using their own identity, optional
message and explicit opt-in.

From 2026-08-27 09:36:31 UTC through 09:46:45 UTC, the per-listener Reporter
release completed parallel 41-sample soaks at 15-second intervals:

- Kiwi: 41/41 samples passed with `freedv-v0-1-40` active on firmware 1.902,
  healthy service/status/root HTML, the complete 212,988-byte browser bundle,
  no deployment wrappers and zero critical journal matches. A normal public
  listener joined for the final five samples without affecting health.
- Decoder guest: 41/41 samples passed with decoder 0.1.38 connected, both
  services active, zero sessions, no camper, Reporter disabled and zero
  critical matches.
- A real browser confirmed that listener callsign and locator are normalized
  immediately, saved only in that browser, and shown as Reporter-ready without
  publishing. Consent reset after page reload while the saved identity
  remained. An unreported RADEV1 session reached the external backend with
  zero dropped frames and returned cleanly to zero sessions on Stop.
- Kiwi binary SHA-256:
  `7d7297417c413a486415836aefd889e5c83b15384fd64c6b1c78a78c7430c646`.
- Kiwi BuildID: `f90b0492ace04acc4964689c1bbe7343c4c7179b`.
- Pre-change streamed configuration archive SHA-256:
  `2ba92a0f172f2df1227d7e1f195ecbc8fb96290ba12a1125ffb77be2e5f10847`.
- Kiwi soak log SHA-256:
  `621c9f605a64c92bfd6d0b3aefa3f2f4ea157d936d0e4cd3728185d5f15c0560`.
- Decoder soak log SHA-256:
  `7be8543f05c9058c7573c87dcc0604a04dcc435ee7220d5c661fb7bd03b04d60`.
- Ignored evidence directory:
  `backups/listener-reporter-v0-1-40-20260827T094645Z/`.
- Post-acceptance cleanup retained Kiwi v0.1.39 as the immediate rollback,
  both stock firmware baselines, decoder snapshot `pre-decoder-v0-1-38`, the
  clean Debian baseline and the intentional RADEV1 checkpoint. Superseded Kiwi
  releases v0.1.37/v0.1.38, build staging and snapshot
  `pre-decoder-v0-1-37` were removed, leaving 497 MB free on the Kiwi.

No fabricated or owner identity was submitted to the live Reporter during
acceptance. The Reporter protocol and identity switching are covered by the
automated mock-server suite; final live publication is deliberately left to a
listener using their own valid identity and explicit opt-in.

From 2026-07-15 19:48:41 UTC through 19:58:32 UTC, the Test-race fix completed
fresh, parallel 41-sample soaks at 15-second intervals:

- Kiwi: 41/41 samples passed with v0.1.21 active, firmware 1.901, healthy
  service/status/root HTML, no deployment wrappers, zero critical matches and
  zero `kiwid.service` restarts.
- Decoder guest: 41/41 samples passed with decoder v0.1.19 connected and
  healthy, both services active, zero sessions, no camper, Reporter disabled
  and zero critical matches. Its two restart-count entries occurred during
  the preceding Kiwi restart/reconnection window and did not increase during
  the accepted browser tests or soak.
- Kiwi soak log SHA-256:
  `e4dd569758479d1c60c470a90a04738b629a0f202038529d852bbcfe32b56672`.
- Decoder soak log SHA-256:
  `a4569705d3e1ab42b679c230b2d18a4e78dc77f4efcc6a86b720409390b74382`.
- Ignored evidence directory:
  `backups/freedv-test-race-v0-1-21-20260715T194813Z/`.

From 2026-07-15 19:07:20 UTC through 19:17:10 UTC, v0.1.20 completed fresh,
parallel 41-sample soaks at 15-second intervals:

- Kiwi: 41/41 samples passed with v0.1.20 active, firmware 1.901, healthy
  service/status/root HTML, no deployment wrappers, zero critical journal
  matches and zero `kiwid.service` restarts after activation.
- Decoder guest: 41/41 samples passed with both services active, decoder
  v0.1.18 healthy and connected, zero sessions, no camper, Reporter disabled
  and zero critical matches.
- Kiwi soak log SHA-256:
  `64673d926afbc4df3ead355a77fa8d539176d69feee02f047708ab9ac937479c`.
- Decoder soak log SHA-256:
  `a3a594e3413ef753c0ae10a0965dc1acf445bc0a2758d7c7619b127e870bf937`.
- Ignored evidence directory:
  `backups/freedv-v0-1-20-20260715T190653Z/`.

From 2026-07-15 17:36:35 UTC through 17:46:35 UTC, v0.1.19 completed fresh,
parallel 41-sample soaks at 15-second intervals:

- Kiwi: 41/41 samples passed with v0.1.19 active, firmware 1.901, healthy
  service/status/root HTML, no deployment wrappers, zero critical journal
  matches and zero `kiwid.service` restarts after activation.
- Decoder guest: 41/41 samples passed with both services active, decoder
  v0.1.18 healthy and connected, zero sessions, no camper, Reporter disabled
  and zero critical matches.
- Kiwi soak log SHA-256:
  `44f5fa5adb2ab3ac39ba2ba52e2dac37cf91ca68c317241fb434c5432efc340f`.
- Decoder soak log SHA-256:
  `7f2ab1da13d1f04ad5e75da0bcfc420bb231ee4f9f46818d4a4a4863e50c5ff3`.
- Ignored evidence directory:
  `backups/freedv-v0-1-19-20260715T173601Z/`.

From 2026-07-15 11:32:56 UTC through 11:43:05 UTC:

- Kiwi: 41/41 samples passed at 15-second intervals. Every sample showed
  v0.1.16 active, firmware 1.901, healthy service/status/root HTML, no
  deployment wrappers and zero critical journal matches.
- Decoder guest: 41/41 samples passed. Every sample showed both services active, decoder
  0.1.16 healthy, Kiwi connected, zero sessions, un-camped and Reporter
  disabled.
- Final `NRestarts` was zero for `kiwid.service`. Decoder `NRestarts` remained
  one from the intentional pre-soak hang test and did not increase during the
  41 samples.

The ignored local evidence directory is
`backups/freedv-v0-1-16-20260715T114305Z/`.

Reporter v0.1.18 also completed a separate active-session soak from
2026-07-15 15:23:42 UTC through 15:33:42 UTC. All 41 samples required and
observed one camper/session, Reporter `online`, decoder release `0.1.18`, a
fresh Kiwi heartbeat, both services active and zero critical matches. The
ignored evidence log contains 41 records and has SHA-256
`c37486deb8015f5aa8c1c5c7e0d9b1e62746248134365da2f31184de704c50ac`.
After the soak, Stop returned to zero sessions/un-camped/disabled; both service
restart counters were zero and the error-priority journal was empty.

## Follow-up

Validate live RADEV1 and legacy speech mode by mode when suitable transmissions
are available. 2400A/2400B still require the wider 48 kHz and VHF/FM receive
paths described in [modes.md](modes.md). Obtain a supported Kiwi backup microSD
and rotate the Kiwi/Proxmox credentials disclosed during development.
