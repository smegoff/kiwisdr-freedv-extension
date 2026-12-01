#!/usr/bin/env bash
# Offline only; does not start a camper, alter a service or transmit RF.
set -euo pipefail
[[ $# == 5 ]] || {
  echo "usage: bash $0 OLD_REFERENCE_TEST NEW_REFERENCE_TEST NEW_RADE_RX_WAV INPUT_8K_MONO_WAV NEW_OUTPUT_DIR" >&2
  exit 2
}
old=$(realpath "$1"); new=$(realpath "$2"); official=$(realpath "$3"); wave=$(realpath "$4")
umask 077
mkdir "$5" # do not overwrite previous evidence
cd "$5"
old_lib=$(ldd "$old" | awk '/librade\.so/ {print $3}')
new_lib=$(ldd "$new" | awk '/librade\.so/ {print $3}')
ref_lib=$(ldd "$official" | awk '/librade\.so/ {print $3}')
[[ -f $old_lib && -f $new_lib && -f $ref_lib ]] || exit 3
! cmp -s "$old_lib" "$new_lib" || { echo "Both harnesses resolve to identical RADE libraries" >&2; exit 3; }
cmp "$new_lib" "$ref_lib"
sha256sum "$wave" "$old" "$new" "$official" "$old_lib" "$new_lib" > inputs.sha256
for pass in 1 2 3; do
  for side in old new; do
    FREEDV_TEST_RADEV2=1 "${!side}" "$wave" "$side.wav" 2>"$side-$pass.stderr" | tee -a "$side.txt"
  done
done
"$official" --v2 -v 0 "$wave" official.wav
cmp new.wav official.wav
sha256sum -c inputs.sha256
sha256sum old.wav new.wav official.wav | tee outputs.sha256
if cmp -s old.wav new.wav; then echo "PCM identical"; else echo "PCM differs: compare timing and listen before promotion"; fi
