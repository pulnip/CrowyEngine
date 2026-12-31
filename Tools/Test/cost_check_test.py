"""Holds Tools/cost_check.py to its own rules, on code clang compiles here.

Usage (after a Debug configure): python Tools/Test/cost_check_test.py
"""

import json
import re
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import cost_check

# `// bad: <text>` marks a line that is found, with <text> in what is said;
# every other line must not be.
CODE = r"""
#include <algorithm>
#include <array>
#include <span>
#include <string_view>
#include <vector>

#include "Cost.hpp"

namespace Crowy
{
    using Names = std::vector<int>;
    struct Item {
        int count = 0;
    };
    struct Items {
        int size() const;
    };

    // ---- how a cost is written
    int byView(std::span<const int> values) LINEAR;
    int byAlias(const Names& names) LINEAR;
    int byCount(unsigned count) LINEAR;
    int byText(std::string_view text) QUADRATIC;
    int byOwnSize(const Items& items) LINEAR;
    int byItem(const Item& item) LINEAR; // bad: `item` has no size
    int byNothing() LINEAR; // bad: has 0
    int byTwo(const Names& a, const Names& b) LINEAR; // bad: has 2
    int byOneOfTwo(const Names& a, int seed) LINEAR_IN(a);
    int byOnly(const Names& names) LINEAR_IN(names); // bad: write LINEAR
    int threeNames(const Names& a, int b, int c) QUADRATIC_IN(a, b, c); // bad: names 3
    int late(const Names& names);
    int late(const Names& names) LINEAR { return names[0]; } // bad: first declaration
    template<typename T>
    int byTemplate(const std::vector<T>& values) LINEAR { return 0; }

    // ---- what a call adds
    int once(const Names& names) { return byAlias(names); }
    int inLoop(const Names& names) {
        int sum = 0;
        for(int name: names)
            sum += name + byAlias(names); // bad: that is QUADRATIC
        return sum;
    }
    int inFor(const Names& names) {
        int sum = 0;
        for(int i = byAlias(names); i < 9; ++i)
            sum += i;
        for(int i = 0; i < byAlias(names); ++i) // bad: that is QUADRATIC
            sum += i;
        while(sum < byAlias(names)) // bad: that is QUADRATIC
            ++sum;
        return sum;
    }
    const Names& pick(const Names& names) LINEAR;
    int inHeadOfLoop(const Names& names) {
        int sum = 0;
        for(int name: pick(names))
            sum += name;
        return sum;
    }
    int inLambda(const Names& names) {
        const auto each = [&] {
            int sum = 0;
            for(int name: names)
                sum += name + byAlias(names); // bad: that is QUADRATIC
            return sum;
        };
        return each();
    }
    int handedOn(const Names& names, std::vector<Names>& all) {
        for(auto& one: all)
            std::ranges::for_each(all, byAlias); // bad: that is QUADRATIC
        return 0;
    }
    int tooDeep(const std::vector<Names>& all) {
        int sum = 0;
        for(const auto& a: all)
            for(const auto& b: all)
                sum += byText("text") + byAlias(b); // bad: no word reaches that
        return sum;
    }

    // ---- a caller that says its cost
    int saysEnough(const Names& names) QUADRATIC;
    int saysEnough(const Names& names) {
        int sum = 0;
        for(int name: names)
            sum += name + byAlias(names);
        return sum;
    }
    int saysLess(std::string_view text) LINEAR;
    int saysLess(std::string_view text) {
        return byText(text); // bad: saysLess says LINEAR, but calls byText (QUADRATIC)
    }

    // ---- members, and arguments that cannot grow
    class Table {
    private:
        std::vector<Item*> items;

    public:
        int Find(const Item& item) const LINEAR_IN(items);
        int Mark(int seed, std::span<Item* const> touches)
            QUADRATIC_IN(touches, items);
        int Sum(int seed, std::span<Item* const> touches) LINEAR_IN(touches);
        template<typename T>
        int Each(const T& seed, std::span<Item* const> touches)
            QUADRATIC_IN(touches, items) {
            return Mark(static_cast<int>(seed), touches);
        }
        int Run(std::span<Item* const> touches);
    };
    int Table::Run(std::span<Item* const> touches) {
        Item* const two[] = {items[0], items[1]};
        const std::array<Item*, 2> pair{items[0], items[1]};
        int sum = 0;
        for(auto* item: items) {
            sum += Sum(1, two);
            sum += Sum(1, pair);
            sum += Sum(1, touches); // bad: that is QUADRATIC
            sum += Mark(1, two); // bad: Table::Mark (QUADRATIC_IN(touches, items)) inside 1 loop: that is QUADRATIC
            sum += Each(1.0f, touches); // bad: that is CUBIC
            sum += Find(*item); // bad: that is QUADRATIC
        }
        return sum;
    }
}
"""


def core_command(source):
    """A Core source's compile command, turned to `source`."""
    commands = json.loads(
        (cost_check.BUILD / "compile_commands.json").read_text("utf-8"))
    for command in commands:
        path = command["file"].replace("\\", "/")
        if "/Engine/Core/Private/" in path \
                and "Debug" in command.get("output", ""):
            options, _, _ = command["command"].rpartition(" -c ")
            return f"{options} -c {source}", command["directory"]
    raise AssertionError("no Core source in build/compile_commands.json")


class Costs(unittest.TestCase):
    def test_every_marked_line_and_no_other_is_found(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder).resolve() / "costs.cpp"
            source.write_text(CODE, encoding="utf-8")
            command, directory = core_command(source)
            _, written, found = cost_check.check(
                (str(source), command, directory), lambda path: True)
        self.assertGreater(written, 0, found)

        marked = {}
        for number, line in enumerate(CODE.splitlines(), 1):
            mark = re.search(r"// bad: (.*)", line)
            if mark:
                marked[number] = mark[1]
        said = {}
        for _, line, what in found:
            said.setdefault(line, []).append(what)
        self.assertEqual(sorted(said), sorted(marked), said)
        for line, text in marked.items():
            with self.subTest(line=line):
                self.assertTrue(any(text in what for what in said[line]),
                                said[line])


class Sources(unittest.TestCase):
    def test_tests_and_samples_are_not_judged(self):
        judged = {
            "Engine/Effects/Private/FieldPass.cpp": True,
            "Engine/Effects/Public/FieldPass.hpp": True,
            "Runtime/Game/Main.cpp": True,
            "Engine/Effects/Test/FieldTest.cpp": False,
            "Engine/Effects/Check/FieldCheck.cpp": False,
            "Engine/Physics/Sample/Puzzle/PuzzleSession.cpp": False,
            "build/_deps/jolt/Public/Jolt.hpp": False,
        }
        for path, expected in judged.items():
            with self.subTest(path):
                self.assertEqual(cost_check.is_judged(path), expected)


if __name__ == "__main__":
    unittest.main()
