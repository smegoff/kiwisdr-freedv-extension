#!/usr/bin/env bash
set -euo pipefail

src=${1:-$(cd "$(dirname "$0")/.." && pwd)}
kiwi=${2:-/root/KiwiSDR}
upstream_commit=c40ecb471dced33689e335689f8ffd35a54f47fa
[[ -f "$kiwi/Makefile" ]] || { echo "Kiwi source tree not found: $kiwi" >&2; exit 2; }
[[ $(git -C "$kiwi" rev-parse HEAD) == "$upstream_commit" ]] || {
  echo "Kiwi source is not pinned to $upstream_commit" >&2; exit 2;
}

release=$(date -u +%Y%m%dT%H%M%SZ)
backup="/root/freedv-rollbacks/$release"
install -d -m 0700 "$backup"
for path in extensions/FreeDV web/extensions/FreeDV rx/rx_monitor.cpp rx/rx_sound.cpp \
  web/extensions/ext.js web/extensions/ext.min.js; do
  if [[ -e "$kiwi/$path" ]]; then
    mkdir -p "$backup/$(dirname "$path")"
    cp -a "$kiwi/$path" "$backup/$path"
  fi
done
sample_dir=/root/kiwi.config/samples
for sample_name in FreeDV.clean.au FreeDV.rade.au FreeDV.rade2.au; do
  sample_path=$sample_dir/$sample_name
  if [[ -f $sample_path ]]; then
    install -d -m 0700 "$backup/kiwi.config/samples"
    cp -a "$sample_path" "$backup/kiwi.config/samples/"
  fi
done

mkdir -p "$kiwi/extensions/FreeDV" "$kiwi/web/extensions/FreeDV"
cp -a "$src/kiwi-overlay/extensions/FreeDV/." "$kiwi/extensions/FreeDV/"
cp -a "$src/kiwi-overlay/web/extensions/FreeDV/." "$kiwi/web/extensions/FreeDV/"
chmod 0644 "$kiwi/extensions/FreeDV/freedv.cpp" "$kiwi/extensions/FreeDV/freedv.h" \
  "$kiwi/web/extensions/FreeDV/FreeDV.js" "$kiwi/web/extensions/FreeDV/FreeDV.css" \
  "$kiwi/web/extensions/FreeDV/FreeDV.min.js" "$kiwi/web/extensions/FreeDV/FreeDV.min.css" \
  "$kiwi/web/extensions/FreeDV/FreeDV.min.js.gz" "$kiwi/web/extensions/FreeDV/FreeDV.min.css.gz"
install -d -m 0755 "$sample_dir"
install -m 0644 "$src/kiwi-overlay/samples/FreeDV.clean.au" \
  "$sample_dir/FreeDV.clean.au"
install -m 0644 "$src/kiwi-overlay/samples/FreeDV.rade.au" \
  "$sample_dir/FreeDV.rade.au"
install -m 0644 "$src/kiwi-overlay/samples/FreeDV.rade2.au" \
  "$sample_dir/FreeDV.rade2.au"
install -m 0644 "$src/kiwi-overlay/samples/RADE-LICENSE.txt" "$sample_dir/RADE-LICENSE.txt"
[[ $(sha256sum "$sample_dir/FreeDV.rade2.au" | awk '{print $1}') == \
  b62acd5ef5cb628429762db355aff234e52aeb76999ee099f6901d5a2ed09ff1 ]] || {
  echo "RADEv2 reference checksum mismatch" >&2; exit 3;
}
[[ $(sha256sum "$sample_dir/FreeDV.clean.au" | awk '{print $1}') == \
  426dcc677932903d863fa266fc3acfc0bbcafc63906e231a9b16fc4429e6d37a ]] || {
  echo "clean 700D reference checksum mismatch" >&2; exit 3;
}
[[ $(sha256sum "$sample_dir/FreeDV.rade.au" | awk '{print $1}') == \
  85ff073a2cc67c348b5ac956bea9b6bd028dacab00e8e7333dc29a73788e8c86 ]] || {
  echo "clean RADEV1 reference checksum mismatch" >&2; exit 3;
}

source_before="excl_devl: [ 'devl', 'FreeDV', 'digi_modes', 's4285', 'prefs' ],"
source_after="excl_devl: [ 'devl', 'digi_modes', 's4285', 'prefs' ],"
if grep -Fq "$source_before" "$kiwi/web/extensions/ext.js"; then
  patch -d "$kiwi" -p1 --batch --forward < \
    "$src/kiwi-overlay/patches/0001-publish-freedv.patch"
