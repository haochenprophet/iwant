#!/usr/bin/env python3
"""Unit checks for mysql_smoke.py's --isolate-database rewrite (P105).

The smoke gate cannot depend on a live MySQL server or credentials, so the
dialect-safe part that keeps a throw-away run out of the canonical `code`
database is tested here with pure functions.  Exit 0 when every check passes.
"""

import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import mysql_smoke as m  # noqa: E402


class IsolateRewriteTest(unittest.TestCase):
    def test_use_and_create_are_retargeted(self):
        sql = (b"USE `code`;\n"
               b"CREATE DATABASE IF NOT EXISTS `code` DEFAULT CHARACTER SET utf8mb4;\n")
        loaded = [(pathlib.Path("code_v2.sql"), sql)]
        out = m.rewrite_canonical_database(loaded, "code_smoke_x")
        data = out[0][1]
        self.assertIn(b"USE `code_smoke_x`;", data)
        self.assertIn(b"CREATE DATABASE IF NOT EXISTS `code_smoke_x`", data)
        self.assertNotIn(b"USE `code`;", data)

    def test_other_database_untouched(self):
        loaded = [(pathlib.Path("x.sql"), b"USE `other`;\n")]
        out = m.rewrite_canonical_database(loaded, "code_smoke_x")
        self.assertIn(b"USE `other`;", out[0][1])

    def test_rewrite_is_idempotent(self):
        loaded = [(pathlib.Path("a.sql"), b"USE `code`;")]
        once = m.rewrite_canonical_database(loaded, "code_smoke_x")
        twice = m.rewrite_canonical_database(once, "code_smoke_x")
        self.assertEqual(once, twice)


if __name__ == "__main__":
    unittest.main(verbosity=1)
