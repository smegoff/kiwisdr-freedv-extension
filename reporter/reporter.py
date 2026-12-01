#!/usr/bin/env python3
"""RX-only FreeDV Reporter bridge.

The decoder daemon sends JSON datagrams over a service-owned Unix socket.
The selected Kiwi job supplies the listener's explicit callsign/grid opt-in;
browser names, addresses and other listener metadata are never accepted.
"""

import asyncio
import json
import logging
import math
import os
import random
import re
import signal
import socket
import tempfile
import time
from datetime import datetime, timezone

CALLSIGN = re.compile(r"^(([A-Za-z0-9]+/)?[A-Za-z0-9]{1,3}[0-9][A-Za-z0-9]*[A-Za-z](/[A-Za-z0-9]+)?)$")
GRID = re.compile(r"^[A-Ra-r]{2}[0-9]{2}([A-Xa-x]{2})?$")
CLIENT_VERSION = "KiwiSDR-FreeDV/0.1.37"
MODE_ACTIVITY_INTERVAL_SECONDS = 10.0
SESSION_TIMEOUT_SECONDS = 15.0
MAX_ACTIVE_FREQUENCIES = 64
MIN_ADVERTISED_FREQUENCY_HZ = 100_000
MAX_ADVERTISED_FREQUENCY_HZ = 100_000_000_000


def build_auth(config):
    """Return the RX-only authentication payload accepted by FreeDV Reporter."""
    return {
        "role": "report_wo",
        "callsign": config["callsign"],
        "grid_square": config["grid_square"],
        "version": CLIENT_VERSION,
        "rx_only": True,
        "os": "linux",
        "protocol_version": 2,
    }


def reporter_identity(config):
    """Return the immutable identity bound to one Reporter connection."""
    return (str(config.get("callsign", "")).upper(),
            str(config.get("grid_square", "")).upper())


def rx_mode_activity(mode, snr=0.0):
    """Advertise the selected receive codec without inventing a callsign."""
    return {"callsign": "", "snr": float(snr), "mode": str(mode or "")}


async def publish_rx_selection(sio, frequency, mode, frequency_changed, mode_changed):
    """Publish frequency before RX mode so the server's frequency reset cannot win a race."""
    if frequency_changed:
        await sio.call("freq_change", {"freq": frequency}, timeout=5)
    if frequency_changed or mode_changed:
        await sio.emit("rx_report", rx_mode_activity(mode))


def mode_activity_due(last_activity, now):
    """Refresh RX mode periodically because Reporter does not replay last-RX state to new viewers."""
    return last_activity is None or now - last_activity >= MODE_ACTIVITY_INTERVAL_SECONDS


