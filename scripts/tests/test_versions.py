# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for versions.json and scripts/versions.py."""

from __future__ import annotations

import importlib.util
import io
import json
import re
import subprocess
import sys
import tokenize
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "versions.py"
KEYS = {"core", "core_url", "fqbn", "STM32duinoBLE", "STeaMi", "STeaMi_commit", "arduino-cli"}


def load_module():
    spec = importlib.util.spec_from_file_location("versions", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def test_versions_json_is_valid() -> None:
    data = json.loads((ROOT / "versions.json").read_text(encoding="utf-8"))
    assert set(data) == KEYS
    assert all(isinstance(v, str) and v for v in data.values())
    for key in ("core", "STM32duinoBLE", "STeaMi", "arduino-cli"):
        assert re.fullmatch(r"\d+\.\d+\.\d+", data[key]), key
    assert re.fullmatch(r"[0-9a-f]{40}", data["STeaMi_commit"])
    assert data["fqbn"].count(":") == 2
    assert data["core_url"].startswith("https://")


def test_load_returns_the_file() -> None:
    mod = load_module()
    assert mod.load() == json.loads((ROOT / "versions.json").read_text(encoding="utf-8"))


def test_cli_prints_one_value() -> None:
    result = subprocess.run(
        [sys.executable, str(SCRIPT), "core"], capture_output=True, text=True, check=True
    )
    data = json.loads((ROOT / "versions.json").read_text(encoding="utf-8"))
    assert result.stdout == data["core"] + "\n"


def test_cli_refuses_unknown_key() -> None:
    result = subprocess.run(
        [sys.executable, str(SCRIPT), "nope"], capture_output=True, text=True
    )
    assert result.returncode != 0
    assert "nope" in result.stderr


# Fixed values, so that the tests below do not move with versions.json.
SAMPLE = {
    "core": "3.1.0",
    "STM32duinoBLE": "1.5.0",
    "arduino-cli": "1.6.0",
    "STeaMi": "0.50.1",
}


def checked_files() -> list[Path]:
    """The scripts and workflows that must read the versions from versions.json."""
    return sorted(
        p
        for pattern in ("scripts/*.sh", "scripts/*.py", ".github/workflows/*.yml")
        for p in ROOT.glob(pattern)
    )


def strip_hash_comments(text: str) -> str:
    """Blank the # comments of a shell script or a workflow, whole lines and
    ends of lines, outside quotes. Line numbers are kept."""
    lines = []
    for line in text.split("\n"):
        quote = None
        i = 0
        while i < len(line):
            char = line[i]
            if quote:
                if char == "\\" and quote == '"':
                    i += 1
                elif char == quote:
                    quote = None
            elif char in "'\"":
                quote = char
            elif char == "#" and (i == 0 or line[i - 1].isspace()):
                line = line[:i]
                break
            i += 1
        lines.append(line)
    return "\n".join(lines)


def strip_python_comments(text: str) -> str:
    """Blank the comments and the docstrings (a string alone as a statement)
    of a Python script. Line numbers are kept."""
    tokens = [
        t
        for t in tokenize.generate_tokens(io.StringIO(text).readline)
        if t.type != tokenize.NL
    ]
    spans = []
    previous = tokenize.NEWLINE
    for index, token in enumerate(tokens):
        if token.type == tokenize.COMMENT:
            spans.append((token.start, token.end))
            continue
        following = next(
            (t.type for t in tokens[index + 1 :] if t.type != tokenize.COMMENT),
            tokenize.ENDMARKER,
        )
        if (
            token.type == tokenize.STRING
            and previous in (tokenize.NEWLINE, tokenize.INDENT, tokenize.DEDENT)
            and following in (tokenize.NEWLINE, tokenize.ENDMARKER)
        ):
            spans.append((token.start, token.end))
        previous = token.type
    lines = text.split("\n")
    offsets = [0]
    for line in lines:
        offsets.append(offsets[-1] + len(line) + 1)
    chars = list(text)
    for (start_row, start_col), (end_row, end_col) in spans:
        start = offsets[start_row - 1] + start_col
        end = offsets[end_row - 1] + end_col
        for i in range(start, end):
            if chars[i] != "\n":
                chars[i] = " "
    return "".join(chars)


def repetitions(name: str, text: str, data: dict) -> list[tuple[str, str, int]]:
    """Return (key, value, line) for each value of data written in the code of
    text: comments and Python docstrings do not count, and a version counts
    only whole (3.1.0 is not in 13.1.0, 3.1.01 or 3.1.0.2)."""
    if name.endswith(".py"):
        code = strip_python_comments(text)
    else:
        code = strip_hash_comments(text)
    found = []
    for key, value in data.items():
        match = re.search(r"(?<![\d.])" + re.escape(value) + r"(?!\.?\d)", code)
        if match:
            found.append((key, value, code.count("\n", 0, match.start()) + 1))
    return found


def test_no_version_is_written_elsewhere() -> None:
    """versions.json is the only place that names the toolchain versions."""
    data = json.loads((ROOT / "versions.json").read_text(encoding="utf-8"))
    files = checked_files()
    assert files, "no script or workflow found"
    found = [
        f"{name}:{line} repeats {key} ({value})"
        for path in files
        for name in [str(path.relative_to(ROOT))]
        for key, value, line in repetitions(name, path.read_text(encoding="utf-8"), data)
    ]
    assert found == []


@pytest.mark.parametrize(
    ("key", "value"),
    [
        ("core", "3.3.0"),
        ("STM32duinoBLE", "3.3.0"),
        ("arduino-cli", "3.3.0"),
        ("STeaMi", "1.0.0"),
        ("STeaMi", "0.9.0"),
        ("STeaMi", "0.10.0"),
    ],
)
def test_comments_of_the_current_files_do_not_count(key: str, value: str) -> None:
    """Action pins (# v3.3.0), usage examples (v1.0.0) and explanations
    (0.10.0 > 0.9.0) are comments or docstrings, not a pinned version."""
    data = json.loads((ROOT / "versions.json").read_text(encoding="utf-8"))
    data[key] = value
    found = [
        (str(path.relative_to(ROOT)), hit)
        for path in checked_files()
        for hit in repetitions(
            str(path.relative_to(ROOT)), path.read_text(encoding="utf-8"), data
        )
    ]
    assert found == []


@pytest.mark.parametrize(
    ("name", "text", "key"),
    [
        ("ci.yml", "        run: arduino-cli core install STMicroelectronics:stm32@3.1.0\n", "core"),
        ("ci.yml", "        with:\n          version: 1.6.0\n", "arduino-cli"),
        ("ci.yml", "          version: 1.6.0  # pinned\n", "arduino-cli"),
        ("compile.sh", 'arduino-cli lib install "STeaMi@0.50.1"\n', "STeaMi"),
        ("compile.sh", "arduino-cli lib install STM32duinoBLE@1.5.0 # BLE\n", "STM32duinoBLE"),
        ("compile.sh", 'echo "see #12: STeaMi@0.50.1"\n', "STeaMi"),
        ("compile.sh", "echo Built with core 3.1.0.\n", "core"),
        ("tool.py", '"""Doc."""\n\nCORE = "3.1.0"  # the core\n', "core"),
        ("tool.py", 'def f():\n    """Doc."""\n    return f"STeaMi@{0}" or "0.50.1"\n', "STeaMi"),
    ],
)
def test_a_version_written_in_code_is_found(name: str, text: str, key: str) -> None:
    assert [hit[0] for hit in repetitions(name, text, SAMPLE)] == [key]


@pytest.mark.parametrize(
    ("name", "text"),
    [
        ("ci.yml", "# Installs the core 3.1.0.\nname: CI\n"),
        ("ci.yml", "      - uses: actions/checkout@abc123 # v3.1.0\n"),
        ("ci.yml", "        run: |\n          # STeaMi@0.50.1 is read from versions.json\n          true\n"),
        ("compile.sh", "#!/usr/bin/env bash\n# arduino-cli 1.6.0\nset -e  # STM32duinoBLE 1.5.0\n"),
        ("tool.py", '#!/usr/bin/env python3\n"""Usage: --tag v3.1.0."""\n# 1.6.0\nX = 1  # 0.50.1\n'),
        ("tool.py", 'def f():\n    """Compared as numbers, 1.5.0 > 0.50.1."""\n    return 0\n'),
        ("tool.py", 'class C:\n    """STeaMi 0.50.1\n\n    core 3.1.0\n    """\n'),
        ("ci.yml", "        run: echo 13.1.0 3.1.01 3.1.0.2 v11.6.0 0.50.10 10.50.1\n"),
    ],
)
def test_comments_docstrings_and_longer_numbers_do_not_count(name: str, text: str) -> None:
    assert repetitions(name, text, SAMPLE) == []


def test_arduino_cli_is_pinned_where_it_is_installed() -> None:
    """Each setup-arduino-cli takes the version read just before from versions.json."""
    uses = "uses: arduino/setup-arduino-cli@"  # pinned by commit SHA
    # Assigned first: in echo "cli=$(...)", a failure of versions.py would be
    # lost and setup-arduino-cli would silently take its default version.
    read = 'cli="$(python3 scripts/versions.py arduino-cli)"\n'
    output = 'echo "cli=$cli" >> "$GITHUB_OUTPUT"'
    pin = "version: ${{ steps.versions.outputs.cli }}"
    found = 0
    for path in sorted((ROOT / ".github" / "workflows").glob("*.yml")):
        text = path.read_text(encoding="utf-8")
        for position in [i for i in range(len(text)) if text.startswith(uses, i)]:
            found += 1
            name = path.relative_to(ROOT)
            before = text[:position]
            assert read in before and output in before, f"{name}: arduino-cli version not read"
            step = text[position:].split("\n      - ", 1)[0]
            assert pin in step, f"{name}: setup-arduino-cli without the pinned version"
    assert found == 2
