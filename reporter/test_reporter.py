import asyncio
import unittest
from reporter.reporter import (
    ActiveFrequencyCache,
    CALLSIGN,
    Datagram,
    CLIENT_VERSION,
    GRID,
    MODE_ACTIVITY_INTERVAL_SECONDS,
    SESSION_TIMEOUT_SECONDS,
    ReporterState,
    build_auth,
    connect_and_wait_for_acceptance,
    mode_activity_due,
    publish_rx_selection,
    reporter_identity,
    rx_mode_activity,
    write_active_frequencies,
)
import json
import tempfile
import time
from datetime import datetime, timezone
from pathlib import Path


class FakeSocketIO:
    def __init__(self, outcome="accepted"):
        self.connected = False
        self.handlers = {}
        self.outcome = outcome

    def on(self, name):
        def register(handler):
            self.handlers[name] = handler
            return handler
        return register

    def event(self, handler):
        self.handlers[handler.__name__] = handler
        return handler

    async def connect(self, _url, auth, wait_timeout):
        self.connected = True
        self.auth = auth
        self.wait_timeout = wait_timeout
        if self.outcome == "accepted":
            await self.handlers["connection_successful"]()
        elif self.outcome == "rejected":
            await self.handlers["disconnect"]("server disconnect")

    async def disconnect(self):
        self.connected = False
        if "disconnect" in self.handlers:
            await self.handlers["disconnect"]("client disconnect")