class ActiveFrequencyCache:
    """Track public frequencies and transmitting station callsigns/modes.

    Locators, messages and session identifiers never leave this cache.
    """

    def __init__(self):
        self.stations = {}
        self.connected = False

    def clear(self):
        self.stations.clear()
        self.connected = False

    def apply(self, event, data):
        if event == "bulk_update":
            for item in data if isinstance(data, list) else []:
                if isinstance(item, list) and len(item) == 2:
                    self.apply(item[0], item[1])
            return
        if not isinstance(data, dict):
            return
        sid = str(data.get("sid", ""))
        if not sid or len(sid) > 128:
            return
        if event == "remove_connection":
            self.stations.pop(sid, None)
            return
        if event not in {"new_connection", "freq_change", "tx_report", "rx_report"}:
            return
        if sid not in self.stations and len(self.stations) >= 2048:
            return
        station = self.stations.setdefault(sid, {})
        if event == "rx_report":
            mode = str(data.get("mode", "")).upper()
            if not mode:
                station.pop("reception", None)
                return
            receiver = str(data.get("receiver_callsign", "")).upper()
            heard = str(data.get("callsign") or "").upper()
            if not CALLSIGN.fullmatch(receiver) or len(receiver) > 31:
                return
            if heard and (not CALLSIGN.fullmatch(heard) or len(heard) > 31):
                return
            if not re.fullmatch(r"[A-Z0-9]{1,15}", mode):
                return
            try:
                timestamp = datetime.fromisoformat(str(data.get("last_update", "")).replace("Z", "+00:00"))
                timestamp = int(timestamp.replace(tzinfo=timezone.utc).timestamp()) if timestamp.tzinfo is None else int(timestamp.timestamp())
                now = int(time.time())
                if timestamp > now + 30 or now - timestamp > 600:
                    return
                snr = data.get("snr")
                if isinstance(snr, bool):
                    return
                snr = None if snr is None else float(snr)
                if snr is not None and (not math.isfinite(snr) or not -50 <= snr <= 100):
                    return
            except (TypeError, ValueError, OverflowError):
                return
            previous = station.get("reception", {})
            if timestamp < previous.get("timestamp", 0):
                return
            station["reception"] = {"receiver_callsign": receiver,
                "heard_callsign": heard or None, "mode": mode, "snr_db": snr,
                "timestamp": min(timestamp, now),
                "frequency_hz": station.get("frequency_hz")}
            return
        call = str(data.get("callsign", "")).upper()
        if CALLSIGN.fullmatch(call) and len(call) <= 31:
            station["callsign"] = call
        if event == "tx_report":
            station["transmitting"] = data.get("transmitting") is True
            mode = str(data.get("mode", "")).upper()
            station["mode"] = mode if re.fullmatch(r"[A-Z0-9]{1,15}", mode) else ""
            station["tx_seen"] = time.monotonic()
            return
        if event == "new_connection":
            return
        try:
            frequency = int(data.get("freq", 0))
        except (TypeError, ValueError, OverflowError):
            return
        if MIN_ADVERTISED_FREQUENCY_HZ <= frequency <= MAX_ADVERTISED_FREQUENCY_HZ:
            if frequency != station.get("frequency_hz"):
                station.pop("reception", None)
            station["frequency_hz"] = frequency
        else:
            self.stations.pop(sid, None)

    def frequencies(self):
        return sorted({s["frequency_hz"] for s in self.stations.values()
                       if "frequency_hz" in s})[:MAX_ACTIVE_FREQUENCIES]

    def transmitters(self):
        rows = [{"callsign": s["callsign"], "frequency_hz": s["frequency_hz"],
                 "mode": s.get("mode", "")}
                for s in self.stations.values()
                if s.get("transmitting") and s.get("callsign") and s.get("frequency_hz")]
        return sorted(rows, key=lambda s: (s["frequency_hz"], s["callsign"]))[:16]

    def receptions(self):
        now = int(time.time())
        rows = [s["reception"] for s in self.stations.values()
                if "reception" in s and 0 <= now - s["reception"]["timestamp"] <= 600]
        return sorted(rows, key=lambda row: row["timestamp"], reverse=True)[:32]


def write_active_frequencies(cache, path):
    """Atomically publish a privacy-minimal Reporter frequency snapshot."""
    directory = os.path.dirname(path) or "."
    os.makedirs(directory, exist_ok=True)
    payload = {
        "version": 1,
        "updated": int(time.time()),
        "frequencies_hz": cache.frequencies(),
        "transmitters": cache.transmitters(),
        "connected": cache.connected,
        "receptions": cache.receptions(),
    }
    fd, temporary = tempfile.mkstemp(prefix=".freedv-frequencies-", dir=directory, text=True)
    try:
        with os.fdopen(fd, "w", encoding="ascii") as output:
            json.dump(payload, output, separators=(",", ":"))
            output.write("\n")
        os.replace(temporary, path)
    finally:
        try:
            os.unlink(temporary)
        except FileNotFoundError:
            pass


