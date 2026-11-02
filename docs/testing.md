# Testing

What to run for a change is in `CLAUDE.md` (Verification). This file holds
the rules behind it: the kinds of test, when one is added, goldens,
baselines, Backlot, the other machine, and what a test has to prove.

## Kinds

A test has one ctest label, and the label says what it needs. Which labels
a change adds is the Verification table in `CLAUDE.md`.

| Label | Needs | Holds |
|---|---|---|
| `unit` | CPU only: no device, window or file outside the repo; a sleep only where elapsed time is the contract (a timer, a timeout) | contracts of functions, classes and RHI calls on the fakes; reference models and seeded fuzz |
| `gpu` | a device, no window | `*Check`: device results held against a CPU reference |
| `render` | a window | `*Spike`: one backend semantic pinned by its frame-60 golden |
| `app` | a window and content | a host starts, runs its frames and shuts down by itself, with no assert or debug-layer error |
| `scenario` | CPU, long simulations | sample content behaves: the puzzles solve, their pinned hashes hold |
| `content` | `../Backlot`, or `Content/Backlot` alone | the external set's scene file held to its own totals, known rows, instance and quad counts and lighting keys, skipped without it; the imported set against its source copy, which needs no checkout |

Outside ctest:
- An example whose declaration names no `TEST` is built only.
  `Tools/smoke_run.ps1 <exe>` runs one when you want to look at it.
- Tolerance-0 baselines (below), benchmarks (`Tools/bench_run.ps1`), and
  the editor scripts.

Words used here:
- **Smoke** run: one executable through `Tools/smoke_run`, the way its
  ctest entry runs it (any `gpu`, `render` or `app` entry; a spike's run
  also compares its golden).
- **Spike** means an experiment. One that is kept pins its answer as a
  `render` golden.
- **Check** means a component test on the device: `gpu`.
- **Golden** is a way to judge a test, not a kind of test.

## Adding a test

A test is added for a kind of defect, not for a function, a feature or a
round of work.

1. Name the wrong behavior it catches and why it can happen: a bug seen, a
   review finding, a backend difference. New code, coverage and a test
   count are not reasons.
2. Search the existing tests for that behavior first. If one would fail on
   the defect, add nothing; if one nearly would, extend it (a row, a
   parameter, a seed).
3. Take the cheapest kind that can see it, in this order:
   - an assert or `static_assert` in the code;
   - `unit`;
   - `gpu`;
   - `render`;
   - `app`.

   A new executable, ctest entry or golden needs the owner's yes and a
   one-line reason above its declaration.
4. Show it failing once against the defect; do not rerun that by hand.
5. A test that covers another deletes it in the same commit.

A fix adds no test when:
- an existing test failed on the defect;
- the check could only restate the fix (the same formula, its own setup);
- the change is look or tuning (a golden or pin is recorded once, when the
  owner accepts it);
- the finding is a name, a comment or style.

A design or task file may name the defects a round must guard. It does not
prescribe tests, counts or gates.

## Windowed runs and goldens

An executable whose declaration in its module's CMakeLists names
`TEST gpu`, `TEST render` or `TEST app` gets a ctest entry of its own name,
which runs it through `Tools/smoke_run.ps1` (macOS: `smoke_run.sh`).
- A windowed one gets `--exit-after-frame` and must exit by itself,
  shutdown included, within 60 s (`CROWY_SMOKE_TIMEOUT`).
- It runs 60 frames, or the `FRAMES` its declaration gives, or
  `CROWY_SMOKE_FRAMES`.
- A check gets no arguments and must also exit within 60 s.
- The run fails on a crash, a nonzero exit, a hang, or a D3D12 debug-layer
  error (the script sets `CROWY_D3D_DEBUG_BREAK=1`).
- Exit 77 is a skip: the program's content is missing. The skip is
  generic; a program may use it, and `smoke_run` reports it as skipped.

By hand, `Tools/smoke_run.ps1 <exe> [capture-path]` runs it the same way.
- A capture path writes one frame there as a BMP; without one,
  `CROWY_SMOKE_CAPTURE_DIR` collects `<exe>.bmp` per run.
- The frame is 60 unless `CROWY_SMOKE_CAPTURE_AT` names another, and the
  run lasts until it. A golden is compared only at frame 60.
- A `.bmp` capture becomes a PNG through `ImageCompareCheck` beside the
  executable; the BMP stays when that tool is not built.
- `CROWY_SMOKE_MUST_EXIT=1`, which a check's entry sets, passes no
  arguments.

