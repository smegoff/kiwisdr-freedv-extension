#!/usr/bin/env bash
set -euo pipefail

candidate=${1:-/opt/kiwi-freedv-v0-1-42}
release=${2:-v0.1.42}
health_release=${release#v}
decoder_health_release=${3:-$health_release}
stamp=$(date -u +%Y%m%dT%H%M%SZ)
rollback="/root/freedv-rollbacks/pre-${release}-${stamp}"

[[ $EUID -eq 0 ]] || { echo "run as root" >&2; exit 2; }
[[ $release =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ && $decoder_health_release =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || exit 2
restore="$candidate/tools/restore-decoder-package.sh"
[[ -s $restore && -s $candidate/deploy/verify-camper-link.py ]] || exit 2
systemd-run -q --wait --collect -p User=freedv -p EnvironmentFile=/etc/freedv-decoder/decoder.env \
  /usr/bin/python3 "$candidate/deploy/verify-camper-link.py"
[[ -x $candidate/build/freedv-decoder ]] || { echo "decoder candidate missing" >&2; exit 2; }
[[ -f $candidate/reporter/reporter.py ]] || { echo "Reporter candidate missing" >&2; exit 2; }
[[ $(systemctl is-active freedv-decoder.service) == active ]] || exit 3
[[ $(systemctl is-active freedv-reporter.service) == active ]] || exit 3
[[ $(/usr/bin/wget -qO- http://127.0.0.1:8074/metrics | awk '/^freedv_sessions / {print $2}') == 0 ]] || {
  echo "a FreeDV session is active" >&2; exit 3;
}

install -d -m 0700 "$rollback"
cp -a /usr/local/bin/freedv-decoder "$rollback/freedv-decoder"
cp -a /opt/freedv-reporter/reporter.py "$rollback/reporter.py"
cp -a /etc/systemd/system/freedv-decoder.service "$rollback/freedv-decoder.service"
cp -a /etc/systemd/system/freedv-reporter.service "$rollback/freedv-reporter.service"
cp -a /etc/freedv-decoder "$rollback/config"
link_check=/usr/local/libexec/freedv-verify-link.py
if [[ -f $link_check ]]; then cp -a "$link_check" "$rollback/verify-link.py"; fi
if [[ -d /usr/local/share/freedv-dashboard ]]; then
  cp -a /usr/local/share/freedv-dashboard "$rollback/dashboard-assets"
fi
if [[ -d /usr/local/share/freedv-public-dashboard ]]; then
  cp -a /usr/local/share/freedv-public-dashboard "$rollback/public-dashboard-assets"
fi
/opt/freedv-reporter/venv/bin/pip freeze > "$rollback/reporter-requirements.txt"

# Do not change the live venv behind a retained rollback binary. A dependency
# change needs a separately staged venv or a snapshot-controlled migration.
/opt/freedv-reporter/venv/bin/python - "$candidate/reporter/requirements.txt" <<'PY'
from importlib.metadata import version
from pathlib import Path
import sys
for line in Path(sys.argv[1]).read_text().splitlines():
    if not line.strip() or line.startswith("#"): continue
    name, expected = line.strip().split("==", 1)
    if version(name) != expected: raise SystemExit("stage Reporter dependencies before upgrading")
PY
/opt/freedv-reporter/venv/bin/python -c 'import aiohttp, socketio'
install -D -m 0644 "$candidate/deploy/verify-camper-link.py" "$link_check.new"
bash "$restore" "$rollback" --check
recover() {
  rc=$?
  trap - EXIT
  if (( rc != 0 )); then
    echo "Deployment failed; restoring previous package" >&2
    bash "$restore" "$rollback" || exit 5
  fi
  exit "$rc"
}
trap recover EXIT
install -m 0755 "$candidate/build/freedv-decoder" /usr/local/bin/freedv-decoder.new
install -m 0755 "$candidate/reporter/reporter.py" /opt/freedv-reporter/reporter.py.new
install -m 0644 "$candidate/deploy/freedv-decoder.service" /etc/systemd/system/freedv-decoder.service.new
install -m 0644 "$candidate/deploy/freedv-reporter.service" /etc/systemd/system/freedv-reporter.service.new
dashboard_root=/usr/local/share/freedv-dashboard
dashboard_release=$dashboard_root/$decoder_health_release
install -d -m 0755 "$dashboard_release.new"
install -m 0644 "$candidate/dashboard/index.html" "$candidate/dashboard/app.js" \
  "$candidate/dashboard/styles.css" "$dashboard_release.new/"
rm -rf "$dashboard_release"
mv -T "$dashboard_release.new" "$dashboard_release"
ln -sfn "$decoder_health_release" "$dashboard_root/.current-new"
mv -Tf "$dashboard_root/.current-new" "$dashboard_root/current"
public_dashboard_root=/usr/local/share/freedv-public-dashboard
public_dashboard_release=$public_dashboard_root/$decoder_health_release
install -d -m 0755 "$public_dashboard_release.new"
install -m 0644 "$candidate/public-dashboard/index.html" "$candidate/public-dashboard/app.js" \
  "$candidate/public-dashboard/styles.css" "$public_dashboard_release.new/"
rm -rf "$public_dashboard_release"
mv -T "$public_dashboard_release.new" "$public_dashboard_release"
ln -sfn "$decoder_health_release" "$public_dashboard_root/.current-new"
mv -Tf "$public_dashboard_root/.current-new" "$public_dashboard_root/current"

decoder_env=/etc/freedv-decoder/decoder.env
ensure_env() { grep -q "^$1=" "$decoder_env" || printf '%s=%s\n' "$1" "$2" >> "$decoder_env"; }
sed -i '/^FREEDV_DASHBOARD_TOKEN_FILE=/d' "$decoder_env"
ensure_env FREEDV_DASHBOARD_ENABLED 1
ensure_env FREEDV_DASHBOARD_BIND 0.0.0.0
ensure_env FREEDV_DASHBOARD_PORT 8076
ensure_env FREEDV_DASHBOARD_ASSET_DIR /usr/local/share/freedv-dashboard/current
ensure_env FREEDV_DASHBOARD_HISTORY_SECONDS 600
ensure_env FREEDV_DASHBOARD_WATERFALL_FPS 10
ensure_env FREEDV_PUBLIC_DASHBOARD_ENABLED 0
ensure_env FREEDV_PUBLIC_DASHBOARD_BIND 127.0.0.1
ensure_env FREEDV_PUBLIC_DASHBOARD_PORT 8077
ensure_env FREEDV_PUBLIC_DASHBOARD_ASSET_DIR /usr/local/share/freedv-public-dashboard/current
ensure_env FREEDV_PUBLIC_DASHBOARD_MAX_CLIENTS 16
ensure_env FREEDV_DIAGNOSTIC_CAPTURE_SECONDS 60
sed -i 's/^FREEDV_RETURN_AUDIO_TARGET_MS=.*/FREEDV_RETURN_AUDIO_TARGET_MS=280/' "$decoder_env"
ensure_env FREEDV_RETURN_AUDIO_TARGET_MS 280
ensure_env FREEDV_REPORTER_FREQUENCIES_FILE /run/freedv-reporter/frequencies.json
ensure_env FREEDV_ENABLE_RADEV2 0

reporter_env=/etc/freedv-decoder/reporter.env
for file in "$decoder_env" "$reporter_env"; do
  sed -i -e 's|^FREEDV_REPORTER_FREQUENCIES_FILE=/tmp/freedv-reporter-frequencies.json$|FREEDV_REPORTER_FREQUENCIES_FILE=/run/freedv-reporter/frequencies.json|' \
    -e 's|^FREEDV_REPORTER_STATE_FILE=/tmp/freedv-reporter-state$|FREEDV_REPORTER_STATE_FILE=/run/freedv-reporter/state|' "$file"
done
grep -q '^FREEDV_REPORTER_FREQUENCIES_FILE=' "$reporter_env" ||
  printf '%s\n' 'FREEDV_REPORTER_FREQUENCIES_FILE=/run/freedv-reporter/frequencies.json' >> "$reporter_env"

mv -Tf /usr/local/bin/freedv-decoder.new /usr/local/bin/freedv-decoder
mv -Tf "$link_check.new" "$link_check"
mv -Tf /opt/freedv-reporter/reporter.py.new /opt/freedv-reporter/reporter.py
mv -Tf /etc/systemd/system/freedv-decoder.service.new /etc/systemd/system/freedv-decoder.service
mv -Tf /etc/systemd/system/freedv-reporter.service.new /etc/systemd/system/freedv-reporter.service
systemctl daemon-reload

healthy=0
dashboard_required=$(awk -F= '$1 == "FREEDV_DASHBOARD_ENABLED" {print $2}' "$decoder_env" | tail -n 1)
public_dashboard_required=$(awk -F= '$1 == "FREEDV_PUBLIC_DASHBOARD_ENABLED" {print $2}' "$decoder_env" | tail -n 1)
if systemctl restart freedv-reporter.service freedv-decoder.service; then
  for _ in $(seq 1 30); do
    health=$(/usr/bin/wget -qO- http://127.0.0.1:8074/healthz 2>/dev/null || true)
    dashboard_ok=1
    if [[ $dashboard_required == 1 ]]; then
      dashboard_page=$(/usr/bin/wget -qO- http://127.0.0.1:8076/ 2>/dev/null || true)
      [[ $dashboard_page == *'FreeDV Decoder Diagnostics'* ]] || dashboard_ok=0
    fi
    if [[ $public_dashboard_required == 1 ]]; then
      public_dashboard_page=$(/usr/bin/wget -qO- http://127.0.0.1:8077/ 2>/dev/null || true)
      [[ $public_dashboard_page == *'FreeDV Live Signal Monitor'* ]] || dashboard_ok=0
    fi
    if [[ $health == *"\"release\":\"$decoder_health_release\""* && $health == *'"kiwi_connected":true'* &&
          $(systemctl is-active freedv-decoder.service) == active &&
          $(systemctl is-active freedv-reporter.service) == active && $dashboard_ok == 1 ]]; then
      healthy=1
      break
    fi
    sleep 1
  done
fi

[[ $healthy == 1 ]] || exit 4
trap - EXIT

sha256sum /usr/local/bin/freedv-decoder /opt/freedv-reporter/reporter.py
printf 'active=%s rollback=%s\n' "$release" "$rollback"
