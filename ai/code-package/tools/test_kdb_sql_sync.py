#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Tests for kdb_sql_sync.py (stdlib unittest)."""
from __future__ import annotations

import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
SPEC = importlib.util.spec_from_file_location("kdb_sql_sync", HERE / "kdb_sql_sync.py")
MOD = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MOD)
VALIDATION = HERE.parent / "validation"
CPP_KDB = VALIDATION / "knowledge" / "cpp.kdb"


class KdbSqlSyncTest(unittest.TestCase):
    def test_roundtrip_cpp_kdb(self) -> None:
        data = MOD.parse_kdb(CPP_KDB)
        sql = MOD.kdb_to_sql(data)
        restored = MOD.sql_to_kdb(sql)
        self.assertEqual(data, restored)
        self.assertEqual(len(data.keywords), 15)
        self.assertEqual(len(data.operators), 14)

    def test_kdb2sql_shape(self) -> None:
        sql = MOD.kdb_to_sql(MOD.parse_kdb(CPP_KDB))
        self.assertIn("INSERT INTO `language`", sql)
        self.assertIn("INSERT INTO `language_version`", sql)
        self.assertIn("SET @lv :=", sql)
        self.assertIn("ON DUPLICATE KEY UPDATE", sql)
        self.assertIn("INSERT INTO `operator`", sql)
        self.assertIn(",'+',2,12,'left'", sql)

    def test_bom_and_crlf(self) -> None:
        text = "\ufefflanguage cpp\r\nversion cpp17\r\nkeyword if\r\noperator + 12 left\r\n"
        with tempfile.NamedTemporaryFile("w", suffix=".kdb", delete=False, encoding="utf-8", newline="") as fp:
            fp.write(text)
            path = Path(fp.name)
        try:
            data = MOD.parse_kdb(path)
            self.assertEqual(data.language, "cpp")
            self.assertEqual(len(data.keywords), 1)
            self.assertEqual(data.operators["+"], (12, "left"))
        finally:
            path.unlink(missing_ok=True)

    def test_missing_version_rejected(self) -> None:
        text = "language cpp\nkeyword if\noperator + 12 left\n"
        with tempfile.NamedTemporaryFile("w", suffix=".kdb", delete=False, encoding="utf-8") as fp:
            fp.write(text)
            path = Path(fp.name)
        try:
            with self.assertRaises(SystemExit):
                MOD.parse_kdb(path)
        finally:
            path.unlink(missing_ok=True)

    def test_empty_rejected(self) -> None:
        with tempfile.NamedTemporaryFile("w", suffix=".kdb", delete=False, encoding="utf-8") as fp:
            fp.write("# empty\n")
            path = Path(fp.name)
        try:
            with self.assertRaises(SystemExit):
                MOD.parse_kdb(path)
        finally:
            path.unlink(missing_ok=True)

    def test_sql_back_to_kdb(self) -> None:
        original = MOD.parse_kdb(CPP_KDB)
        sql = MOD.kdb_to_sql(original)
        restored = MOD.sql_to_kdb(sql)
        self.assertEqual(restored.language, "cpp")
        self.assertEqual(restored.version, "cpp17")
        self.assertIn("int", restored.keywords)
        self.assertEqual(restored.operators["*"], (13, "left"))

    def test_roundtrip_cli(self) -> None:
        self.assertEqual(MOD.main(["check", str(CPP_KDB)]), 0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