elif ! grep -Fq "$source_after" "$kiwi/web/extensions/ext.js"; then
  echo "unexpected ext.js developer exclusion list" >&2; exit 3
fi

python3 - "$kiwi/web/extensions/ext.min.js" <<'PY'
import pathlib
import sys

path = pathlib.Path(sys.argv[1])
before = "excl_devl:['devl','FreeDV','digi_modes','s4285','prefs']"
after = "excl_devl:['devl','digi_modes','s4285','prefs']"
text = path.read_text(encoding="utf-8")
if text.count(before) == 1 and after not in text:
    path.write_text(text.replace(before, after), encoding="utf-8")
elif text.count(after) != 1 or before in text:
    raise SystemExit("unexpected ext.min.js developer exclusion list")
PY

grep -Fq "$source_after" "$kiwi/web/extensions/ext.js"
! grep -Fq "$source_before" "$kiwi/web/extensions/ext.js"
grep -Fq "excl_devl:['devl','digi_modes','s4285','prefs']" \
  "$kiwi/web/extensions/ext.min.js"
! grep -Fq "excl_devl:['devl','FreeDV','digi_modes','s4285','prefs']" \
  "$kiwi/web/extensions/ext.min.js"

monitor_marker='freedv_monitor_poll(conn_mon, &cmd[16]'
if ! grep -Fq "$monitor_marker" "$kiwi/rx/rx_monitor.cpp"; then
  patch -d "$kiwi" -p1 --batch --forward < \
    "$src/kiwi-overlay/patches/0002-freedv-monitor-control.patch"
fi
[[ $(grep -Fc "$monitor_marker" "$kiwi/rx/rx_monitor.cpp") == 1 ]] || {
  echo "unexpected FreeDV monitor command integration" >&2; exit 3
}

status_relay_marker='if (freedv_receive_cmds(CMD_NO_KEY, cmd, camped_rx)) continue;'
if ! grep -Fq "$status_relay_marker" "$kiwi/rx/rx_monitor.cpp"; then
  patch -d "$kiwi" -p1 --batch --forward < \
    "$src/kiwi-overlay/patches/0004-freedv-direct-status-relay.patch"
fi
[[ $(grep -Fc "$status_relay_marker" "$kiwi/rx/rx_monitor.cpp") == 1 ]] || {
  echo "unexpected FreeDV direct status relay integration" >&2; exit 3
}

sound_gate_marker='bool c2s_sound_mon(int rx_chan, int bytes)'
if ! grep -Fq 'freedv_grant_t freedv_grant' "$kiwi/rx/rx_monitor.cpp"; then
  patch -F0 -d "$kiwi" -p1 --batch --forward < "$src/kiwi-overlay/patches/0006-authenticated-return.patch"
fi
[[ $(grep -Fc 'if (!freedv_return_allowed(camped_rx, freedv_grant)) continue;' "$kiwi/rx/rx_monitor.cpp") == 2 ]] || exit 3
if ! grep -Fq "$sound_gate_marker" "$kiwi/rx/rx_sound.cpp"; then
  patch -d "$kiwi" -p1 --batch --forward < \
    "$src/kiwi-overlay/patches/0003-silence-return-audio.patch"
elif ! grep -Fq 'most one per sound cadence' "$kiwi/rx/rx_sound.cpp"; then
  patch -d "$kiwi" -p1 --batch --forward < \
    "$src/kiwi-overlay/patches/0005-return-audio-pacing.patch"
fi
[[ $(grep -Fc "$sound_gate_marker" "$kiwi/rx/rx_sound.cpp") == 2 ]] || {
  echo "unexpected FreeDV return-audio silence gate" >&2; exit 3
}
grep -Fq 'memset(((char *) &s->out_pkt_real) + header_bytes, 0, bytes - header_bytes);' \
  "$kiwi/rx/rx_sound.cpp" || {
  echo "FreeDV return-audio silence payload is missing" >&2; exit 3
}
grep -Fq 'most one per sound cadence' "$kiwi/rx/rx_sound.cpp" || {
  echo "FreeDV return-audio pacing gate is missing" >&2; exit 3
}
printf '%s\n' "$release" > "$backup/release-id"
echo "$backup"
