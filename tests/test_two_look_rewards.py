import runpy
import sys
import struct
import unittest
from pathlib import Path

tools = Path(__file__).resolve().parents[1] / 'tools'
sys.path.insert(0, str(tools))
builder = runpy.run_path(str(tools / 'build-two-look-edition.py'))


class RewardTest(unittest.TestCase):
    def test_event_growth(self):
        for path, rule in builder['REWARDS'].items():
            event, program, award, old, new = rule
            end = award + 4 + 4 * len(old) + 4
            start = program - 32
            data = bytearray(end) + b'next'
            struct.pack_into('<4sI', data, 0, b'BAR\1', 2)
            struct.pack_into('<I4sII', data, 16, 13, b'evt', start, end - start)
            struct.pack_into('<I4sII', data, 32, 12, b'next', end, 4)
            struct.pack_into('<HH', data, program, event, 68)
            struct.pack_into('<HH', data, program + 12, 12, 13)
            struct.pack_into('<HH' + 'I'*len(old), data, award, 6, len(old), *old)
            result = builder['update_rewards'](data, *rule)
            delta = 4 * (4 - len(old))
            self.assertEqual(struct.unpack_from('<I', result, 28)[0], end - start + delta)
            self.assertEqual(struct.unpack_from('<H', result, program+2)[0], 68 + delta)
            self.assertEqual(struct.unpack_from('<H', result, program+14)[0], 13 + delta//4)
            self.assertEqual(struct.unpack_from('<HH4I', result, award), (6, 4, *new))
            self.assertEqual(result[struct.unpack_from('<I', result, 40)[0]:], b'next')
            with self.assertRaises(ValueError):
                builder['update_rewards'](result, *rule)

    def test_campaign_order(self):
        tower, town = builder['REWARDS'].values()
        self.assertEqual(tower[-1], (304, 543, 610, 611))
        self.assertEqual(town[-1], (265, 262, 612, 613))
