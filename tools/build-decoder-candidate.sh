#!/usr/bin/env bash
set -euo pipefail

release=${1:-0.1.42}
archive=${2:-/root/freedv-v0-1-42-decoder.tgz}
candidate="/opt/kiwi-freedv-v${release//./-}"
rade_pin=79e3374f1cebd8bbccf037243c7f6d83b1ebac14
prefix=${FREEDV_RADE_PREFIX:-/usr/local}
opus_pin=940d4e5af64351ca8ba8390df3f555484c567fbb

[[ $EUID -eq 0 ]] || { echo "run as root" >&2; exit 2; }
[[ -f $archive ]] || { echo "candidate archive not found: $archive" >&2; exit 2; }
[[ ! -e $candidate ]] || { echo "candidate directory already exists: $candidate" >&2; exit 2; }
[[ $(cat "$prefix"/share/freedv-rade/rade_c.commit 2>/dev/null) == "$rade_pin" &&
   $(cat "$prefix"/share/freedv-rade/opus-fargan.commit 2>/dev/null) == "$opus_pin" ]] || {
  echo "official RADEv1 dependency pins are missing or unexpected" >&2
  exit 3
}

install -d -m 0755 "$candidate"
tar -xzf "$archive" -C "$candidate"
cmake -S "$candidate/decoder" -B "$candidate/build" \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DRADE_LIBRARY="$prefix/lib/librade.so" \
  -DRADE_INCLUDE_DIR="$prefix/include/freedv-rade/rade" \
  -DFARGAN_INCLUDE_DIR="$prefix/include/freedv-rade/opus/dnn" \
  -DOPUS_INCLUDE_DIR="$prefix/include/freedv-rade/opus/include" \
  -DFARGAN_LIBRARY="$prefix/lib/freedv-rade/libopus-fargan.a" \
  -DCMAKE_BUILD_RPATH="$prefix/lib"
cmake --build "$candidate/build" --parallel "${FREEDV_BUILD_JOBS:-1}"
ctest --test-dir "$candidate/build" --output-on-failure
[[ -x "$candidate/build/freedv-rade-reference-test" ]] || {
  echo "RADEv1 adapter was not compiled; run deploy/build-radae.sh first" >&2
  exit 3
}
"$prefix"/bin/rade_tx_wav -v 0 \
  "$prefix"/share/freedv-rade/input_sample.wav "$candidate/build/radev1-reference.wav"
"$candidate/build/freedv-rade-reference-test" "$candidate/build/radev1-reference.wav" \
  "$candidate/build/radev1-wrapper-decoded.wav" \
  | tee "$candidate/build/radev1-reference-result.txt"
"$prefix"/bin/rade_rx_wav -v 0 "$candidate/build/radev1-reference.wav" \
  "$candidate/build/radev1-official-decoded.wav"
cmp "$candidate/build/radev1-wrapper-decoded.wav" \
  "$candidate/build/radev1-official-decoded.wav"
"$prefix"/bin/rade_tx_wav --v2 -v 0 \
  "$prefix"/share/freedv-rade/input_sample.wav "$candidate/build/radev2-reference.wav"
FREEDV_TEST_RADEV2=1 "$candidate/build/freedv-rade-reference-test" \
  "$candidate/build/radev2-reference.wav" "$candidate/build/radev2-wrapper-decoded.wav" \
  | tee "$candidate/build/radev2-reference-result.txt"
"$prefix"/bin/rade_rx_wav --v2 -v 0 "$candidate/build/radev2-reference.wav" \
  "$candidate/build/radev2-official-decoded.wav"
cmp "$candidate/build/radev2-wrapper-decoded.wav" "$candidate/build/radev2-official-decoded.wav"
sha256sum "$candidate/build/freedv-decoder" "$candidate/build/freedv-reference-test" \
  "$candidate/build/freedv-rade-reference-test" "$candidate/build/radev1-reference.wav" \
  "$candidate/build/radev1-wrapper-decoded.wav" \
  "$candidate/build/radev1-official-decoded.wav" \
  "$candidate/dashboard/index.html" "$candidate/dashboard/app.js" \
  "$candidate/dashboard/styles.css" "$candidate/public-dashboard/index.html" \
  "$candidate/public-dashboard/app.js" "$candidate/public-dashboard/styles.css"
printf '%s\n' "$candidate"