class ReporterTests(unittest.TestCase):
    def test_local_event_schema(self):
        queue = asyncio.Queue(maxsize=2)
        bridge = Datagram(queue)
        valid = dict(type="status", session_id=9, mode="RADEV2", frequency=14236000,
                     sync=True, snr=6.5, enabled=False)
        for item in ({}, [], dict(valid, sync="yes"), dict(valid, enabled=1),
                     dict(valid, mode="unknown"), dict(valid, snr=float("nan"))):
            bridge.datagram_received(json.dumps(item).encode(), None)
        self.assertTrue(queue.empty())
        bridge.datagram_received(json.dumps(valid).encode(), None)
        self.assertEqual(queue.get_nowait(), valid)
        bridge.datagram_received(b'{"type":"stop","session_id":9,"enabled":true}', None)
        self.assertEqual(queue.get_nowait(), {"type":"stop", "session_id":9})

    def reception(self, **changes):
        data = {"sid":"one", "receiver_callsign":"ZL2ABC", "callsign":"VK5DGR",
                "mode":"RADEV1", "snr":8.5,
                "last_update":datetime.now(timezone.utc).isoformat()}
        data.update(changes)
        return data

    def test_receptions_are_receiver_snr_and_privacy_minimal(self):
        cache = ActiveFrequencyCache()
        cache.apply("freq_change", {"sid":"one", "freq":14236000})
        cache.apply("rx_report", self.reception(receiver_grid_square="RF80", message="private"))
        report = cache.receptions()[0]
        self.assertEqual(report["receiver_callsign"], "ZL2ABC")
        self.assertEqual(report["heard_callsign"], "VK5DGR")
        self.assertEqual(report["snr_db"], 8.5)
        self.assertEqual(report["frequency_hz"], 14236000)
        self.assertEqual(set(report), {"receiver_callsign","heard_callsign","snr_db","frequency_hz","mode","timestamp"})
        cache.apply("freq_change", {"sid":"one", "freq":7177000})
        self.assertEqual(cache.receptions(), [])

    def test_receptions_reject_malformed_stale_future_and_infinite_values(self):
        cache = ActiveFrequencyCache()
        for changes in ({"snr":float("inf")}, {"snr":True}, {"callsign":"<script>"},
                        {"mode":"<html>"}, {"last_update":"bad"},
                        {"last_update":datetime.fromtimestamp(time.time()-700, timezone.utc).isoformat()},
                        {"last_update":datetime.fromtimestamp(time.time()+90, timezone.utc).isoformat()}):
            cache.apply("rx_report", self.reception(**changes))
        self.assertEqual(cache.receptions(), [])

    def test_reception_activity_can_have_unknown_callsign_snr_and_frequency(self):
        cache = ActiveFrequencyCache()
        cache.apply("bulk_update", [["rx_report", self.reception(callsign="", snr=None)]])
        report=cache.receptions()[0]
        self.assertIsNone(report["heard_callsign"])
        self.assertIsNone(report["snr_db"])
        self.assertIsNone(report["frequency_hz"])
        cache.apply("rx_report", self.reception(mode="", callsign=""))
        self.assertEqual(cache.receptions(), [])
        cache.clear()
        self.assertFalse(cache.connected)

    def test_active_frequency_cache_is_deduplicated_and_privacy_minimal(self):
        cache = ActiveFrequencyCache()
        cache.apply("freq_change", {"sid": "one", "freq": 14236000,
                                      "callsign": "ZL2ABC"})
        cache.apply("freq_change", {"sid": "two", "freq": 14236000,
                                      "grid_square": "RF80"})
        cache.apply("freq_change", {"sid": "three", "freq": 7177000})
        self.assertEqual(cache.frequencies(), [7177000, 14236000])
        cache.apply("remove_connection", {"sid": "one"})
        self.assertEqual(cache.frequencies(), [7177000, 14236000])
        cache.apply("remove_connection", {"sid": "two"})
        self.assertEqual(cache.frequencies(), [7177000])

    def test_active_frequency_cache_accepts_bulk_updates_and_rejects_bad_values(self):
        cache = ActiveFrequencyCache()
        cache.apply("bulk_update", [
            ["new_connection", {"sid": "one", "callsign": "ZL2ABC"}],
            ["freq_change", {"sid": "one", "freq": 3625000}],
            ["freq_change", {"sid": "bad", "freq": "not-a-number"}],
        ])
        self.assertEqual(cache.frequencies(), [3625000])

    def test_frequency_file_contains_only_timestamp_version_and_frequencies(self):
        cache = ActiveFrequencyCache()
        cache.apply("freq_change", {"sid": "secret-sid", "freq": 7177000,
                                      "callsign": "ZL2ABC"})
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "frequencies.json"
            write_active_frequencies(cache, str(path))
            payload = json.loads(path.read_text(encoding="ascii"))
        self.assertEqual(set(payload), {"version", "updated", "frequencies_hz", "transmitters", "connected", "receptions"})
        self.assertEqual(payload["frequencies_hz"], [7177000])
        self.assertNotIn("secret-sid", json.dumps(payload))
        self.assertNotIn("ZL2ABC", json.dumps(payload))

    def test_transmitters_follow_start_stop_and_disconnect(self):
        cache = ActiveFrequencyCache()
        cache.apply("freq_change", {"sid": "one", "freq": 14236000, "callsign": "ZL2ABC"})
        cache.apply("tx_report", {"sid": "one", "transmitting": True, "mode": "RADEV2"})
        self.assertEqual(cache.transmitters(), [{"callsign": "ZL2ABC", "frequency_hz": 14236000, "mode": "RADEV2"}])
        cache.apply("tx_report", {"sid": "one", "transmitting": False, "mode": "RADEV2"})
        self.assertEqual(cache.transmitters(), [])
        cache.apply("remove_connection", {"sid": "one"})
        self.assertEqual(cache.frequencies(), [])

    def test_identity_validation(self):
        self.assertTrue(CALLSIGN.fullmatch("ZL2ABC"))
        self.assertTrue(CALLSIGN.fullmatch("ZL2ABC/P"))
        self.assertFalse(CALLSIGN.fullmatch("listener@example.com"))
        self.assertTrue(GRID.fullmatch("RF80"))
        self.assertTrue(GRID.fullmatch("RF80AA"))

    def test_latest_synced_session_wins(self):
        state = ReporterState()
        state.update({"type": "status", "session_id": 1, "sync": True, "frequency": 7177000})
        state.update({"type": "status", "session_id": 2, "sync": True, "frequency": 14236000})
        self.assertEqual(state.selected()["session_id"], 2)
        state.update({"type": "stop", "session_id": 2})
        self.assertEqual(state.selected()["session_id"], 1)

    def test_unsynced_session_publishes_tuned_frequency(self):
        state = ReporterState()
        state.update({"type": "start", "session_id": 1, "sync": False,
                      "frequency": 7177000, "mode": "700D"})
        self.assertEqual(state.selected()["frequency"], 7177000)

    def test_synced_session_takes_precedence_over_newer_unsynced_session(self):
        state = ReporterState()
        state.update({"type": "status", "session_id": 1, "sync": True,
                      "frequency": 7177000})
        state.update({"type": "status", "session_id": 2, "sync": False,
                      "frequency": 14236000})
        self.assertEqual(state.selected()["session_id"], 1)

    def test_duplicate_suppression(self):
        state = ReporterState()
        self.assertTrue(state.reportable("ZL2ABC", "700D", 7177000))
        self.assertFalse(state.reportable("ZL2ABC", "700D", 7177000))

    def test_authenticated_kiwi_listener_config_replaces_defaults(self):
        state = ReporterState()
        state.update({"type": "start", "session_id": 1, "sync": False,
                      "enabled": True, "station_callsign": "zl2abc",
                      "grid_square": "rf80aa", "message": "Kiwi RX"})
        self.assertEqual(state.config["callsign"], "ZL2ABC")
        self.assertEqual(state.config["grid_square"], "RF80AA")
        self.assertNotIn("listener", state.config)

    def test_reporter_identity_tracks_the_selected_listener(self):
        first = {"callsign": "zl2abc", "grid_square": "rf80aa"}
        second = {"callsign": "zl1xyz", "grid_square": "rf72"}
        self.assertEqual(reporter_identity(first), ("ZL2ABC", "RF80AA"))
        self.assertNotEqual(reporter_identity(first), reporter_identity(second))

    def test_periodic_status_reconstructs_config_after_sidecar_restart(self):
        state = ReporterState()
        state.update({"type": "status", "session_id": 1, "sync": False,
                      "frequency": 7177000, "mode": "700D", "enabled": True,
                      "station_callsign": "zl2abc", "grid_square": "rf80aa",
                      "message": "Kiwi RX"})
        self.assertTrue(state.config["enabled"])
        self.assertEqual(state.config["callsign"], "ZL2ABC")
        self.assertEqual(state.selected()["frequency"], 7177000)

    def test_stale_session_expires_when_stop_datagram_is_lost(self):
        state = ReporterState()
        state.update({"type": "status", "session_id": 1, "sync": False,
                      "frequency": 7177000, "mode": "700D"}, now=10.0)
        self.assertFalse(state.expire_stale(now=10.0 + SESSION_TIMEOUT_SECONDS - 0.1))
        self.assertTrue(state.expire_stale(now=10.0 + SESSION_TIMEOUT_SECONDS + 0.1))
        self.assertIsNone(state.selected())

    def test_reporter_auth_is_strictly_receive_only(self):
        auth = build_auth({"callsign": "ZL2ABC", "grid_square": "RF80AA"})
        self.assertEqual(auth["role"], "report_wo")
        self.assertTrue(auth["rx_only"])
        self.assertEqual(auth["protocol_version"], 2)
        self.assertNotIn("password", auth)
        self.assertNotIn("listener", auth)
        self.assertEqual(auth["version"], CLIENT_VERSION)
        self.assertEqual(CLIENT_VERSION, "KiwiSDR-FreeDV/0.1.37")

    def test_selected_codec_activity_has_no_transmitter_identity(self):
        payload = rx_mode_activity("700D")
        self.assertEqual(payload, {"callsign": "", "snr": 0.0, "mode": "700D"})

    def test_codec_activity_refreshes_for_late_reporter_viewers(self):
        self.assertTrue(mode_activity_due(None, 100.0))
        self.assertFalse(mode_activity_due(100.0, 100.0 + MODE_ACTIVITY_INTERVAL_SECONDS - 0.1))
        self.assertTrue(mode_activity_due(100.0, 100.0 + MODE_ACTIVITY_INTERVAL_SECONDS))