async def reporter_frequency_view(url, path):
    """Maintain a read-only view connection for the live-frequency cache."""
    import socketio

    cache = ActiveFrequencyCache()
    retry_delay = 1.0
    while True:
        sio = socketio.AsyncClient(reconnection=False, logger=False)
        accepted = asyncio.Event()

        def update(event, data):
            cache.apply(event, data)
            write_active_frequencies(cache, path)

        @sio.on("connection_successful")
        async def connection_successful(_data=None):
            accepted.set()

        @sio.on("bulk_update")
        async def bulk_update(data):
            update("bulk_update", data)

        @sio.on("freq_change")
        async def freq_change(data):
            update("freq_change", data)

        @sio.on("new_connection")
        async def new_connection(data):
            update("new_connection", data)

        @sio.on("tx_report")
        async def tx_report(data):
            update("tx_report", data)

        @sio.on("rx_report")
        async def rx_report(data):
            update("rx_report", data)

        @sio.on("remove_connection")
        async def remove_connection(data):
            update("remove_connection", data)

        try:
            cache.clear()
            write_active_frequencies(cache, path)
            await sio.connect(url, auth={"role": "view", "protocol_version": 2}, wait_timeout=10)
            await asyncio.wait_for(accepted.wait(), timeout=10)
            cache.connected = True
            write_active_frequencies(cache, path)
            retry_delay = 1.0
            last_snapshot_refresh = time.monotonic()
            while sio.connected:
                await asyncio.sleep(1)
                if time.monotonic() - last_snapshot_refresh >= 30:
                    write_active_frequencies(cache, path)
                    last_snapshot_refresh = time.monotonic()
        except asyncio.CancelledError:
            if sio.connected:
                await sio.disconnect()
            raise
        except Exception as exc:
            logging.warning("Reporter frequency view failed: %s", exc)
        finally:
            if sio.connected:
                await sio.disconnect()
            cache.clear()
            write_active_frequencies(cache, path)
        await asyncio.sleep(retry_delay * random.uniform(0.75, 1.25))
        retry_delay = min(retry_delay * 2, 30.0)


class ReporterState:
    def __init__(self, config=None):
        self.sessions = {}
        self.last_reports = {}
        self.revision = 0
        self.last_event_at = None
        self.config = config or {"enabled": False, "callsign": "", "grid_square": "", "message": ""}

    def update(self, event, now=None):
        self.last_event_at = time.monotonic() if now is None else now
        sid = int(event["session_id"])
        if "enabled" in event:
            self.config = {
                "enabled": bool(event.get("enabled")),
                "callsign": str(event.get("station_callsign", "")).upper(),
                "grid_square": str(event.get("grid_square", "")).upper(),
                "message": str(event.get("message", ""))[:128],
            }
        if event["type"] == "stop":
            self.sessions.pop(sid, None)
        else:
            # A monotonic clock may return the same value for back-to-back UDP
            # updates. A local sequence makes "most recently synced" exact.
            self.revision += 1
            event["updated"] = self.revision
            self.sessions[sid] = event

    def expire_stale(self, now=None, timeout=SESSION_TIMEOUT_SECONDS):
        """Clear presence if decoder events stop before a stop datagram arrives."""
        current = time.monotonic() if now is None else now
        if (self.sessions and self.last_event_at is not None and
                current - self.last_event_at > timeout):
            self.sessions.clear()
            return True
        return False

    def selected(self):
        synced = [s for s in self.sessions.values() if s.get("sync")]
        if synced:
            return max(synced, key=lambda x: x["updated"])
        # Publish the tuned frequency as soon as an RX-only session starts.
        # A synchronized session still takes precedence when one exists.
        return max(self.sessions.values(), key=lambda x: x["updated"], default=None)

    def reportable(self, callsign, mode, frequency):
        if not callsign or not CALLSIGN.fullmatch(callsign):
            return False
        key = (callsign.upper(), mode, int(frequency))
        now = time.monotonic()
        if now - self.last_reports.get(key, 0) < 10:
            return False
        self.last_reports[key] = now
        return True


