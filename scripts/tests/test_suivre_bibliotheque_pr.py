# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for the step "Open the pull request" of suivre-bibliotheque.yml.

The shell of the step is taken from the workflow as it is, and run with a fake
gh (which answers from a JSON state and logs its calls) and a fake
scripts/bump-branch.sh; scripts/robot-prs.py is the real one. The fake gh
answers the read of outils.json in arduino-steami-lib like GitHub: the content,
or a 404 when the tag has no such file (every tag up to v0.50.1).
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import textwrap
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
WORKFLOW = ROOT / ".github" / "workflows" / "suivre-bibliotheque.yml"
STEP = "      - name: Open the pull request\n"

FAKE_GH = """\
#!{python}
import json, os, sys
state_path = os.environ["FAKE_STATE"]
with open(state_path, encoding="utf-8") as f:
    state = json.load(f)
args = sys.argv[1:]
with open(os.environ["FAKE_LOG"], "a", encoding="utf-8") as f:
    f.write(json.dumps(args) + "\\n")
if args[:2] == ["pr", "list"]:
    if "--head" in args:
        print("0")
    else:
        print(json.dumps(state["bot_prs"]))
elif args[:1] == ["api"] and any("contents/outils.json" in a for a in args):
    with open(os.environ["FAKE_OUTILS_LOG"], "a", encoding="utf-8") as f:
        f.write(json.dumps({{"args": args, "token": os.environ.get("GH_TOKEN")}}) + "\\n")
    outils = state.get("outils")
    if outils is None:
        print('{{"message":"Not Found","status":"404"}}')
        sys.exit("gh: Not Found (HTTP 404)")
    if outils == "no-tag":
        print('{{"message":"No commit found for the ref","status":"404"}}')
        sys.exit("gh: No commit found for the ref v0 (HTTP 404)")
    if outils == "server-error":
        sys.exit("gh: Server Error (HTTP 500)")
    sys.stdout.write(outils)
elif args[:1] == ["api"]:
    print("123")
elif args[:2] == ["pr", "view"]:
    print("MERGEABLE")
elif args[:2] == ["pr", "create"]:
    branch = args[args.index("--head") + 1]
    state["bot_prs"].append({{"number": 99, "headRefName": branch}})
    with open(state_path, "w", encoding="utf-8") as f:
        json.dump(state, f)
    print("https://github.com/steamicc/arduino-steami-sample/pull/99")
elif args[:2] == ["pr", "close"]:
    pass
else:
    sys.exit("unexpected gh call: " + " ".join(args))
"""

FAKE_BUMP = """\
#!/usr/bin/env bash
echo "$VERSION $BRANCH" >> "$FAKE_BUMP_LOG"
if [ -n "${OUTILS:-}" ]; then
    cp "$OUTILS" "$FAKE_OUTILS_COPY"
    printf '%s' "${FAKE_TOOL_LINES:-}"
fi
echo "result=pushed"
"""


def step_script() -> str:
    """Return the shell of the step, dedented, as GitHub runs it."""
    text = WORKFLOW.read_text(encoding="utf-8")
    assert text.count(STEP) == 1
    rest = text.split(STEP, 1)[1]
    lines = rest.splitlines()
    start = next(i for i, line in enumerate(lines) if line.strip() == "run: |") + 1
    body = []
    for line in lines[start:]:
        if line.strip() and not line.startswith(" " * 10):
            break
        body.append(line)
    return textwrap.dedent("\n".join(body)) + "\n"


