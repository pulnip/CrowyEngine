"""Holds Tools/verify.py to its promises: the rows it picks, and that nothing
unclear reads as a pass.

Usage: python Tools/Test/verify_test.py
"""

import contextlib
import io
import json
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import verify
from verify import Change


def checks_of(path, added=(), removed=()):
    change = Change("M", path, list(added), list(removed))
    checks, _, unknown = verify.choose([change])
    return None if unknown else checks


class Rows(unittest.TestCase):
    def test_every_tracked_file_has_a_row(self):
        paths = subprocess.run(
            ["git", "ls-files", "-z"], cwd=verify.ROOT, capture_output=True,
            encoding="utf-8", check=True,
        ).stdout.split("\0")[:-1]
        changes = [Change("M", path, [], []) for path in paths]
        self.assertEqual(verify.choose(changes)[2], [])

    def test_an_unknown_folder_has_none(self):
        self.assertIsNone(checks_of("Engine/Audio/Private/Mixer.cpp"))
        self.assertIsNone(checks_of("Plugins/readme.txt"))

    def test_rows(self):
        device = {"gpu", "render"}
        rows = {
            "Engine/RHI/Public/RHICommandList.hpp": device,
            "Engine/DX12RHI/Private/DX12Buffer.cpp": device,
            "Engine/Shader/PBR.slang": device,
            "Engine/DX12RHI/Private/DX12Swapchain.cpp": device | {"app"},
            "Engine/Render/Private/FrameGraph.cpp":
                {"render", "test:Playground"},
            "Engine/Effects/Shader/Meteors.slang": {"gpu", "test:Island"},
            "Engine/Physics/Private/PhysicsWorld.cpp":
                {"scenario", "test:PhysicsPlayground"},
            "Engine/Physics/Sample/Puzzle/PuzzlePins.cpp":
                {"scenario", "test:PhysicsPlayground"},
            "Engine/App/Private/FrameHost.cpp": {"app"},
            "Engine/UI/Private/UIRenderer.cpp": {"app"},
            "Engine/Platform/Private/SDLInputProvider.cpp":
                {"app", "script:input_checks"},
            "Engine/Render/Sample/Stage/StageLoader.cpp":
                {"app", "content", "script:stage_cuts"},
            "Engine/World/CMakeLists.txt": {"app", "script:verify_test"},
            "CMakeLists.txt": {"app", "script:verify_test"},
            "cmake/config.cmake": {"app"},
            "Tools/input_checks.ps1": {"script:input_checks"},
            "Tools/verify.py": {"script:verify_test"},
            "Tools/Test/verify_test.py": {"script:verify_test"},
            "Tools/gen.py": {"hand:run Tools/gen.py"},
            "Engine/Core/Public/HandleMap.hpp": set(),
            "Engine/RHI/Test/FrameTimelineTest.cpp": set(),
            "docs/testing.md": set(),
        }
        for path, checks in rows.items():
            with self.subTest(path):
                self.assertEqual(checks_of(path), checks)

    def test_a_test_runs_when_its_own_source_changes(self):
        """Needs a Debug build tree, and fails without one."""
        commands = json.loads(
            (verify.ROOT / "build/compile_commands.json").read_text("utf-8"))
        sources = {}
        for command in commands:
            target = re.search(r"CMakeFiles[\\/]([^\\/]+)\.dir[\\/]Debug[\\/]",
                               command.get("output", ""))
            path = Path(command["file"]).resolve()
            if target and path.is_relative_to(verify.ROOT):
                sources.setdefault(target[1], set()).add(
                    path.relative_to(verify.ROOT).as_posix())
        for test, labels in verify.registered_tests().items():
            if "unit" in labels:
                continue
            own = {path for path in sources.get(test, ())
                   if path.startswith(("Engine/", "Runtime/"))}
            self.assertTrue(own, f"{test} has no source of its own")
            for path in sorted(own):
                with self.subTest(test, path=path):
                    self.assertTrue(
                        checks_of(path) & (labels | {f"test:{test}"}))

    def test_a_registration_adds_app(self):
        path = "Engine/World/Public/Light.hpp"
        line = "CROWY_COMPONENT(Light, color)"
        self.assertEqual(checks_of(path, added=[line]), {"app"})
        self.assertEqual(checks_of(path, removed=[line]), {"app"})


class Results(unittest.TestCase):
    def test_a_skip_is_not_a_pass(self):
        cases = """<testsuite>
<testcase name="Good" status="run"><system-out>ok</system-out></testcase>
<testcase name="Inner" status="run"><system-out>
[  SKIPPED ] 2 tests, listed below:</system-out></testcase>
<testcase name="Outer" status="notrun"><skipped message="x"/></testcase>
<testcase name="Bad" status="fail"><failure message=""/></testcase>
</testsuite>"""
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "ctest.xml"
            path.write_text(cases, encoding="utf-8")
            states = {name: state for name, state, _ in
                      verify.read_junit(path)}
        self.assertEqual(states, {"Good": "pass", "Inner": "NOT RUN",
                                  "Outer": "NOT RUN", "Bad": "FAIL"})

    def test_a_check_that_names_no_test_is_reported(self):
        tests = {"CrowyCoreTest": {"unit"}, "Island": {"app"}}
        self.assertEqual(verify.tests_for({"unit", "test:Island"}, tests),
                         ({"CrowyCoreTest", "Island"}, []))
        self.assertEqual(verify.tests_for({"gpu", "test:Gone"}, tests),
                         (set(), ["gpu", "test:Gone"]))

    def test_the_worst_result_wins(self):
        self.assertEqual(verify.verdict(["a"], ["c"])[0], 1)
        self.assertEqual(verify.verdict([], ["c"])[0], 3)
        self.assertEqual(verify.verdict([], [])[0], 0)


class Progress(unittest.TestCase):
    def test_the_build_shows_its_last_step(self):
        self.assertEqual(verify.build_progress("-- Configuring\n"),
                         "configuring")
        self.assertEqual(
            verify.build_progress("[1/9] Building a\nnote\n[2/9] Linking b\n"),
            "2/9")

    def test_the_tests_show_the_one_running_longest(self):
        log = ("      Start  1: Quick\n      Start 12: Slow\n"
               "      Start  3: Later\n"
               " 1/44 Test  #1: Quick ............   Passed    0.10 sec\n")
        self.assertEqual(verify.test_progress(log, 44), "1/44  Slow")
        self.assertEqual(verify.test_progress("", 44), "0/44")

    def test_an_earlier_log_is_not_progress(self):
        with tempfile.TemporaryDirectory() as folder:
            log = Path(folder, "log")
            log.write_text("[195/428] Building a\n")
            began = log.stat().st_mtime
            self.assertEqual(verify.written_since(log, began + 1), "")
            self.assertNotEqual(verify.written_since(log, began), "")

    def test_an_interrupted_run_says_so_and_does_not_pass(self):
        def interrupted(args, report):
            report.running("build", "143/233", 80, 2)
            raise KeyboardInterrupt

        out = io.TextIOWrapper(io.BytesIO(), encoding="utf-8")
        with mock.patch.object(verify, "verify", interrupted), \
                mock.patch.object(sys, "argv", ["verify.py"]), \
                contextlib.redirect_stdout(out):
            self.assertEqual(verify.main(), 130)
            out.seek(0)
            self.assertEqual(
                out.read().splitlines()[-1],
                "STOPPED: build 143/233, nothing is verified yet")


if __name__ == "__main__":
    sys.exit(unittest.main())
