"""Build, pick the checks a change needs, run them, and print one result.

Usage (from anywhere in the repo):
    python Tools/verify.py            verify everything since master
    python Tools/verify.py --plan     only print what would run
    python Tools/verify.py --base <commit>

The change is every difference between the merge base with master and the
working tree: committed, staged, unstaged and untracked. Each path takes the
first row of RULES it matches; a path no row matches fails the run, so a new
folder cannot go unchecked.

A `skip` line names a test the change cannot reach: none of the changed C++
files is built into it, and nothing it may read while running has changed.

The last line is the result, and the exit code repeats it:
    0 PASS        every check the change can reach ran and passed
    1 FAIL        a check failed, or could not be chosen: fix the code, never
                  the check
    2 OWNER       the checks passed, but the change moves what passing means:
                  only the owner accepts the lines listed
    3 INCOMPLETE  nothing failed, but the check named could not run here
  130 STOPPED     interrupted before the end, so nothing is verified

In a terminal, one line updates in place while a step runs: how far it is, and
how long ago it last wrote anything. A step that hangs stops writing.

build/verify/<tree>.txt keeps the report. <tree> is the git tree of exactly
the files that were verified.
"""

import argparse
import collections
import datetime
import functools
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ElementTree
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WINDOWS = os.name == "nt"

# A check is a ctest label, "test:<name>", "script:<Tools/ name without its
# extension>" or "hand:<what a person has to do>". Every run also builds,
# picks `unit` and checks the format of the changed C++ files; a changed C++
# file also runs cost_check.
APP = {"app"}
DEVICE = {"gpu", "render"}
SCENARIO = {"scenario", "test:PhysicsPlayground"}
EDITOR = {"script:editor_document", "script:editor_play", "script:editor_dock",
          "script:editor_modes"}
RENDER = {"render", "test:Playground"}

# (pattern, checks): the first match decides, so a narrow row stands above
# the wide one it is cut from
RULES = [
    (r"Engine/Physics/Sample/Puzzle/", SCENARIO),
    (r"Engine/Scene/Sample/Backlot/", APP | {"content"}),
    # `unit`, which every run has, is all a unit test can change
    (r"(Engine/.+|Runtime/Editor)/(Test|TestSupport)/", set()),
    # the window path
    (r"Engine/(RHI|DX12RHI|MetalRHI)/.*(Swapchain|FramePacer)", DEVICE | APP),
    # compiled into every executable
    (r"Engine/Platform/Entry/", DEVICE | APP),
    (r"Engine/Platform/", APP | {"script:input_checks"}),
    (r"Engine/App/.*Input", APP | {"script:input_checks"}),
    (r"Engine/App/.*FrameHost", APP | {"script:editor_document"}),
    (r"Engine/UI/.*UIRenderer", APP | {"script:editor_dock"}),
    (r"Engine/(App|UI|Remote)/", APP),
    (r"Runtime/Editor/", APP | EDITOR),
    (r"Runtime/", APP),
    (r"Engine/Editor/.*SceneViewEditor",
     {"script:editor_play", "script:editor_modes"}),
    # the device
    (r"Engine/(RHI|DX12RHI|MetalRHI|Shader)/", DEVICE),
    (r"Engine/Render/Sample/Physics", SCENARIO),
    (r"Engine/Render/", RENDER),
    (r"Engine/(Effects|WorldEffects)/", {"gpu", "test:Island"}),
    (r"Engine/Scene/Spike/", {"render"}),
    (r"Engine/Scene/Sample/", APP),
    (r"Engine/Content/(Check/|.*ImageCompare)", {"render"}),
    (r"Engine/Physics/", SCENARIO),
    # CPU modules
    (
        r"Engine/(Asset|Content|Core|Editor|Log|Reflection|Scene|"
        r"Serialization|Session|World|WorldRender)/",
        set(),
    ),
    # a link or an option reaches every executable
    (r"(Engine/)?CMakeLists\.txt$|cmake/|CMakePresets\.json$", APP),
    (r"Content/Backlot/", {"content"}),
    (r"Content/", APP),
    # scripts
    (r"Tools/(verify|Test/verify_test)\.py$", {"script:verify_test"}),
    (r"Tools/(cost_check|Test/cost_check_test)\.py$",
     {"script:cost_check", "script:cost_check_test"}),
    (r"Tools/port\.",
     EDITOR | {"script:input_checks", "script:playground_edit"}),
    (r"Tools/smoke_run\.", DEVICE | APP),
    (r"Tools/(build|format_check)\.", set()),
    (
        r"Tools/(?P<script>input_checks|playground_edit|editor_\w+)\.",
        {"script:{script}"},
    ),
    (r"Tools/", {"hand:run {path}"}),
    # nothing here is compiled or loaded
    (r"(docs|\.claude|\.vscode)/|[^/]+\.md$", set()),
    (
        r"(\.clang-format|\.editorconfig|\.gitattributes|\.gitignore|"
        r"\.mcp\.json|Crowy\.project|LICENSE)$",
        set(),
    ),
]

