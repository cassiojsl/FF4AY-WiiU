import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
from make_stubs import generate


class StubsTest(unittest.TestCase):
    def test_only_missing_functions(self):
        code = generate({'GXInit', 'OSReport'}, {'g_OSReport'})
        self.assertIn('g_GXInit', code)
        self.assertNotIn('g_OSReport', code)


if __name__ == '__main__':
    unittest.main()
