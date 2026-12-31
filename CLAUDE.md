# CrowyEngine

A C++23 engine: clang-cl on Windows, Homebrew LLVM on macOS, shaders in Slang,
D3D12 and Metal. The code shows its own conventions, and each script under
`Tools/` says in its header how it is used.

- Look in Core (`StringUtil.hpp`, `RangeUtil.hpp`, `LinearAlgebra.hpp`,
  `Geometry/`, ...) before writing a helper.
- Build only with `powershell -NoProfile -File Tools/build.ps1`
  (macOS: `Tools/build.sh`).
- Run a windowed executable with `Tools/smoke_run.ps1`, or with
  `CROWY_WINDOW_DISPLAY=1` set.
- While working, run only the test that failed or the module's own unit
  binary. Before a commit, run `python Tools/verify.py` once and quote its last
  line and tree. The whole ctest is for a merge to master.
- Ask before adding an executable, a ctest entry or a golden.

## Git

- Commit message: the subject alone, one short imperative clause,
  lowercase. A body only when the diff would look wrong without it, two
  lines at most. No test counts, no file lists.
