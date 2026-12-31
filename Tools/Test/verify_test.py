"""Holds Tools/verify.py to its promises: the rows it picks, what it calls a
moved criterion, and that nothing unclear reads as a pass.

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
    picks, _, unknown = verify.choose([change])
    return None if unknown else picks[path]


def criteria_of(*changes):
    return verify.moved_criteria(list(changes))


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
            "Engine/App/Private/FrameHost.cpp":
                {"app", "script:editor_document"},
            "Engine/UI/Private/UIRenderer.cpp":
                {"app", "script:editor_dock"},
            "Engine/Platform/Private/SDLInputProvider.cpp":
                {"app", "script:input_checks"},
            "Engine/Scene/Sample/Backlot/StageLoad.cpp": {"app", "content"},
            "Runtime/Editor/Private/SceneDocument.cpp": {
                "app", "script:editor_document", "script:editor_play",
                "script:editor_dock", "script:editor_modes"},
            "Runtime/Editor/Test/SceneDocumentTest.cpp": set(),
            "Engine/World/CMakeLists.txt": {"app", "script:verify_test"},
            "CMakeLists.txt": {"app", "script:verify_test"},
            "cmake/config.cmake": {"app"},
            "Tools/input_checks.ps1": {"script:input_checks"},
            "Tools/verify.py": {"script:verify_test"},
            "Tools/Test/verify_test.py": {"script:verify_test"},
            "Tools/cost_check.py":
                {"script:cost_check", "script:cost_check_test"},
            "Tools/gen.py": {"hand:run Tools/gen.py"},
            "Engine/Core/Public/HandleMap.hpp": set(),
            "Engine/RHI/Test/FrameTimelineTest.cpp": set(),
            "docs/rules.md": set(),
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
        for test, labels in verify.registered_tests()[0].items():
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


class Criteria(unittest.TestCase):
    TEST = "Engine/Core/Test/MathTest.cpp"

    def assertMoved(self, what, *changes):
        found = criteria_of(*changes)
        self.assertTrue(any(line.startswith(what) for line in found), found)

    def test_plain_work_moves_nothing(self):
        self.assertEqual(criteria_of(
            Change("M", "Engine/Core/Private/Math.cpp", ["return a;"], ["b"]),
            Change("M", self.TEST,
                   ["TEST(Math, Adds) {", "EXPECT_EQ(add(1, 2), 3);"], []),
            Change("M", "docs/rules.md", ["-Wno-switch, tolerance"], []),
            Change("M", "Tools/Test/verify_test.py", ["-Wno-switch"], []),
        ), [])

    def test_goldens(self):
        self.assertMoved("golden", Change(
            "M", "Engine/RHI/Spike/Golden/TexturedSpike.dx12.png", [], []))

    def test_a_removed_test(self):
        line = "TEST(Math, Adds) {"
        self.assertMoved("test removed", Change("M", self.TEST, [], [line]))
        moved = Change("A", "Engine/Core/Test/AddTest.cpp", [line], [])
        self.assertEqual(
            criteria_of(Change("M", self.TEST, [], [line]), moved), [])

    def test_a_thinned_test(self):
        gone = ["EXPECT_EQ(a, 1);", "EXPECT_EQ(b, 2);"]
        self.assertMoved("1 fewer assertions", Change(
            "M", self.TEST, ["EXPECT_EQ(a, 3);"], gone))

    def test_changed_numbers(self):
        self.assertMoved("tolerance changed", Change(
            "M", self.TEST,
            ["EXPECT_NEAR(a, b, 0.1f);"], ["EXPECT_NEAR(a, b, 0.001f);"]))
        self.assertMoved("pinned value changed", Change(
            "M", "Engine/Physics/Sample/Puzzle/PuzzlePins.cpp",
            ["0xa27c2c571e71a67f,"], ["0xa27c2c571e71a67e,"]))

    def test_a_changed_cost(self):
        header = "Engine/Core/Public/RangeUtil.hpp"
        line = "f32 sumOf(std::span<const f32> values) LINEAR;"
        self.assertMoved("written cost changed", Change(
            "M", header, [line.replace("LINEAR", "QUADRATIC")], [line]))
        self.assertEqual(criteria_of(
            Change("M", header, [line], [line.replace(" LINEAR", "")])), [])

    def test_silenced_checks(self):
        cmake = "cmake/config.cmake"
        self.assertMoved("warning silenced",
                         Change("M", cmake, ["-Wno-switch"], []))
        self.assertMoved("warning option removed",
                         Change("M", cmake, [], ["-Werror=switch"]))
        self.assertMoved("test skipped", Change(
            "M", self.TEST, ["TEST(Math, DISABLED_Adds) {"], []))
        self.assertMoved("test declaration removed", Change(
            "M", "Engine/RHI/Spike/CMakeLists.txt", [], ["TEST render"]))


class Reach(unittest.TestCase):
    TESTS = {"CoreTest": {"unit"}, "WorldTest": {"unit"}, "Spike": {"render"}}
    BUILT = {"CoreTest": {"Engine/Core/Public/HandleMap.hpp"},
             "WorldTest": {"Engine/Core/Public/HandleMap.hpp",
                           "Engine/World/Private/World.cpp"},
             "Spike": {"Engine/Render/Private/FrameGraph.cpp"}}

    def reached(self, path, status="M"):
        changes = [Change(status, path, [], [])]
        picks = verify.choose(changes)[0]
        return verify.reached(changes, picks, self.TESTS, self.BUILT)

    def test_a_source_reaches_the_tests_built_from_it(self):
        self.assertEqual(self.reached("Engine/World/Private/World.cpp"),
                         {"WorldTest"})
        self.assertEqual(self.reached("Engine/Core/Public/HandleMap.hpp"),
                         {"CoreTest", "WorldTest"})
        self.assertEqual(self.reached("Engine/Render/Private/FrameGraph.cpp"),
                         {"Spike"})

    def test_what_a_test_may_read_reaches_all_its_row_picks(self):
        for path in ("Engine/Shader/PBR.slang", "Engine/Shader/Shared.h",
                     "Engine/Render/Spike/Golden/Spike.dx12.png"):
            self.assertEqual(self.reached(path), set(self.TESTS), path)
        self.assertEqual(self.reached("CMakeLists.txt"),
                         {"CoreTest", "WorldTest"})
        self.assertEqual(
            self.reached("Engine/Render/Private/Gone.cpp", "D"),
            set(self.TESTS))

    def test_what_no_test_reads_reaches_none(self):
        for path in ("docs/rules.md", "CLAUDE.md", "Tools/build.ps1",
                     ".clang-format"):
            self.assertEqual(self.reached(path), set(), path)

    def test_a_runner_reaches_what_it_runs(self):
        self.assertEqual(self.reached("Tools/smoke_run.ps1"), {"Spike"})

    def test_the_build_knows_its_sources(self):
        """Needs a Debug build tree, and fails without one."""
        labels, programs = verify.registered_tests()
        built = verify.built_from(programs)
        self.assertEqual([test for test in labels if not built[test]], [])
        self.assertIn("Engine/World/Private/World.cpp",
                      built["CrowyWorldTest"])
        self.assertIn("Engine/Core/Public/Primitives.hpp",
                      built["CrowyWorldTest"])
        self.assertNotIn("Engine/World/Private/World.cpp",
                         built["CrowyCoreTest"])
        self.assertIn("Engine/Content/Check/ImageCompareCheck.cpp",
                      built["TexturedSpike"])


class Shaders(unittest.TestCase):
    def test_a_bare_integer_after_a_continuation_is_found(self):
        for literal in ("0", "12", "0x1F"):
            text = f"#define A \\\n    {literal}, 1\n"
            self.assertEqual(verify.unended_integers(text), [2], literal)
            self.assertEqual(
                verify.unended_integers(text.replace("\n", "\r\n")), [2])

    def test_what_slang_reads_safely_is_not(self):
        for token in ("0.5", "0.35f", "1e3", "5u", "{0", "a0"):
            text = f"#define A \\\n    {token}, 1\n#define B 0, 1\n"
            self.assertEqual(verify.unended_integers(text), [], token)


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
        self.assertEqual(verify.verdict(["a"], ["b"], ["c"])[0], 1)
        self.assertEqual(verify.verdict([], ["b"], ["c"])[0], 2)
        self.assertEqual(verify.verdict([], [], ["c"])[0], 3)
        self.assertEqual(verify.verdict([], [], [])[0], 0)

    def test_every_result_but_a_failure_names_what_did_not_run(self):
        self.assertIn("Playground", verify.verdict([], ["b"], ["Playground"])[1])
        self.assertIn("Playground", verify.verdict([], [], ["Playground"])[1])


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
