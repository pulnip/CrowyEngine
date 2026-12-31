"""Compare the costs written in headers with the calls the code makes.

Usage (after a Debug build):
    python Tools/cost_check.py

Reads every engine source that sees Core/Cost.hpp through clang's syntax tree
and exits 1 when a function costs more than it says, or when a cost is written
against the rules below.

    f32 sumOf(std::span<const f32> values) LINEAR;
    usize indexOf(const FieldBuffer& field) const LINEAR_IN(fields);

- The word alone: the function has one parameter, and only its size sets the
  cost. _IN names what grows when that is anything else. Two names are a
  product: QUADRATIC_IN(touches, fields).
- It goes on the first declaration.
- A function without one has an unknown cost, not a low one.
- n log n is written as the next word up.

Each loop around a call adds one power. An argument whose size is part of its
type (T[2], std::array) adds none.

Not found:
- a slow loop in the function's own body, or in a standard algorithm;
- a single parameter with a size, when a member is what really grows;
- a cost passed on, outside any loop, by a function that writes none;
- a call through a constructor, or an override that costs more than its base;
- anything in tests, checks, spikes and samples.
"""

import collections
import concurrent.futures
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
# the code whose calls are judged; tests and samples may call as they like
JUDGED = re.compile(r"(Engine/(?:[^/]+/)+(Public|Private)|Runtime)/")
NOT_JUDGED = re.compile(r"/(Test|TestSupport|Check|Spike|Sample)/")

DEGREE = {"logarithmic": 0.5, "linear": 1, "quadratic": 2, "cubic": 3}

FUNCTIONS = {"FunctionDecl", "CXXMethodDecl", "CXXConstructorDecl",
             "CXXDestructorDecl", "CXXConversionDecl"}
# loop -> how many of its first children run once, not once per turn
LOOPS = {"ForStmt": 1, "CXXForRangeStmt": 4, "WhileStmt": 0, "DoStmt": 0}
CALLS = {"CallExpr", "CXXMemberCallExpr", "CXXOperatorCallExpr"}
# what clang wraps around an argument without changing what it names
WRAPPERS = {"ImplicitCastExpr", "ParenExpr", "CXXConstructExpr",
            "MaterializeTemporaryExpr", "CXXBindTemporaryExpr",
            "ExprWithCleanups", "CXXFunctionalCastExpr"}

NODE = re.compile(r"[| `-]*")
DECLARED = re.compile(r"\w+ (0x\w+)(?: parent 0x\w+)?(?: prev (0x\w+))? ")
PLACE = re.compile(
    r"(?P<file>(?:[A-Za-z]:)?[^<>:,]+|<[^<>]+>):(?P<line>\d+):\d+")
NAMED = re.compile(r"(operator\W+|~?\w+)(?:<.*>)? '([^']*)'(?::'([^']*)')?")
COST = re.compile(r'"cost:(\w+)(?::(.*))?"$')
MEMBER = re.compile(r"MemberExpr .*(?:->|\.)(?:operator\W+|~?\w+) (0x\w+)")
FUNCTION = re.compile(r"DeclRefExpr .* (?:Function|CXXMethod) (0x\w+) '")

INTEGER = re.compile(
    r"(unsigned |signed )?(char|short|int|long|long long|__int64)$"
    r"|(std::)?size_t$|[ui](8|16|32|64)$|usize$|unsigned$")
CONTAINER = re.compile(
    r"std::(vector|span|basic_string|basic_string_view|string|string_view|"
    r"deque|list|(unordered_|flat_)?(multi)?(map|set)|initializer_list)\b")
FIXED = re.compile(r"\[\d+\]'|'(const )?std::array<")

Cost = collections.namedtuple("Cost", "word names")


class Function:
    def __init__(self, name, place, first, redeclares):
        self.name, self.place = name, place
        self.first, self.redeclares = first, redeclares
        self.parameters = []
        self.cost = None


class Node:
    __slots__ = ("kind", "children", "loops", "function", "record", "call",
                 "callee", "argument", "in_lambda")

    def __init__(self, kind):
        self.kind, self.children, self.loops = kind, 0, 0
        self.function = self.record = None
        self.call = self.callee = self.argument = None
        self.in_lambda = False


class Call:
    def __init__(self, caller, loops, place):
        self.caller, self.loops, self.place = caller, loops, place
        self.callee = None
        # the arguments whose size is part of their type
        self.fixed = set()


def spell(cost):
    word = cost.word.upper()
    return f"{word}_IN({', '.join(cost.names)})" if cost.names else word


def word_for(degree):
    for word, reach in DEGREE.items():
        if degree <= reach:
            return word.upper()
    return None


