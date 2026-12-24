# SPDX-License-Identifier: GPL-3.0-or-later
"""The hash of chapter 9 is the same in Arduino and in MicroPython, accents included.

pad() and simpleHash() are taken from the sketch and compiled on the host with a small String.
"""

from __future__ import annotations

import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

SKETCH = (
    Path(__file__).resolve().parents[2]
    / "examples"
    / "kit-cyber"
    / "ch09-emettrice"
    / "ch09-emettrice.ino"
)

TEXTS = (
    "",
    "password",
    "NIMPORTE QUOI",
    "é",
    "café",
    "Noël à Aix",
    "12 €",
    "clé 🔑",
    "日本",
)

HOST = """
#include <cstdint>
#include <iostream>
#include <string>

struct String : std::string {
  String(const std::string& s) : std::string(s) {}
  String(const char* s) : std::string(s) {}
  explicit String(uint32_t n) : std::string(std::to_string(n)) {}
};

%s

int main(int argc, char** argv) {
  for (int i = 1; i < argc; i++) {
    std::cout << simpleHash(String(argv[i])) << "\\n";
  }
}
"""


def simple_hash(message: str) -> str:
    """simple_hash() and pad() of ch09-emettrice/main.py in micropython-steami-sample."""
    h = 12345678
    for character in message:
        h = (h + ord(character)) * 37 % 100000000
    return f"{h:08d}"


def function(source: str, name: str) -> str:
    found = re.search(rf"^String {name}\(.*?^}}", source, re.MULTILINE | re.DOTALL)
    if found is None:
        raise AssertionError(f"{name}() not found in {SKETCH.name}")
    return found.group()


class EmpreinteTest(unittest.TestCase):
    def test_the_reference_gives_the_hashes_of_the_booklet(self) -> None:
        self.assertEqual(simple_hash("password"), "77323989")
        self.assertEqual(simple_hash("NIMPORTE QUOI"), "74364386")

    @unittest.skipUnless(shutil.which("g++"), "g++ is not installed")
    def test_same_hash_as_micropython(self) -> None:
        source = SKETCH.read_text(encoding="utf-8")
        with tempfile.TemporaryDirectory() as tmp:
            program = Path(tmp) / "host.cpp"
            body = function(source, "pad") + "\n\n" + function(source, "simpleHash")
            program.write_text(HOST % body, encoding="utf-8")
            binary = Path(tmp) / "host"
            subprocess.run(
                ["g++", "-std=c++17", str(program), "-o", str(binary)], check=True
            )
            output = subprocess.run(
                [str(binary), *TEXTS], check=True, capture_output=True, text=True
            ).stdout
        self.assertEqual(output.splitlines(), [simple_hash(text) for text in TEXTS])


if __name__ == "__main__":
    unittest.main()
