"""Verify the base air combo timing without game assets."""
from pathlib import Path
import runpy
import struct
import sys
import unittest

tools = Path(__file__).resolve().parents[1] / 'tools'
sys.path.insert(0, str(tools))
update = runpy.run_path(str(tools / 'build-two-look-edition.py'))['update_aerial_contacts']


class AerialTest(unittest.TestCase):
    def test_only_contact_end_times_change(self):
        data = bytearray(16 + 769 * 16)
        contact = struct.pack('<hhBBhh', 0, -1, 10, 2, 156, 27)
        expected = {}
        for slot, tag, end in [(724, b'Air1', 12), (728, b'Air2', 10),
                               (732, b'AFn1', 14), (768, b'Spir', 6)]:
            struct.pack_into('<I4sII', data, 16 + slot * 16, 17, tag, len(data), len(contact))
            expected[len(data) + 2] = end
            data.extend(contact)
        data[16 + 736 * 16:16 + 737 * 16] = data[16 + 732 * 16:16 + 733 * 16]
        data.extend(contact)  # Same event in an unrelated motion.
        result = update(bytes(data))
        for offset, end in expected.items():
            struct.pack_into('<h', data, offset, end)
        self.assertEqual(result, data)
        with self.assertRaises(ValueError):
            update(result)
