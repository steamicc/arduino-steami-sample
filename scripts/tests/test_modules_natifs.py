# SPDX-License-Identifier: GPL-3.0-or-later
"""Compile modules/*.cpp with g++, on a fake disk and a fake clock, and run their tests; then
the same for four whole sketches (natifs/croquis.h).

The tests are in natifs/test_*.cpp and the fakes of the STeaMi library in natifs/faux/. Each test
runs in its own process, with the address and undefined behaviour sanitizers.
"""

from __future__ import annotations

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
NATIVE = HERE / "natifs"
MODULES = HERE.parents[1] / "modules"

FLAGS = ["-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-g"]
SANITIZERS = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]


@unittest.skipUnless(shutil.which("g++"), "g++ is not installed")
class NativeModulesTest(unittest.TestCase):
    def run_program(self, test: str, modules: list[str]) -> None:
        with tempfile.TemporaryDirectory() as folder:
            program = Path(folder) / test
            sources = [str(MODULES / name) for name in modules]
            includes = [f"-I{NATIVE / 'faux'}", f"-I{MODULES}", f"-I{NATIVE}"]
            command = ["g++", *FLAGS, *SANITIZERS, *includes, *sources]
            command += [str(NATIVE / f"{test}.cpp"), "-o", str(program)]
            build = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            names = subprocess.run([program], capture_output=True, text=True, check=True)
            self.assertTrue(names.stdout.split(), "no test found")
            for name in names.stdout.split():
                with self.subTest(name):
                    result = subprocess.run(
                        [program, name], capture_output=True, text=True, timeout=60
                    )
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_releve(self) -> None:
        self.run_program("test_releve", ["releve.cpp"])

    def test_suivi(self) -> None:
        self.run_program("test_suivi", ["releve.cpp", "suivi.cpp"])

    def test_agitation_nuit(self) -> None:
        self.run_program("test_agitation_nuit", ["releve.cpp", "suivi.cpp"])

    def test_chambre_nuit(self) -> None:
        self.run_program("test_chambre_nuit", ["releve.cpp", "suivi.cpp"])

    def test_confort_pieces(self) -> None:
        self.run_program("test_confort_pieces", ["releve.cpp", "suivi.cpp"])

    def test_niveau_sonore(self) -> None:
        self.run_program("test_niveau_sonore", ["releve.cpp", "suivi.cpp"])


if __name__ == "__main__":
    unittest.main()