class ReporterConnectionTests(unittest.IsolatedAsyncioTestCase):
    async def test_frequency_reset_completes_before_codec_activity(self):
        events = []

        class RecordingSocketIO:
            async def call(self, name, data, timeout):
                events.append(("call", name, data, timeout))

            async def emit(self, name, data):
                events.append(("emit", name, data))

        await publish_rx_selection(RecordingSocketIO(), 7177000, "700D", True, True)
        self.assertEqual(events, [
            ("call", "freq_change", {"freq": 7177000}, 5),
            ("emit", "rx_report", {"callsign": "", "snr": 0.0, "mode": "700D"}),
        ])

    async def test_online_requires_application_acceptance(self):
        sio = FakeSocketIO("accepted")
        auth = build_auth({"callsign": "ZL2ABC", "grid_square": "RF80AA"})
        await connect_and_wait_for_acceptance(sio, "https://reporter.invalid", auth, timeout=0.1)
        self.assertTrue(sio.connected)

    async def test_server_disconnect_before_acceptance_is_an_error(self):
        sio = FakeSocketIO("rejected")
        auth = build_auth({"callsign": "ZL2ABC", "grid_square": "RF80AA"})
        with self.assertRaisesRegex(ConnectionError, "before acceptance"):
            await connect_and_wait_for_acceptance(sio, "https://reporter.invalid", auth, timeout=0.1)
        self.assertFalse(sio.connected)

    async def test_missing_ack_times_out_and_disconnects(self):
        sio = FakeSocketIO("timeout")
        auth = build_auth({"callsign": "ZL2ABC", "grid_square": "RF80AA"})
        with self.assertRaises(asyncio.TimeoutError):
            await connect_and_wait_for_acceptance(sio, "https://reporter.invalid", auth, timeout=0.01)
        self.assertFalse(sio.connected)


if __name__ == "__main__":
    unittest.main()