class Datagram(asyncio.DatagramProtocol):
    def __init__(self, queue): self.queue = queue
    def datagram_received(self, data, _addr):
        try:
            if len(data) > 4096:
                return
            event = json.loads(data.decode("utf-8"))
            if (not isinstance(event, dict) or event.get("type") not in ("start", "status", "stop")
                    or type(event.get("session_id")) is not int
                    or not 0 < event["session_id"] <= 0xffffffff):
                return
            if event["type"] != "stop":
                if (event.get("mode") not in ("1600", "700C", "700D", "700E", "2400A",
                                              "2400B", "800XA", "RADEV1", "RADEV2")
                        or type(event.get("frequency")) is not int
                        or not 0 <= event["frequency"] <= MAX_ADVERTISED_FREQUENCY_HZ
                        or type(event.get("enabled")) is not bool
                        or type(event.get("sync")) is not bool
                        or type(event.get("snr", 0)) not in (float, int)
                        or not -1000 <= event.get("snr", 0) <= 1000
                        or not all(isinstance(event.get(k, ""), str) for k in
                                   ("callsign", "station_callsign", "grid_square", "message"))):
                    return
            else:
                event = {"type": "stop", "session_id": event["session_id"]}
            allowed = {"type", "session_id", "frequency", "mode", "sync", "snr", "callsign",
                       "enabled", "station_callsign", "grid_square", "message"}
            self.queue.put_nowait({k: event[k] for k in allowed if k in event})
        except (ValueError, RecursionError, asyncio.QueueFull):
            return


def write_state(value):
    path = os.getenv("FREEDV_REPORTER_STATE_FILE", "/run/freedv-reporter/state")
    try:
        with open(path, "w", encoding="ascii") as output:
            output.write(value + "\n")
    except OSError as exc:
        logging.warning("unable to write Reporter state: %s", exc)


async def connect_and_wait_for_acceptance(sio, url, auth, timeout=10):
    """Connect and wait for the Reporter's application-level acceptance.

    The server uses Socket.IO ``always_connect`` mode, so the generic connect
    callback can run before it has validated the station identity. Only the
    explicit ``connection_successful`` event means the station is listed.
    """
    loop = asyncio.get_running_loop()
    accepted = loop.create_future()

    @sio.on("connection_successful")
    async def connection_successful(_data=None):
        if not accepted.done():
            accepted.set_result(True)

    @sio.event
    async def connect_error(data):
        if not accepted.done():
            accepted.set_exception(ConnectionError(f"Reporter rejected connection: {data}"))

    @sio.event
    async def disconnect(reason=None):
        if not accepted.done():
            accepted.set_exception(ConnectionError(f"Reporter disconnected before acceptance: {reason}"))

    try:
        await sio.connect(url, auth=auth, wait_timeout=timeout)
        await asyncio.wait_for(asyncio.shield(accepted), timeout=timeout)
    except Exception:
        if not accepted.done():
            accepted.cancel()
        if sio.connected:
            await sio.disconnect()
        raise