# no test is built from these or reads them
UNREAD = re.compile(r"(docs|Tools|\.claude|\.vscode)/|[^/]+\.md$|\.[^/]+$|LICENSE$")

# a registration is a changed line, not a path
REGISTRATION = re.compile(r"\bCROWY_(STRUCT|COMPONENT|ENUM_BEGIN)\b")

CPP = re.compile(r"(Engine|Runtime)/.*\.(cpp|hpp|h)$")
SHADER = re.compile(r"Engine/.*\.(slang|h)$")
# Slang 2026.13 copies the token after a line continuation without ending it,
# and reads an integer past its end: it crashes or not by what the heap holds
# next. A float or a suffix (5u) stops the read.
UNENDED_INTEGER = re.compile(
    r"\\\r?\n[ \t]*(0[xX][0-9a-fA-F_]+|[0-9_]+)(?![\w.])")
CODE = re.compile(
    r".*(\.(cpp|hpp|h|mm|cmake|ps1|sh|py)|CMakeLists\.txt|CMakePresets\.json)$"
)

# ---------------------------------------------------------------- criteria
# Files whose every change moves what passing means.
CRITERION_FILES = [
    (r".*/Golden/", "golden or baseline"),
    (r"Engine/Content/.*ImageCompare", "how pictures are compared"),
    (r"Tools/verify\.py$", "which checks run"),
    (r"Tools/(smoke_run|format_check|cost_check)\.", "how a check judges"),
    (r"\.clang-format$", "the format rules"),
]
# Lines that weaken a check when they appear.
ADDED_CRITERIA = [
    (r"-Wno-|/wd\d|(?<![\w-])[-/]w(?![\w-])|diagnostic\s+ignored|\bNOLINT",
     "warning silenced"),
    (r"\bDISABLED_\w|\bGTEST_SKIP\b|SKIP_RETURN_CODE", "test skipped"),
]
# Lines that weaken a check when they go and do not come back elsewhere.
REMOVED_CRITERIA = [
    (r"-W(error|all|extra|thread-safety)|/W[X34]\b", "warning option removed"),
    (r"(?i)tolerance|epsilon|(EXPECT|ASSERT)_NEAR|expectNear",
     "tolerance changed"),
    (r"\b0x[0-9a-fA-F]{8,}", "pinned value changed"),
    (r"\bTEST (gpu|render|app)\b|\bLABELS\b|\badd_test\b|"
     r"\bcrowy_declare_(test|refusal)\b", "test declaration removed"),
    (r"expected-error", "refused code allowed"),
    (r"\b(LOGARITHMIC|LINEAR|QUADRATIC|CUBIC)(_IN)?\b",
     "written cost changed"),
]
TEST_NAME = re.compile(r"\b(?:TYPED_)?TEST(?:_[FP])?\(\s*(\w+)\s*,\s*(\w+)")
ASSERTION = re.compile(r"\b(EXPECT|ASSERT)_[A-Z]+|\bstatic_assert\b")
IN_TEST = re.compile(r".*/(Test|TestSupport|Check|Spike)/")
# the patterns above would match their own definitions
SELF = re.compile(r"Tools/(verify|cost_check|Test/\w+_test)\.py$")


Change = collections.namedtuple("Change", "status path added removed")


def git(*args, env=None):
    done = subprocess.run(
        ["git", "-c", "core.quotepath=off", *args],
        cwd=ROOT, env=env, capture_output=True, encoding="utf-8",
        errors="replace",
    )
    if done.returncode != 0:
        raise SystemExit(f"git {' '.join(args)}: {done.stderr.strip()}")
    return done.stdout


