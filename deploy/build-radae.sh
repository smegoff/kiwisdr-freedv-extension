#!/usr/bin/env bash
set -euo pipefail

# FreeDV-maintained portable C implementation. V2 has a separate default-off
# gate in the decoder and Kiwi; installing this library does not enable it.
pin=79e3374f1cebd8bbccf037243c7f6d83b1ebac14
opus_pin=940d4e5af64351ca8ba8390df3f555484c567fbb
prefix=${FREEDV_RADE_PREFIX:-/usr/local}
[[ $prefix == /usr/local || $prefix == "/opt/freedv-codecs/$pin" ]] || exit 2
src=/opt/rade_c-$pin
build=$src/build-kiwi
include_root="$prefix"/include/freedv-rade
library_root="$prefix"/lib/freedv-rade

[[ $EUID -eq 0 ]] || { echo "run as root" >&2; exit 2; }
if [[ ${FREEDV_BUILD_DEPS_READY:-0} != 1 ]]; then
apt-get -o Acquire::ForceIPv4=true update
DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::ForceIPv4=true install -y --no-install-recommends \
  build-essential ca-certificates cmake git autoconf automake libtool pkg-config patch unzip
fi

if [[ ! -d $src/.git ]]; then
  git clone https://github.com/freedv/rade_c.git "$src"
fi
git -C "$src" fetch origin "$pin"
git -C "$src" checkout --detach "$pin"
[[ $(git -C "$src" rev-parse HEAD) == "$pin" && -z $(git -C "$src" status --porcelain --untracked-files=no) ]] || exit 3


cmake -S "$src" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_BUILD_RPATH="$prefix/lib"
cmake --build "$build" --target rade_rx_wav rade_tx_wav --parallel 2

opus_src=$(find "$build" -type d -path '*/build_opus-prefix/src/build_opus' -print -quit)
[[ -n $opus_src && -f $opus_src/.libs/libopus.a ]] || {
  echo "pinned FARGAN/Opus archive was not produced" >&2
  exit 1
}
grep -Fq "$opus_pin" "$src/cmake/BuildOpus.cmake" || {
  echo "unexpected FARGAN/Opus revision" >&2
  exit 1
}

install -d -m 0755 "$prefix/bin" "$include_root/rade" "$include_root/opus" "$library_root" \
  "$prefix"/share/freedv-rade
find "$src/src" -maxdepth 1 -type f -name '*.h' -exec install -m 0644 {} "$include_root/rade/" \;
for directory in dnn celt include; do
  rm -rf "$include_root/opus/$directory"
  install -d -m 0755 "$include_root/opus/$directory"
  find "$opus_src/$directory" -maxdepth 1 -type f -name '*.h' \
    -exec install -m 0644 {} "$include_root/opus/$directory/" \;
done
find "$opus_src" -maxdepth 1 -type f -name '*.h' -exec install -m 0644 {} "$include_root/opus/" \;

install -m 0644 "$opus_src/.libs/libopus.a" "$library_root/libopus-fargan.a"
install -m 0755 "$build/src/rade_rx_wav" "$prefix"/bin/rade_rx_wav
install -m 0755 "$build/src/rade_tx_wav" "$prefix"/bin/rade_tx_wav
install -m 0644 "$src/wav/david_vk5dgr.wav" "$prefix"/share/freedv-rade/input_sample.wav
install -m 0644 "$src/FDV_offair.wav" "$prefix"/share/freedv-rade/FDV_offair.wav
install -m 0644 "$src/LICENSE" "$prefix"/share/freedv-rade/LICENSE

rade_library=$(find "$build/src" -maxdepth 1 -type f -name 'librade.so.*' -print | sort | tail -1)
[[ -n $rade_library ]] || { echo "librade was not produced" >&2; exit 1; }
install -m 0755 "$rade_library" "$prefix"/lib/librade.so.0.1
ln -sfn librade.so.0.1 "$prefix"/lib/librade.so
if [[ $prefix == /usr/local ]]; then ldconfig; fi

printf '%s\n' "$pin" > "$prefix"/share/freedv-rade/rade_c.commit
printf '%s\n' "$opus_pin" > "$prefix"/share/freedv-rade/opus-fargan.commit
"$prefix"/bin/rade_rx_wav --help >/dev/null
"$prefix"/bin/rade_tx_wav --help >/dev/null
echo "FreeDV rade_c library installed at $pin; V2 remains separately feature-gated"