def run_step(
    tmp_path: Path,
    version: str,
    bot_prs: list[dict],
    tag: str = "v0.49.0",
    outils: str | None = None,
    tool_lines: str = "",
    expect_ok: bool = True,
) -> dict:
    work = tmp_path / "work"
    (work / "scripts").mkdir(parents=True)
    shutil.copy(ROOT / "scripts" / "robot-prs.py", work / "scripts" / "robot-prs.py")
    bump = work / "scripts" / "bump-branch.sh"
    bump.write_text(FAKE_BUMP, encoding="utf-8")
    bump.chmod(0o755)
    bin_dir = tmp_path / "bin"
    bin_dir.mkdir()
    gh = bin_dir / "gh"
    gh.write_text(FAKE_GH.format(python=sys.executable), encoding="utf-8")
    gh.chmod(0o755)
    env = {
        **os.environ,
        "GIT_CONFIG_GLOBAL": os.devnull,
        "GIT_CONFIG_NOSYSTEM": "1",
    }
    subprocess.run(["git", "init", "-q"], cwd=work, env=env, check=True)

    state = tmp_path / "state.json"
    state.write_text(json.dumps({"bot_prs": bot_prs, "outils": outils}), encoding="utf-8")
    runner_temp = tmp_path / "runner"
    runner_temp.mkdir()
    output = tmp_path / "output"
    output.write_text("", encoding="utf-8")
    script = tmp_path / "step.sh"
    script.write_text(step_script(), encoding="utf-8")
    env.update(
        {
            "PATH": f"{bin_dir}{os.pathsep}{os.environ['PATH']}",
            "FAKE_STATE": str(state),
            "FAKE_LOG": str(tmp_path / "gh.log"),
            "FAKE_BUMP_LOG": str(tmp_path / "bump.log"),
            "FAKE_OUTILS_LOG": str(tmp_path / "outils.log"),
            "FAKE_OUTILS_COPY": str(tmp_path / "outils-copy.json"),
            "FAKE_TOOL_LINES": tool_lines,
            "LIB_TOKEN": "read-only",
            "GITHUB_OUTPUT": str(output),
            "RUNNER_TEMP": str(runner_temp),
            "GH_TOKEN": "fake",
            "GH_REPO": "steamicc/arduino-steami-sample",
            "APP_SLUG": "robot",
            "TAG": tag,
            "VERSION": version,
        }
    )
    result = subprocess.run(
        ["bash", "-e", str(script)],
        cwd=work,
        env=env,
        capture_output=True,
        text=True,
        check=False,
    )
    if expect_ok:
        assert result.returncode == 0, result.stdout + result.stderr
    log_path = tmp_path / "gh.log"
    calls = (
        [json.loads(line) for line in log_path.read_text().splitlines()]
        if log_path.exists()
        else []
    )
    bump_log = tmp_path / "bump.log"
    outils_log = tmp_path / "outils.log"
    outils_copy = tmp_path / "outils-copy.json"
    return {
        "returncode": result.returncode,
        "stderr": result.stderr,
        "outils_reads": (
            [json.loads(line) for line in outils_log.read_text().splitlines()]
            if outils_log.exists()
            else []
        ),
        "outils_given": outils_copy.read_text() if outils_copy.exists() else None,
        "stdout": result.stdout,
        "output": output.read_text(encoding="utf-8").splitlines(),
        "created": [c for c in calls if c[:2] == ["pr", "create"]],
        "closed": [c[2] for c in calls if c[:2] == ["pr", "close"]],
        "bumped": bump_log.read_text().splitlines() if bump_log.exists() else [],
    }


def pr(number: int, version: str) -> dict:
    return {"number": number, "headRefName": f"fix/steami-{version}"}


@pytest.fixture(autouse=True)
def needs_bash() -> None:
    if shutil.which("bash") is None or shutil.which("git") is None:
        pytest.skip("bash and git are needed")


def test_stale_index_neither_opens_nor_closes(tmp_path: Path) -> None:
    # versions.json at 0.47.1, the pull request of 0.48.1 is open, and the
    # index of this run (a CDN node not updated yet) lists only 0.48.0.
    run = run_step(tmp_path, "0.48.0", [pr(60, "0.48.1")])
    assert run["output"] == ["pr="]
    assert run["created"] == []
    assert run["closed"] == []
    assert run["bumped"] == []
    assert "#60" in run["stdout"]


def test_stale_index_keeps_both_when_the_older_one_is_open(tmp_path: Path) -> None:
    run = run_step(tmp_path, "0.48.0", [pr(59, "0.48.0"), pr(60, "0.48.1")])
    assert run["output"] == ["pr="]
    assert run["closed"] == []
    assert run["bumped"] == []


