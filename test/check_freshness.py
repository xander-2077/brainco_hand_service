"""Exercise the read-only DDS checker without hardware or DDS dependencies."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from check_touch import gap_stats, sequence_stats


class FreshnessTest(unittest.TestCase):
    def test_wrap_repeat_and_skip(self):
        samples = [(0, 255), (0.02, 0), (0.04, 0), (0.06, 2), (0.08, 3)]
        (hz, repeats, longest), stale = sequence_stats(samples, 0, 0.10)
        self.assertFalse(stale)
        self.assertAlmostEqual(hz, 37.5)
        self.assertAlmostEqual(repeats, 25)
        self.assertAlmostEqual(longest, 0.04)

    def test_missing_and_frozen(self):
        for samples in ([], [(0.1, 1)]):
            self.assertEqual(sequence_stats(samples, 0, 1), (None, True))
        self.assertEqual(sequence_stats([(0.01, 7), (0.99, 7)], 0, 1),
                         ((0, 100, None), True))

    def test_stale_at_start_middle_or_end(self):
        for times in ([0, 0.3, 0.4], [0, 0.1, 0.4], [0, 0.1, 0.2]):
            _, stale = sequence_stats(list(zip(times, range(3))), 0, 0.5)
            self.assertTrue(stale)

    def test_p99_excludes_partial_intervals(self):
        self.assertEqual(gap_stats([], 0, 1), (1, None))
        self.assertEqual(gap_stats([0.25], 0, 1), (0.75, None))
        self.assertEqual(gap_stats([*range(100), 103], 0, 110), (7, 1))


if __name__ == "__main__":
    unittest.main()
