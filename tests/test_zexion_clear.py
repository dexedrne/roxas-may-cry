"""Check the story victory and return path with small synthetic area scripts."""
from pathlib import Path
import runpy
import struct
import sys
import unittest

tools = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(tools))
build = runpy.run_path(str(tools / "build-two-look-edition.py"))


class ZexionTest(unittest.TestCase):
    def test_story_clear_keeps_treasure_and_later_programs(self):
        data = bytearray(0x640)
        event = 0x4b4
        size = 0x168
        struct.pack_into("<I4sII", data, 0x60, 13, b"evt", event, size)
        struct.pack_into("<HH", data, event, 0x4f, 60)
        struct.pack_into("<6H", data, event + 12, 12, 11, 16, 0xffff, 2, 0x2022)
        struct.pack_into("<HH4sHHI", data, event + 24, 0, 3, b"726", 6, 1, 546)
        struct.pack_into("<10H", data, event + 40, 1, 0, 1, 8, 11, 0, 0, 1, 7, 0)
        data[event + 60:] = bytes(i % 256 for i in range(len(data) - event - 60))
        result = build["zexion_victory"](bytes(data))
        self.assertEqual(len(result), len(data))
        self.assertEqual(struct.unpack_from("<I", result, 0x6c)[0], size - 8)
        self.assertEqual(struct.unpack_from("<HH", result, event), (0x4f, 52))
        self.assertEqual(struct.unpack_from("<8HI", result, event + 12),
                         (12, 9, 16, 0xffff, 2, 0x2022, 6, 1, 546))
        self.assertEqual(result[event + 32:event + size - 8], data[event + 40:event + size])
        self.assertEqual(result[event + size:], data[event + size:])
        with self.assertRaises(ValueError):
            build["zexion_victory"](result)

    def test_palace_return_keeps_the_completion_event(self):
        data = bytearray(0x920)
        p = 0x8c0
        struct.pack_into("<12H4s", data, p, 11, 56, 12, 10, 0, 0xffff, 2, 0x2023, 5, 2, 0, 2, b"216")
        struct.pack_into("<8H", data, p + 28, 1, 0, 4, 8, 0, 0, 0, 0xffff)
        result = build["palace_return"](bytes(data))
        struct.pack_into("<8H", data, p + 28, 1, 0, 1, 8, 11, 99, 0, 1)
        self.assertEqual(result, data)
        with self.assertRaises(ValueError):
            build["palace_return"](result)
