import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("link", ROOT / "deploy/verify-camper-link.py")
link = importlib.util.module_from_spec(spec)
spec.loader.exec_module(link)


class SecureCamper(unittest.TestCase):
    def test_loopback_needs_no_network_query(self):
        for host in ("::1", "127.0.0.1"):
            self.assertEqual(link.source_for(host, None, None), host)

    def test_source_comes_from_actual_tunnel_route(self):
        route = lambda _: [{"dev": "wg-freedv", "prefsrc": "10.20.0.2"}]
        self.assertEqual(link.source_for("10.20.0.1", route, lambda d: [
            {"linkinfo": {"info_kind": "wireguard"}}]), "10.20.0.2")
        for kind in ("veth", "dummy", None):
            with self.assertRaises(ValueError):
                link.source_for("10.20.0.1", route, lambda d: [{"linkinfo": {"info_kind": kind}}])

    def test_return_authority_not_registered_on_user_stream(self):
        server = (ROOT / "kiwi-overlay/extensions/FreeDV/freedv.cpp").read_text()
        patch = (ROOT / "kiwi-overlay/patches/0006-authenticated-return.patch").read_text()
        self.assertNotIn("ext_register_receive_cmds(freedv_receive_cmds", server)
        for command in ("rev_txt", "rev_bin"):
            self.assertIn(f'if (strncmp(cmd, "SET {command}=", 12) == 0) {{\n+'
                          '                if (!freedv_return_allowed(camped_rx, freedv_grant)) continue;', patch)
        check = server[server.index("bool freedv_monitor_poll("):]
        self.assertLess(check.index("freedv_constant_hex_equal"), check.index("freedv_nonce_seen"))
        self.assertLess(check.index("freedv_nonce_seen"), check.index("grant = {job_generation"))