def working_tree():
    """The tree of the files on disk, leaving the real index alone."""
    with tempfile.TemporaryDirectory() as folder:
        env = dict(os.environ, GIT_INDEX_FILE=str(Path(folder) / "index"))
        git("read-tree", "HEAD", env=env)
        git("-c", "core.safecrlf=false", "add", "-A", env=env)
        return git("write-tree", env=env).strip()


def read_changes(base, tree):
    span = ["--no-renames", "--no-ext-diff", base, tree]
    names = git("diff", "--name-status", "-z", *span).split("\0")[:-1]
    changes = {
        path: Change(status[0], path, [], [])
        for status, path in zip(names[::2], names[1::2])
    }
    current = None
    in_hunk = False
    for line in git("diff", "-U0", *span).splitlines():
        if line.startswith("diff --git "):
            current = None
            in_hunk = False
        elif not in_hunk and line.startswith(("--- a/", "+++ b/")):
            current = changes.get(line[6:].rstrip("\t"), current)
        elif line.startswith("@@"):
            in_hunk = True
        elif in_hunk and current and line.startswith("+"):
            current.added.append(line[1:].strip())
        elif in_hunk and current and line.startswith("-"):
            current.removed.append(line[1:].strip())
    return list(changes.values())


def choose(changes):
    """({path: its checks}, one line per path saying why, paths without a
    row)"""
    picks, reasons, unknown = {}, [], []
    for change in changes:
        for pattern, wanted in RULES:
            match = re.match(pattern, change.path)
            if match:
                break
        else:
            unknown.append(change.path)
            continue
        names = dict(match.groupdict(), path=change.path)
        picked = {check.format(**names) for check in wanted}
        lines = change.added + change.removed
        if CPP.match(change.path) and any(map(REGISTRATION.search, lines)):
            picked |= APP
        if change.path.endswith("CMakeLists.txt"):
            # a link, or an executable whose sources need a row
            picked |= APP | {"script:verify_test"}
        picks[change.path] = picked
        reasons.append(
            f"{change.status} {change.path}: "
            + (", ".join(sorted(picked)) or "nothing more")
        )
    return picks, reasons, unknown


def moved_criteria(changes):
    """What the change does to the meaning of a pass, one line each."""
    found = []
    code = [
        change for change in changes
        if CODE.match(change.path) and not SELF.match(change.path)
    ]
    added = collections.Counter(line for c in code for line in c.added)
    removed = collections.Counter(line for c in code for line in c.removed)
    kept_tests = {
        name for c in code for name in TEST_NAME.findall("\n".join(c.added))
    }

    for change in changes:
        for pattern, what in CRITERION_FILES:
            if re.match(pattern, change.path):
                found.append(f"{what}: {change.path}")
                break
    for change in code:
        # a line that only moved is neither gone nor new
        new = [line for line in change.added if not removed[line]]
        gone = [line for line in change.removed if not added[line]]
        for lines, criteria in ((new, ADDED_CRITERIA),
                                (gone, REMOVED_CRITERIA)):
            for pattern, what in criteria:
                hits = [line for line in lines if re.search(pattern, line)]
                found += [f"{what}: {change.path}: {hit}" for hit in hits]
        for name in TEST_NAME.findall("\n".join(change.removed)):
            if name not in kept_tests:
                found.append(f"test removed: {change.path}: {'.'.join(name)}")
        if IN_TEST.match(change.path):
            lost = sum(bool(ASSERTION.search(line)) for line in gone)
            lost -= sum(bool(ASSERTION.search(line)) for line in new)
            if lost > 0:
                found.append(f"{lost} fewer assertions: {change.path}")
    return found


# ------------------------------------------------------------------ running
class Report:
    def __init__(self):
        self.lines, self.failed, self.missing = [], [], []
        self.live = sys.stdout.isatty()
        self.step, self.shown = "", 0

    def clear(self):
        if self.shown:
            print("\r" + " " * self.shown + "\r", end="", flush=True)
            self.shown = 0

    def say(self, line="", took=None):
        """The time a step took goes to the screen, not to the report."""
        self.lines.append(line)
        self.clear()
        print(line + (f"  {span(took)}" if took is not None else ""),
              flush=True)

    def result(self, name, state, note="", took=None):
        self.say(f"  {state:<8} {name}" + (f"  ({note})" if note else ""),
                 took)
        if state == "FAIL":
            self.failed.append(name)
        elif state == "NOT RUN":
            self.missing.append(f"{name} ({note})" if note else name)

    def running(self, name, progress, took, quiet):
        self.step = f"{name} {progress}".rstrip()
        if not self.live:
            return
        # a line that wraps cannot be drawn over
        width = shutil.get_terminal_size().columns - 1
        line = (f"  {'running':<8} {self.step}  {span(took)}"
                f"  last step {span(quiet)} ago")[:width]
        print("\r" + line.ljust(self.shown), end="", flush=True)
        self.shown = len(line)


