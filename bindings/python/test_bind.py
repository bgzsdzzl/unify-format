# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Stdlib-only smoke test for the Python ctypes binding. Set UNIFY_LIB to unify.dll/so."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unify  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SIMPLE = os.path.join(REPO, "examples", "simple_mesh")


class BindTest(unittest.TestCase):
    def test_version(self):
        self.assertTrue(unify.version().startswith("UNIFY"))
        self.assertGreaterEqual(unify.abi_version(), 1)

    def test_pack_validate_info_morph(self):
        with tempfile.TemporaryDirectory() as td:
            out = os.path.join(td, "t.unify")
            unify.pack(SIMPLE, out)
            self.assertTrue(os.path.isfile(out))
            self.assertEqual(unify.validate(out), [])
            inf = unify.info(out)
            self.assertIn("sections", inf)
            self.assertGreaterEqual(inf["materials"], 1)
            self.assertEqual(inf["morphTargets"], 0)
            self.assertEqual(unify.morph_targets(out), [])
            # round trip unpack
            unpacked = os.path.join(td, "unpacked")
            unify.unpack(out, unpacked)
            self.assertTrue(os.path.isfile(os.path.join(unpacked, "manifest.txt")))

    def test_invalid_returns_errors(self):
        with tempfile.TemporaryDirectory() as td:
            bad = os.path.join(td, "not.unify")
            with open(bad, "wb") as f:
                f.write(b"not a unify file")
            with self.assertRaises(unify.UnifyError):
                unify.validate(bad)


if __name__ == "__main__":
    unittest.main(verbosity=2)
