# Experimental RADEv2

The decoder uses the official [FreeDV C implementation](https://github.com/freedv/rade_c)
at [79e3374](https://github.com/freedv/rade_c/commit/79e3374f1cebd8bbccf037243c7f6d83b1ebac14), with unchanged
FARGAN/Opus. Upstream now considers the V2 waveform stable. The extension still gates
it separately and leaves it off by default on new installations.

Enable `FREEDV_ENABLE_RADEV2=1` in the private decoder environment and enable
the experimental RADEV2 switch in Kiwi Admin only after reference acceptance.
Processing stays on the external Debian decoder; this is not an AI-64 change.
The adapter selects `RADE_MODE_V2`, uses the reported input/feature dimensions,
and permits zero EOO bits because V2 does not supply V1 callsign metadata.

Generate a V2 recording with the pinned `rade_tx_wav --v2` and decode it through
the candidate backend. Set `FREEDV_TEST_RADEV2=1` when running
`freedv-rade-reference-test reference-v2.wav decoded-v2.wav`. The same test
checks synchronization, returned PCM, bounded overflow/reset, real-time factor
and the Kiwi 12 kHz packet cadence. A V1 waveform cannot validate V2.
The browser uses a separate bundled V2 waveform and never substitutes the
700D or V1 sample. `FreeDV.rade2.au` was generated using the previous pin (`c8a3dc1`) and its
`wav/david_vk5dgr.wav`; its SHA-256 is
`b62acd5ef5cb628429762db355aff234e52aeb76999ee099f6901d5a2ed09ff1`.

### Same-recording comparison (decoder guest, 2 December 2026)

The 11.6-second, 8 kHz V2 reference WAV (SHA-256
`ad2c804f9e24d6369677bb6298cdcc9d1b3d4392ff1b75d13d590fdea06a9893`)
went through the previous and candidate adapters in three alternating runs.
Both synchronized, produced 179,680 speech samples at 16 kHz, returned 258 Kiwi
packets and had zero cadence underruns. Median wall-time / audio-duration ratio
was 0.0166 on the previous build and 0.0149 on the candidate. This is a short
clean file, not a weak-signal or statistically significant performance benchmark.
Old, new and new upstream reference WAVs were byte-identical (SHA-256
`d70d4bc440e5b7d9c948e5bf804a2c3d39622573507661d3c71234b12cce6578`).

For an upgrade, install the candidate codec side by side: set
`FREEDV_RADE_PREFIX=/opt/freedv-codecs/<full-new-pin>` for both
`deploy/build-radae.sh` and `tools/build-decoder-candidate.sh`. Do not change the
running service's library or use a global `LD_LIBRARY_PATH`. Run
`bash tools/compare-radev2.sh OLD_TEST NEW_TEST NEW_RADE_RX_WAV ORIGINAL_WAV NEW_RESULTS_DIR`
against the very same file, not two independently generated modulations.

The station selector accepts public Reporter TX state, callsign, codec and
frequency. TX rows appear first and choose the codec when locally available.
Locators, messages and Reporter session IDs are not relayed. Updates are
authenticated with the existing Kiwi control HMAC, character/size limited,
and expire when the feed becomes stale. Reporter TX state is advisory and does
not establish that a signal is receivable at this Kiwi.