A golden is a spike's frame-60 picture at
`Engine/*/Spike/Golden/<exe>.<dx12|metal>.png`.
- When one exists, every run captures frame 60 (the app's
  `--capture-frame`) and compares it. The capture goes to
  `%TEMP%\crowy-smoke\` by default, or to `CROWY_SMOKE_CAPTURE_DIR` when
  set.
- A run that exited has written its captures, and a golden with no frame
  captured fails.
- The comparison is `ImageCompareCheck` with `ImageTolerance`'s defaults:
  each channel within 2, no pixel failing.
- A difference writes a heat map beside the capture and prints the
  `Copy-Item` (or `cp`) that accepts the new picture. Accept only a change
  you meant; say why in the commit.
- Re-recording one backend's golden makes the other backend's stale:
  delete it and list the spike for the other machine (below), or that
  machine fails for a reason that is not a bug.

A sample's picture under `Engine/*/Sample/Golden/` is a baseline, not a
golden. ctest never compares it. It is the "before" of a tolerance-0
comparison, and the editor scripts' launch picture. It is re-recorded only
when the owner accepts a new look, once, not after every tweak.

## Tolerance-0 baselines

When a render change claims "the picture is unchanged" (a refactor, a new
pass that must be neutral), capture the affected samples and compare them
with their baseline, or with captures from before the change:
`ImageCompareCheck <a> <b> --tolerance 0`, into `captures/` (git-ignored).
This is a manual step for that claim, not part of every run.
`--ignore x,y,w,h` (pixels, repeatable) leaves a rectangle out of both
pictures, for the one corner a host draws and the baseline does not, as
`Tools/playground_edit` does for the Editor's port chip.

## Backlot

`CrowySampleBacklotSourceTest` (`content`) reads the sibling `../Backlot`
checkout in place: its scene file against the totals and known rows, and the
cuts. It is a gtest binary that ctest runs directly, not through `smoke_run`.
Without the checkout, or with its palette still a Git LFS pointer, it exits 77
before any test runs. Run it when the importer, the Backlot reader or Backlot
changes.

`ImportBacklot` writes `Content/Backlot`; run to a scratch folder
(`--out`), `diff -r` against `Content/Backlot` shows whether a change moved
the output. `CrowySampleBacklotContentTest` covers that copy without the
checkout.

## The editor

`Tools/playground_edit.ps1` (and `.sh`) drives Scene View editing: a
pick, the gizmo, then a fresh run held against the baseline at tolerance 0.
Given the `Editor` executable it opens Playground's scene file there, and holds
the fresh run (view and panel off) against `Game`'s picture of the file.

`Tools/editor_document.ps1` (and `.sh`) drives the `Editor`'s document on a
running loop (the verbs that change the session answer when a frame ran them,
so there is no `--hold`): open, save and save as against copies under the
out-dir, the dirty refusal and `discard`, a failed open and a failed save, a
session swap between a capture's request and its frame, the `console` target
and a `quit` refused while the document is dirty. Run it by hand when the
document, `SessionRequests` or `FrameHost::DrawSession` change.

`Tools/editor_play.ps1` (and `.sh`, with a scene file as its fourth argument:
Playground's by default, `Content/Backlot/Backlot.json` once) drives the
`Editor`'s Play: 120 frames and a stop leaving the scene byte for byte, the
document refusing a change while it plays, stop and play in any order, an open
that stops a Play, a Play held at its first frame against `Game`'s picture of
the file at tolerance 0, and a hundred `set_tab` in a hundred held frames
drawing two pictures in alternation. Run it by hand when Play, the tabs, the
viewport or `SceneViewEditor::DrawImage` change.

`Tools/editor_dock.ps1` (and `.sh`) runs the `Editor` on Backlot with
`--port-input --hold`, takes Explore to check that the viewport is the whole
window (the Editor starts in Panel), takes Panel, checks that the `view` rect
sits inside the window and is smaller than it, and captures the back buffer
and `SceneView` into the out-dir (the Inspector is only checked by eye). Run
it by hand when the dock, a panel or `UIRenderer` change.

`Tools/editor_modes.ps1` (and `.sh`, with a scene and the name of a mesh actor
as its fourth and fifth arguments: Playground's `metal-2-sphere` by default)
runs the `Editor` held with `--port-input`, starts in Panel and takes each
mode by `set_mode` and by the keys: `read_input` reports the mouse and
keyboard the mode wants. In Panel the image takes the mouse like a Scene
View: a click picks at the cursor, a handle grabs, drags past the image's edge
and lets go with the button, Esc cancels it, a click over a panel is the UI's,
the Game tab picks nothing, and the camera turns and flies only while the
right button is held (the press that starts the look picks nothing, Alt in it
does not peek). A motion turns and W flies the camera in Explore, a click
picks at the crosshair in Explore and at the cursor in Peek, Esc and the
`escape` verb cancel a held handle, open Panel keeping the selection, then
clear it and close Panel, Alt peeks and lets go, Ctrl+S and Cmd+S
(`push_input`'s `Gui`) save without flying the camera, and a key held across a
change flies nothing until it is let go. The back buffer in each mode stays in
the out-dir to be looked at: the crosshair's name tag, the Peek card, the dock
with a click's pick. Run it by hand when the modes, the reserved keys or
`SceneViewEditor`'s input calls change.

## The input

`Tools/input_checks.ps1` (and `.sh`) runs Playground held with
`--port-input` and checks the input layer through `push_input` and
`read_input`, a counted step at a time: the look, the panel's hold on the
mouse, the wheel, the UI's hold on the keyboard and the Scene View's image.
Run it by hand when Platform input or the OS event path changes.
- It needs no hand on the mouse: the run hears no device and its window
  never takes the focus.
- What only a device shows stays a hand check: the OS cursor hiding and
  coming back, raw input, a real change of focus.

## The other machine

Work is built and verified on one machine first; the other backend and the
other platform's scripts are written blind there.
- Whatever only the other machine can verify (a blind backend path, its
  goldens, its scripts, a platform-dependent number) goes into a short list
  file at the repo root.
- An item is added when an increment changes it, and it is measured, never
  predicted.
- The list says what to run and what passing looks like.
- The person on that machine marks each line with the date and the result,
  and a failure becomes a task.

## What a test must prove

- A behavior the code could get wrong. A test that restates its own setup
  (asserts the loop bound it wrote, the table it just filled, a default it
  just set) proves nothing; delete it.
- A pinned number that came from running the code, not from reasoning
  (a hash, a tick count, a pixel count), says so in its name or a one-line
  comment, and is recorded by the tool that checks it, never typed by hand.
- Determinism pins stay apart from semantic tests, so a platform that
  drifts reads as drift, not as a broken mechanism.
- A fix for a bug class seen before adds the guard (a helper, a table, a
  test over every case) rather than one more point test.
- A headless check compares GPU results with a CPU reference and exits
  nonzero on a mismatch; printing the mismatch and returning 0 is a bug.