def span(seconds):
    minutes, seconds = divmod(int(seconds), 60)
    return f"{minutes}m{seconds:02}s" if minutes else f"{seconds}s"


def build_progress(text):
    steps = re.findall(r"^\[(\d+/\d+)\] ", text, re.M)
    return steps[-1] if steps else "configuring"


def test_progress(text, total):
    ended = re.findall(r"^ *\d+/\d+ Test +#\d+: (\S+)", text, re.M)
    started = re.findall(r"^ +Start +\d+: (\S+)", text, re.M)
    oldest = next((name for name in started if name not in ended), "")
    return f"{len(ended)}/{total}  {oldest}".rstrip()


def written_since(path, began):
    """What `path` holds, or nothing while it is still an earlier run's."""
    try:
        if path.stat().st_mtime < began:
            return ""
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def run(report, name, command, log, env=None, watched=None,
        progress=lambda text: ""):
    """(exit code, seconds). `watched` is the log to follow when the command
    writes one of its own."""
    began = changed = time.time()
    size = 0
    with open(log, "w", encoding="utf-8", errors="replace") as out:
        process = subprocess.Popen(
            command, cwd=ROOT, stdout=out, stderr=subprocess.STDOUT, env=env)
        try:
            while True:
                text = written_since(watched or log, began)
                now = time.time()
                if len(text) != size:
                    size, changed = len(text), now
                report.running(name, progress(text), now - began,
                               now - changed)
                try:
                    return process.wait(1), time.time() - began
                except subprocess.TimeoutExpired:
                    pass
        except KeyboardInterrupt:
            # the console hands Ctrl+C to the child as well
            try:
                process.wait(10)
            except (subprocess.TimeoutExpired, KeyboardInterrupt):
                process.kill()
            raise


def script(name):
    for path in (ROOT / f"Tools/{name}.py", ROOT / f"Tools/Test/{name}.py"):
        if path.exists():
            return [sys.executable, str(path)]
    if WINDOWS:
        return ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass",
                "-File", str(ROOT / f"Tools/{name}.ps1")]
    return [str(ROOT / f"Tools/{name}.sh")]


def build(report, changes, folder):
    # sources are globbed, so CMake sees a file come or go only when it
    # configures again
    if any(c.status in "AD" for c in changes):
        os.utime(ROOT / "CMakeLists.txt")
    flag = ["-Config", "Debug"] if WINDOWS else ["--config", "Debug"]
    code, took = run(report, "build", script("build") + flag,
                     folder / "build.log",
                     watched=ROOT / "build/build-log.txt",
                     progress=build_progress)
    report.result("build", "FAIL" if code else "pass",
                  str(folder / "build.log") if code else "", took)
    return code == 0


def check_format(report, changes, folder):
    if any(c.path == ".clang-format" for c in changes):
        code, took = run(report, "format", script("format_check"),
                         folder / "format.log")
    else:
        files = [c.path for c in changes
                 if CPP.match(c.path) and c.status != "D"]
        code = took = 0
        for i in range(0, len(files), 100):
            part, seconds = run(
                report, "format",
                ["clang-format", "--dry-run", "-Werror", *files[i:i + 100]],
                folder / f"format-{i // 100}.log")
            code |= part
            took += seconds
    report.result("format", "FAIL" if code else "pass",
                  str(folder) if code else "", took)


def unended_integers(text):
    """The lines where a bare integer follows a line continuation."""
    return [text.count("\n", 0, match.end()) + 1
            for match in UNENDED_INTEGER.finditer(text)]


def check_shaders(report, changes):
    for change in changes:
        if change.status == "D" or not SHADER.match(change.path):
            continue
        text = (ROOT / change.path).read_text(encoding="utf-8")
        for line in unended_integers(text):
            report.result(f"{change.path}:{line}", "FAIL",
                          "a bare integer right after `\\` can crash Slang; "
                          "write 0u or put another token first")