class Tree:
    """The functions, costs and calls of one `clang -ast-dump`."""

    def __init__(self):
        self.functions, self.first = {}, {}
        self.calls, self.written = [], []
        self.aliases, self.sized = {}, set()

    def read(self, lines):
        stack = []
        file, line_number = "", 0
        for line in lines:
            start = NODE.match(line).end()
            text = line[start:]
            if not text or text.startswith("Dumping "):
                stack.clear()
                continue
            node = Node(text.split(" ", 1)[0])
            del stack[start // 2:]
            if stack:
                self.enter(node, stack[-1])
            stack.append(node)

            head = text.split("'", 1)[0]
            for place in PLACE.finditer(head):
                line_number = int(place["line"])
                if place["file"].strip() != "line":
                    file = place["file"].strip()
            self.visit(node, text, head, (file, line_number))

    def enter(self, node, parent):
        index = parent.children
        parent.children += 1
        node.function, node.record = parent.function, parent.record
        # a lambda's body counts as its function's own
        node.in_lambda = parent.in_lambda or parent.kind == "LambdaExpr"
        node.loops = parent.loops + (
            parent.kind in LOOPS and index >= LOOPS[parent.kind])
        if parent.kind in CALLS and index == 0:
            node.callee = parent.call
        elif parent.kind in CALLS:
            node.argument = (parent.call, index - 1)
        elif parent.kind in WRAPPERS and index == 0:
            node.callee, node.argument = parent.callee, parent.argument

    def visit(self, node, text, head, place):
        kind = node.kind
        if kind in FUNCTIONS and not node.in_lambda:
            self.declare(node, text, place)
        elif kind == "CXXRecordDecl":
            found = re.search(r"(?:class|struct) (\w+)", text)
            node.record = found[1] if found else None
        elif kind == "ParmVarDecl" and node.function and not node.in_lambda:
            last = head.split()[-1]
            named = re.fullmatch(r"[A-Za-z_]\w*", last) \
                and last not in ("used", "referenced", "implicit", "invalid")
            node.function.parameters.append(
                (last if named else None, re.findall(r"'([^']*)'", text)))
        elif kind == "AnnotateAttr" and node.function and not node.in_lambda:
            self.annotate(node.function, text)
        elif kind in ("TypeAliasDecl", "TypedefDecl"):
            found = re.search(r"(\w+) '([^']*)'(?::'([^']*)')?$", text)
            if found:
                self.aliases[found[1]] = found[3] or found[2]
        elif kind in CALLS:
            node.call = Call(node.function, node.loops, place)
        elif kind in ("MemberExpr", "DeclRefExpr"):
            self.refer(node, text, place)

    def declare(self, node, text, place):
        identity, previous = DECLARED.match(text).groups()
        found = NAMED.search(text)
        name = found[1] if found else "?"
        if node.record and name == "size":
            self.sized.add(node.record)
        if node.record:
            name = f"{node.record}::{name}"
        node.function = Function(
            name, place, self.first.get(previous, previous) or identity,
            previous is not None)
        node.loops = 0
        self.functions[identity] = node.function
        self.first[identity] = node.function.first

    def annotate(self, function, text):
        found = COST.search(text)
        if not found:
            return
        names = tuple(n.strip() for n in found[2].split(",")) \
            if found[2] else ()
        function.cost = Cost(found[1], names)
        if " Inherited " not in text:
            self.written.append(function)

    def refer(self, node, text, place):
        if node.argument and FIXED.search(text):
            call, index = node.argument
            call.fixed.add(index)
        pattern = MEMBER if node.kind == "MemberExpr" else FUNCTION
        found = pattern.match(text)
        if found and node.function:
            # named without a call: whoever takes it can call it
            call = node.callee or Call(node.function, node.loops, place)
            call.callee = found[1]
            self.calls.append(call)

    def cost_of(self, function):
        """(the declaration that carries the names, its cost)"""
        if function and function.cost is None:
            function = self.functions.get(function.first)
        return function, function.cost if function else None

    def has_size(self, kinds):
        """Whether a parameter's type says by itself what its n is."""
        for kind in kinds:
            for _ in range(8):
                kind = re.sub(r"\b(const|volatile|struct|class)\b|[&*]", "",
                              kind).strip()
                if INTEGER.match(kind) or CONTAINER.match(kind):
                    return True
                plain = re.sub(r"<.*", "", kind).rsplit("::", 1)[-1]
                if plain in self.sized:
                    return True
                if plain not in self.aliases or self.aliases[plain] == kind:
                    break
                kind = self.aliases[plain]
        return False


def misuse(tree, function):
    """Why this cost is written wrong, or None."""
    cost, parameters = function.cost, function.parameters
    word = cost.word.upper()
    if function.redeclares:
        return "write the cost on the first declaration, where a reader looks"
    if not cost.names:
        if len(parameters) != 1:
            return (f"{word} alone needs exactly one parameter, and this has "
                    f"{len(parameters)}: write {word}_IN(...)")
        if not tree.has_size(parameters[0][1]):
            return (f"`{parameters[0][0]}` has no size, so {word} alone does "
                    f"not say what grows: write {word}_IN(...)")
        return None
    if len(cost.names) not in (1, max(1, DEGREE[cost.word])):
        return (f"{spell(cost)} names {len(cost.names)}: name one, or "
                f"{DEGREE[cost.word]}")
    if len(parameters) == 1 and set(cost.names) == {parameters[0][0]} \
            and tree.has_size(parameters[0][1]):
        return f"`{cost.names[0]}` is the only parameter: write {word}"
    return None


def degree_of(call, callee, cost):
    """The powers of n a call adds; an argument of fixed size adds none."""
    parameters = [name for name, _ in callee.parameters]
    names = cost.names or tuple(parameters[:1])
    grows = [name for name in names
             if name not in parameters
             or parameters.index(name) not in call.fixed]
    return DEGREE[cost.word] * len(grows) / max(1, len(names))


def relative(path):
    path = path.replace("\\", "/")
    root = ROOT.as_posix() + "/"
    return path[len(root):] if path.lower().startswith(root.lower()) else path


def findings(tree, judged):
    """[(path, line, what is wrong)]"""
    found = set()
    for function in tree.written:
        why = misuse(tree, function)
        if why:
            path, line = function.place
            found.add((relative(path), line, f"{function.name}: {why}"))
    for call in tree.calls:
        callee, cost = tree.cost_of(tree.functions.get(call.callee))
        path = relative(call.place[0])
        if cost is None or not judged(path):
            continue
        degree = degree_of(call, callee, cost)
        if degree == 0:
            continue
        reach = degree + call.loops
        _, own = tree.cost_of(call.caller)
        if own is None and call.loops == 0:
            continue
        if own is not None and reach <= DEGREE[own.word]:
            continue
        says = f"says {spell(own)}" if own else "has no written cost"
        loops = f" inside {call.loops} loop{'s' * (call.loops > 1)}" \
            if call.loops else ""
        word = word_for(reach)
        needs = f"that is {word}" if word else "no word reaches that"
        caller = tree.functions.get(call.caller.first, call.caller)
        found.add((path, call.place[1],
                   f"{caller.name} {says}, but calls {callee.name} "
                   f"({spell(cost)}){loops}: {needs}"))
    return sorted(found)


def is_judged(path):
    return bool(JUDGED.match(path)) and not NOT_JUDGED.search("/" + path)


def sources():
    """The Debug compile commands of judged sources that see Cost.hpp."""
    commands = json.loads(
        (BUILD / "compile_commands.json").read_text(encoding="utf-8"))
    cache = (BUILD / "CMakeCache.txt").read_text(encoding="utf-8")
    ninja = re.search(r"^CMAKE_MAKE_PROGRAM:\w+=(.*)$", cache, re.M)[1]
    listed = subprocess.run(
        [ninja, "-C", str(BUILD), "-f", "build-Debug.ninja", "-t", "deps"],
        capture_output=True, encoding="utf-8", errors="replace", check=True,
    ).stdout
    sees = {}
    for block in listed.split("\n\n"):
        output, _, inputs = block.strip().partition(": #deps")
        sees[output.replace("\\", "/")] = "Core/Public/Cost.hpp" in \
            inputs.replace("\\", "/")
    picked, unbuilt = [], []
    for command in commands:
        path = relative(command["file"])
        output = command["output"].replace("\\", "/")
        if "/Debug/" not in output or not is_judged(path):
            continue
        output = output.removeprefix(BUILD.as_posix() + "/")
        if output not in sees:
            unbuilt.append(path)
        elif sees[output]:
            picked.append((path, command["command"], command["directory"]))
    return picked, unbuilt


def dump_command(command):
    head, compiles, tail = command.rpartition(" -c ")
    if not compiles:
        raise ValueError(f"no -c in: {command}")
    return (f"{head} -fsyntax-only -Xclang -ast-dump "
            f"-Xclang -ast-dump-filter=Crowy {tail}")


def check(source, judged=None):
    path, command, folder = source
    done = subprocess.run(
        dump_command(command), cwd=folder, shell=os.name != "nt",
        capture_output=True, encoding="utf-8", errors="replace",
    )
    if done.returncode != 0:
        return path, 0, [(path, 0, "does not compile: "
                          + done.stderr.strip()[:400])]
    tree = Tree()
    tree.read(done.stdout.splitlines())
    return path, len(tree.written), findings(tree, judged or is_judged)


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    picked, unbuilt = sources()
    problems = {(path, 0, "is not built: build Debug first")
                for path in unbuilt}
    costs = 0
    workers = max(1, (os.cpu_count() or 2) // 2)
    with concurrent.futures.ProcessPoolExecutor(workers) as pool:
        for _, written, found in pool.map(check, picked):
            costs = max(costs, written)
            problems.update(found)
    for path, line, what in sorted(problems):
        print(f"{path}:{line}: {what}")
    if picked and not costs:
        print("no written cost was read from any source: the reader is broken")
        return 1
    print(f"{len(picked)} sources read, {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
