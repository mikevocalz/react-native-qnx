# SPDX-License-Identifier: MIT
import argparse
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

SOURCE = Path(__file__).resolve().parents[2] / "scripts/audit-qnx-release-image.py"
SPEC = importlib.util.spec_from_file_location("image_audit", SOURCE)
AUDIT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AUDIT)


def elf(path, machine=183, kind=3):
    header = bytearray(64)
    header[:7] = b"\x7fELF\x02\x01\x01"
    header[16:18] = kind.to_bytes(2, "little")
    header[18:20] = machine.to_bytes(2, "little")
    path.write_bytes(header)


class ReleaseImageAudit(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        base = Path(tmp.name)
        self.root = base / "unpacked"
        self.root.mkdir()
        self.image = base / "candidate.img"
        self.image.write_bytes(b"fixture image")
        self.evidence = base / "evidence"
        self.args = argparse.Namespace(root=self.root, image=self.image, arch="aarch64",
                                       evidence=self.evidence, allow_runpath=["/qt/lib"])

    def test_audits_both_roles_excludes_objects_and_symlink_targets(self):
        elf(self.root / "app name", kind=2)
        elf(self.root / "lib.so")
        elf(self.root / "build.o", kind=1)
        external = self.image.with_name("external")
        elf(external, machine=62)
        (self.root / "link").symlink_to(external)
        with patch.object(AUDIT.subprocess, "run", return_value=subprocess.CompletedProcess([], 0)) as run:
            self.assertEqual(AUDIT.audit(self.args), 0)
        command = run.call_args.args[0]
        self.assertIn("--require-fortify", command)
        self.assertEqual(command[-2:], [str(self.root / "app name"), str(self.root / "lib.so")])
        report = json.loads((self.evidence / "binary-hardening.json").read_text())
        self.assertEqual(set(report["elf_sha256"]), {"app name", "lib.so"})
        self.assertTrue(report["binary_hardening_passed"])

    def test_checker_failure_is_a_failed_report(self):
        elf(self.root / "app")
        with patch.object(AUDIT.subprocess, "run", return_value=subprocess.CompletedProcess([], 1)):
            self.assertEqual(AUDIT.audit(self.args), 1)
        self.assertFalse(json.loads((self.evidence / "binary-hardening.json").read_text())
                         ["binary_hardening_passed"])

    def test_empty_wrong_arch_and_truncated_images_do_not_pass(self):
        for contents in ("empty", "wrong architecture", "truncated"):
            with self.subTest(contents=contents), self.assertRaises(ValueError):
                if contents == "wrong architecture":
                    elf(self.root / "app", machine=62)
                if contents == "truncated":
                    (self.root / "app").write_bytes(b"\x7fELF")
                AUDIT.audit(self.args)
        self.assertFalse(self.evidence.exists())

    def test_changed_binary_does_not_emit_pass_report(self):
        path = self.root / "app"
        elf(path)

        def mutation(*args, **kwargs):
            path.write_bytes(path.read_bytes() + b"changed")
            return subprocess.CompletedProcess([], 0)

        with patch.object(AUDIT.subprocess, "run", side_effect=mutation):
            with self.assertRaisesRegex(ValueError, "changed during audit"):
                AUDIT.audit(self.args)
        self.assertFalse((self.evidence / "binary-hardening.json").exists())


if __name__ == "__main__":
    unittest.main()