def registered_tests():
    """({test: its labels}, {test: the programs it runs, as paths in build/})"""
    listed = subprocess.run(
        ["ctest", "--test-dir", "build", "-C", "Debug",
         "--show-only=json-v1"],
        cwd=ROOT, capture_output=True, encoding="utf-8",
    )
    tests, programs = {}, {}
    for test in json.loads(listed.stdout)["tests"]:
        labels = [p["value"] for p in test.get("properties", [])
                  if p["name"] == "LABELS"]
        tests[test["name"]] = set(labels[0]) if labels else set()
        built = [Path(word) for word in test["command"]
                 if Path(word).is_relative_to(ROOT / "build")]
        if any("smoke_run" in word for word in test["command"]):
            # it judges the picture
            built += [path.with_stem("ImageCompareCheck") for path in built]
        programs[test["name"]] = {
            path.relative_to(ROOT / "build").as_posix() for path in built}
    return tests, programs


def tests_for(checks, tests):
    """(test names, checks that name no test)"""
    names, empty = set(), []
    for check in sorted(checks):
        if check.startswith("test:"):
            hits = {check[5:]} & tests.keys()
        else:
            hits = {name for name, labels in tests.items() if check in labels}
        names |= hits
        if not hits:
            empty.append(check)
    return names, empty


def reached(changes, picks, tests, inputs):
    """The tests a change may break. `inputs` holds the sources each test is
    built from; a file that is not C++, or is gone, reaches every test its row
    picks."""
    names = set()
    for change in changes:
        checks = picks.get(change.path, set())
        if not UNREAD.match(change.path):
            checks = checks | {"unit"}
        picked, _ = tests_for(checks, tests)
        if (CPP.match(change.path) and not SHADER.match(change.path)
                and change.status != "D"):
            picked = {name for name in picked if change.path in inputs[name]}
        names |= picked
    return names


def built_from(commands):
    """{test: the repository's files its programs are compiled from}"""
    folder = ROOT / "build"
    cache = (folder / "CMakeCache.txt").read_text(encoding="utf-8")
    ninja = [re.search(r"^CMAKE_MAKE_PROGRAM:\w+=(.+)$", cache, re.M)[1],
             "-C", str(folder), "-f", "build-Debug.ninja", "-t"]

    def ask(*args):
        return subprocess.run([*ninja, *args], capture_output=True, check=True,
                              encoding="utf-8", errors="replace").stdout

    @functools.lru_cache(None)
    def place(path):
        return os.path.normcase(os.path.normpath(folder / path))

    known = {place(ROOT / path): path for path in
             git("ls-files", "-co", "--exclude-standard").splitlines()}
    headers, current = {}, None
    for line in ask("deps").splitlines():
        if line.startswith("    "):
            path = known.get(place(line[4:]))
            if path:
                current.add(path)
        elif ": #deps " in line:
            current = headers.setdefault(place(line.split(": #deps ")[0]),
                                         set())

    def sources(program):
        files = set()
        for path in map(place, ask("inputs", program).splitlines()):
            files |= {known[path]} if path in known else headers.get(path, set())
        return files

    programs = sorted(set().union(*commands.values()))
    with ThreadPoolExecutor(8) as pool:
        found = dict(zip(programs, pool.map(sources, programs)))
    return {test: set().union(*(found[program] for program in used))
            for test, used in commands.items()}


def read_junit(path):
    """[(test, state, note)] of a ctest run; a skip is never a pass."""
    results = []
    for case in ElementTree.parse(path).getroot().iter("testcase"):
        output = case.findtext("system-out") or ""
        skipped = re.search(r"^\[  SKIPPED \] (\d+) tests?", output, re.M)
        if case.get("status") == "run" and not skipped:
            state, note = "pass", ""
        elif case.get("status") == "run":
            state, note = "NOT RUN", f"{skipped[1]} skipped inside"
        elif case.find("skipped") is not None:
            state, note = "NOT RUN", "skipped itself: content missing"
        else:
            state, note = "FAIL", ""
        results.append((case.get("name"), state, note))
    return sorted(results)


