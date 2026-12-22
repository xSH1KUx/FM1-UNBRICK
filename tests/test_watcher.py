"""Exercise Watch_FM1 on synthetic Windows responses without calling Windows."""
import struct
import unittest
from unittest.mock import Mock, patch

import Watch_FM1 as watcher


def port_reply(port=7, state=1, vid=0x4C4A, pid=0x8057):
    data = bytearray(35)
    struct.pack_into("<IBB", data, 0, port, 18, 1)
    struct.pack_into("<HH", data, 12, vid, pid)
    struct.pack_into("<I", data, 31, state)
    return data


class WatcherTests(unittest.TestCase):
    def test_pnp_uses_parent_and_keeps_unknown(self):
        parent = r"USB\VID_4c4a&PID_8057\abc"
        unknown = r"USB\UNKNOWN\abc"
        entries = [parent, unknown, r"USB\VID_4C4A&PID_8057&mi_00\abc",
                   r"HID\VID_4C4A&PID_8057\abc", r"USB\VID_4C4A&PID_8057"]
        self.assertEqual(watcher.pnp_entries(entries),
                         {parent: "4C4A:8057", unknown: ""})

    def test_hub_port_count(self):
        node = bytes([0, 0, 0, 0, 9, 41, 8])
        self.assertEqual(watcher.parse_node(node), 8)
        for bad in (node[:-1], bytes(7), b"\x01" + node[1:]):
            with self.assertRaises(ValueError):
                watcher.parse_node(bad)

    def test_port_id_requires_connected_device_and_descriptor(self):
        self.assertEqual(watcher.parse_port(port_reply(), 7), (1, "4C4A:8057"))
        self.assertEqual(watcher.parse_port(port_reply(state=0), 7), (0, ""))
        self.assertEqual(watcher.parse_port(port_reply(vid=0), 7), (1, ""))
        bad = port_reply()
        bad[4] = 0
        self.assertEqual(watcher.parse_port(bad, 7), (1, ""))

    def test_invalid_port_responses(self):
        for bad in (port_reply()[:-1], port_reply(port=8), port_reply(state=99)):
            with self.assertRaises(ValueError):
                watcher.parse_port(bad, 7)

    def test_pnp_only_fallback_and_duplicate_suppression(self):
        api = Mock()
        api.enable_hubs.side_effect = OSError
        device = {"device": "4C4A:8057"}
        api.present.side_effect = [{}, device, device, {}]
        stop = Mock(side_effect=[False] * 4 + [True])
        with patch.object(watcher, "log") as log, patch.object(watcher.time, "sleep"):
            watcher.watch(api, stop)
        messages = [call[0][0] for call in log.call_args_list]
        self.assertTrue(any("PnP only" in msg for msg in messages))
        self.assertEqual(sum("PnP added" in msg for msg in messages), 1)
        self.assertTrue(any("4C4A:8057" in msg and "Cancel any format" in msg
                            for msg in messages))
        self.assertEqual(sum("PnP removed" in msg for msg in messages), 1)
        api.scan_ports.assert_not_called()