async def main():
    import socketio
    initial = {
        "enabled": os.getenv("FREEDV_REPORTER_ENABLED", "0") == "1",
        "callsign": os.getenv("FREEDV_REPORTER_CALLSIGN", "").upper(),
        "grid_square": os.getenv("FREEDV_REPORTER_GRID", "").upper(),
        "message": os.getenv("FREEDV_REPORTER_MESSAGE", "")[:128],
    }
    url = os.getenv("FREEDV_REPORTER_URL", "https://qso.freedv.org")
    frequencies_path = os.getenv(
        "FREEDV_REPORTER_FREQUENCIES_FILE", "/run/freedv-reporter/frequencies.json")
    queue = asyncio.Queue(maxsize=64)
    loop = asyncio.get_running_loop()
    path = "/run/freedv-reporter/events.sock"
    try:
        os.unlink(path)
    except FileNotFoundError:
        pass
    transport, _ = await loop.create_datagram_endpoint(
        lambda: Datagram(queue), local_addr=path, family=socket.AF_UNIX)
    os.chmod(path, 0o600)
    state = ReporterState(initial)
    sio = socketio.AsyncClient(reconnection=False, logger=False)
    retry_delay, next_retry = 1.0, 0.0
    connected_identity = None
    last_freq = last_mode = last_message = None
    last_rade_activity = 0.0
    last_mode_activity = None
    write_state("disabled")
    frequency_task = asyncio.create_task(reporter_frequency_view(url, frequencies_path))

    async def disconnect(new_state="disabled"):
        nonlocal connected_identity, last_freq, last_mode, last_message, last_mode_activity
        if sio.connected:
            await sio.disconnect()
        connected_identity = None
        last_freq = last_mode = last_message = None
        last_mode_activity = None
        write_state(new_state)

    try:
      while True:
        try:
            event = await asyncio.wait_for(queue.get(), timeout=1.0)
            state.update(event)
        except asyncio.TimeoutError:
            event = None

        if state.expire_stale():
            logging.info("expired stale Reporter session state")

        cfg = state.config
        if not state.sessions:
            await disconnect()
            retry_delay, next_retry = 1.0, 0.0
            continue
        if not cfg.get("enabled"):
            await disconnect()
            continue
        if not CALLSIGN.fullmatch(cfg.get("callsign", "")) or not GRID.fullmatch(cfg.get("grid_square", "")):
            await disconnect("error")
            continue

        identity = reporter_identity(cfg)
        if sio.connected and connected_identity != identity:
            logging.info("Reporter listener identity changed; reconnecting")
            await disconnect("connecting")
            retry_delay, next_retry = 1.0, 0.0

        if not sio.connected and time.monotonic() >= next_retry:
            write_state("connecting")
            try:
                await connect_and_wait_for_acceptance(sio, url, build_auth(cfg), timeout=10)
                connected_identity = identity
                retry_delay, next_retry = 1.0, 0.0
                last_freq = last_mode = last_message = None
                last_mode_activity = None
                write_state("online")
            except Exception as exc:
                label = "rate-limited" if "429" in str(exc) else "error"
                write_state(label)
                logging.warning("Reporter connect failed: %s", exc)
                next_retry = time.monotonic() + retry_delay * random.uniform(0.75, 1.25)
                retry_delay = min(retry_delay * 2, 30.0)
                continue

        if not sio.connected:
            continue
        try:
            selected = state.selected()
            if selected:
                frequency = int(selected.get("frequency", 0))
                mode = selected.get("mode", "")
                now = time.monotonic()
                frequency_changed = frequency != last_freq
                mode_changed = mode != last_mode
                activity_due = mode_activity_due(last_mode_activity, now)
                await publish_rx_selection(sio, frequency, mode, frequency_changed, mode_changed or activity_due)
                if frequency_changed or mode_changed or activity_due:
                    last_mode_activity = now
                if frequency_changed:
                    last_freq = frequency
                last_mode = mode
            if cfg.get("message", "") != last_message:
                await sio.emit("message_update", {"message": cfg.get("message", "")})
                last_message = cfg.get("message", "")
            if event:
                call = str(event.get("callsign", "")).upper()
                mode = event.get("mode", "")
                freq = int(event.get("frequency", 0))
                if state.reportable(call, mode, freq):
                    await sio.emit("rx_report", {"callsign": call, "snr": float(event.get("snr", 0)), "mode": mode})
                    last_mode_activity = time.monotonic()
                elif mode in {"RADEV1", "RADEV2"} and event.get("sync") and time.monotonic() - last_rade_activity >= 1:
                    await sio.emit("rx_report", {"callsign": "", "snr": float(event.get("snr", 0)), "mode": mode})
                    last_rade_activity = time.monotonic()
        except Exception as exc:
            logging.warning("Reporter update failed: %s", exc)
            await disconnect("error")
            next_retry = time.monotonic() + retry_delay * random.uniform(0.75, 1.25)
            retry_delay = min(retry_delay * 2, 30.0)
    finally:
        frequency_task.cancel()
        try:
            await frequency_task
        except asyncio.CancelledError:
            pass


if __name__ == "__main__":
    logging.basicConfig(level=os.getenv("LOG_LEVEL", "INFO"), format="%(asctime)s %(levelname)s %(message)s")
    asyncio.run(main())