def run_tests(report, changes, picks, folder):
    tests, programs = registered_tests()
    picked, empty = tests_for(
        {check for checks in picks.values() for check in checks
         if not check.startswith(("script:", "hand:"))} | {"unit"}, tests)
    for check in empty:
        report.result(check, "FAIL", "names no registered test")
    names = reached(changes, picks, tests, built_from(programs))
    for name in sorted(picked - names):
        report.result(name, "skip")
    if not names:
        return
    junit = folder / "ctest.xml"
    junit.unlink(missing_ok=True)
    env = dict(os.environ)
    env.setdefault("CROWY_WINDOW_DISPLAY", "1")
    pattern = "^(" + "|".join(map(re.escape, sorted(names))) + ")$"
    run(report, "tests",
        ["ctest", "--test-dir", "build", "-C", "Debug", "-j", "8",
         "-R", pattern, "--output-on-failure", "--output-junit", str(junit),
         "--test-output-size-passed", "1000000"],
        folder / "ctest.log", env,
        progress=lambda text: test_progress(text, len(names)))
    results = read_junit(junit) if junit.exists() else []
    for name, state, note in results:
        report.result(name, state,
                      str(folder / "ctest.log") if state == "FAIL" else note)
    for name in sorted(names - {name for name, _, _ in results}):
        report.result(name, "FAIL", "ctest reported nothing for it")


def run_scripts(report, checks, folder):
    env = dict(os.environ)
    env.setdefault("CROWY_WINDOW_DISPLAY", "1")
    for check in sorted(checks):
        kind, _, name = check.partition(":")
        if kind == "hand":
            report.result(name, "NOT RUN", "a person runs this one")
        elif kind == "script":
            log = folder / f"{name}.log"
            code, took = run(report, name, script(name), log, env)
            state = {0: "pass", 77: "NOT RUN"}.get(code, "FAIL")
            report.result(name, state, "" if code == 0 else str(log), took)


def verdict(failed, criteria, missing):
    if failed:
        return 1, "FAIL: " + ", ".join(failed)
    not_run = "not run here: " + ", ".join(missing) if missing else ""
    if criteria:
        line = "OWNER: passed, but what passing means has changed (above)"
        return 2, line + (f"; {not_run}" if missing else "")
    if missing:
        return 3, f"INCOMPLETE: {not_run}"
    return 0, "PASS"


def stopped(step):
    return f"STOPPED: {step + ', ' if step else ''}nothing is verified yet"


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("--base", help="commit to compare with")
    parser.add_argument("--plan", action="store_true",
                        help="print what would run, and stop")
    args = parser.parse_args()
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8")
    report = Report()
    try:
        return verify(args, report)
    except KeyboardInterrupt:
        report.say()
        report.say(stopped(report.step))
        return 130


def verify(args, report):
    base = git("merge-base", "HEAD", args.base or "master").strip()
    tree = working_tree()
    changes = read_changes(base, tree)
    picks, reasons, unknown = choose(changes)
    checks = set().union(*picks.values())
    criteria = moved_criteria(changes)
    if any(CPP.match(change.path) for change in changes):
        checks.add("script:cost_check")

    report.say(f"base {base[:12]}  tree {tree}")
    report.say(datetime.datetime.now().strftime("%Y-%m-%d %H:%M"))
    if not changes:
        report.say("FAIL: nothing changed since the base, so nothing to verify")
        return 1
    report.say("\nchanged, and what each path adds to build, unit, format and "
               "cost:")
    for reason in reasons:
        report.say(f"  {reason}")
    for path in unknown:
        report.say(f"  {path}: NO ROW in Tools/verify.py")
        report.failed.append(f"no row for {path}")
    if criteria:
        report.say("\nwhat passing means has changed; only the owner accepts it:")
        for line in criteria:
            report.say(f"  {line}")
    if args.plan:
        return 1 if unknown else 0

    folder = ROOT / "build/verify"
    folder.mkdir(parents=True, exist_ok=True)
    report.say("\nchecks:")
    check_format(report, changes, folder)
    check_shaders(report, changes)
    if build(report, changes, folder):
        run_tests(report, changes, picks, folder)
        run_scripts(report, checks, folder)
    if working_tree() != tree:
        report.result("files", "FAIL", "changed while the checks ran")

    code, line = verdict(report.failed, criteria, report.missing)
    record = folder / f"{tree}.txt"
    report.say(f"\nreport: {record.relative_to(ROOT).as_posix()}")
    report.say(line)
    record.write_text("\n".join(report.lines) + "\n", encoding="utf-8")
    return code


if __name__ == "__main__":
    sys.exit(main())