def test_new_version_opens_and_closes_only_older_ones(tmp_path: Path) -> None:
    run = run_step(tmp_path, "0.48.1", [pr(58, "0.48.0"), pr(57, "0.47.2")])
    assert run["bumped"] == ["0.48.1 fix/steami-0.48.1"]
    assert len(run["created"]) == 1
    create = run["created"][0]
    assert create[create.index("--head") + 1] == "fix/steami-0.48.1"
    assert (
        create[create.index("--title") + 1]
        == "fix(deps): Compile the sketches with STeaMi 0.48.1."
    )
    assert sorted(run["closed"]) == ["57", "58"]
    assert run["output"] == ["pr=99"]


def test_existing_pull_request_closes_only_older_ones(tmp_path: Path) -> None:
    prs = [
        pr(60, "0.48.1"),
        pr(58, "0.48.0"),
        {"number": 70, "headRefName": "fix/steami-next"},
    ]
    run = run_step(tmp_path, "0.48.1", prs)
    assert run["bumped"] == []
    assert run["created"] == []
    assert run["closed"] == ["58"]
    assert run["output"] == ["pr=60"]


OUTILS = (
    '{"platformio-core": "6.1.19", "ststm32": "20.0.0",'
    ' "framework-arduinoststm32": "4.90807.0", "stm32duino": "9.8.7",'
    ' "STM32duinoBLE": "9.8.6", "arduino-cli": "9.8.5"}\n'
)


def body(run: dict) -> str:
    create = run["created"][0]
    return create[create.index("--body") + 1]


def test_tools_are_read_at_the_tag_of_the_pinned_version(tmp_path: Path) -> None:
    run = run_step(tmp_path, "0.48.1", [], tag="v0.49.0", outils=OUTILS)
    assert len(run["outils_reads"]) == 1
    read = run["outils_reads"][0]
    assert "repos/steamicc/arduino-steami-lib/contents/outils.json?ref=v0.48.1" in read["args"]
    # GITHUB_TOKEN, like the read of the latest release: the token of the App
    # is restricted to this repository.
    assert read["token"] == "read-only"


def test_tag_without_tools_changes_only_steami(tmp_path: Path) -> None:
    """Every tag up to v0.50.1 has no outils.json: the robot works as before."""
    run = run_step(tmp_path, "0.48.1", [], outils=None)
    assert run["bumped"] == ["0.48.1 fix/steami-0.48.1"]
    assert run["outils_given"] is None, "OUTILS given to bump-branch.sh"
    assert run["output"] == ["pr=99"]
    text = body(run)
    assert "no `outils.json` at v0.48.1" in text
    assert "only STeaMi changes" in text


def test_tools_of_the_library_go_with_the_bump(tmp_path: Path) -> None:
    lines = "tool=core 3.1.0 9.8.7\ntool=STM32duinoBLE 1.5.0 9.8.6\ntool=arduino-cli 1.6.0 9.8.5\n"
    run = run_step(tmp_path, "0.48.1", [], outils=OUTILS, tool_lines=lines)
    assert run["bumped"] == ["0.48.1 fix/steami-0.48.1"]
    assert run["outils_given"] == OUTILS
    text = body(run)
    assert "`outils.json` of arduino-steami-lib at v0.48.1" in text
    assert "`core` 3.1.0 → 9.8.7" in text
    assert "`STM32duinoBLE` 1.5.0 → 9.8.6" in text
    assert "`arduino-cli` 1.6.0 → 9.8.5" in text
    assert run["output"] == ["pr=99"]


def test_tools_already_pinned_are_said_so(tmp_path: Path) -> None:
    run = run_step(tmp_path, "0.48.1", [], outils=OUTILS, tool_lines="")
    assert run["outils_given"] == OUTILS
    assert "are already pinned" in body(run)


@pytest.mark.parametrize("outils", ["server-error", "no-tag"])
def test_failed_read_of_the_tools_opens_nothing(tmp_path: Path, outils: str) -> None:
    run = run_step(tmp_path, "0.48.1", [pr(58, "0.48.0")], outils=outils, expect_ok=False)
    assert run["returncode"] != 0
    assert run["bumped"] == []
    assert run["created"] == []
    assert run["closed"] == []


def test_open_pull_request_does_not_read_the_tools(tmp_path: Path) -> None:
    run = run_step(tmp_path, "0.48.1", [pr(60, "0.48.1")], outils=OUTILS)
    assert run["outils_reads"] == []
    assert run["bumped"] == []
