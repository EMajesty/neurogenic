# Task 105C-R1 — CLAP graph integration and lifecycle corrections

## Scope

This revision incorporates the verified 105C implementation from PR #7
(`69a9288ff6c36f61ebe9f6e626934a6c2883cd91`, direct child of baseline
`32ec68734bd41dd0c756fd405382bcf998eca1c7`) and corrects two lifecycle review
findings. It does not begin 105D generic UI or persistence work.

## Corrections

- `PreparedDeviceGraph::prepare()` rejects replacement while its runtime is
  active, before allocating a candidate. The existing active runtime remains
  untouched; after callback deactivation, failed preparation remains
  transactional.
- CLAP processing ownership is claimed only by callback-side activation.
  `start_processing()` rejects calls from an unclaimed or different thread;
  wrong-thread stop remains a no-op, and callback retirement precedes control-
  thread deactivation and destruction.

## Deterministic coverage

The host fixtures cover CLAP discovery and scanner failure paths, trusted
preparation, parameter mapping, state capture/restore, instrument and effect
routing, sample-accurate note and parameter events, allocation-free process
blocks, host request bounds, wrong-thread lifecycle calls, graph integration,
active graph replacement, failed replacement rollback, and graph retirement.

## Validation status

- Development configure/build: **PASS** (`cmake --preset dev`,
  `cmake --build --preset dev --parallel 4`). Focused CLAP and lifecycle CTest:
  **2/2 PASS**.
- CLAP-disabled configure/build and full CTest: **PASS**, **73/73 tests**.
- ASan/UBSan configure and focused build: **PASS**. Focused lifecycle test:
  **PASS**. The CLAP sanitizer fixture requires
  `ASAN_OPTIONS=detect_leaks=0` because its existing test-local replacement
  allocator conflicts with LeakSanitizer and reports an existing
  alloc/dealloc mismatch in libstdc++ temporary-buffer cleanup.
- The initial dependency-enabled `build/dev` CTest run had **71/74 PASS**;
  the three frontend/controller tests below segfaulted in both the parallel
  run and serial reruns. A fresh candidate build reproduced from the exact
  same source and preset passed all three, so the initial failures were stale
  build-tree state, not a 105C-R1 source regression.
- `env -u LD_LIBRARY_PATH build/dev/neurogenic --headless --list-devices`:
  **PASS**; explicit Null audio and no physical MIDI endpoints.
- `nix build path:. --no-link --no-write-lock-file` and
  `nix flake check path:. --no-write-lock-file`: **NOT COMPLETED**; the
  workstation Nix daemon invocation produced no progress and was interrupted
  after the sandbox first denied daemon access.

Physical hardware, physical MIDI/audio device checks, and subjective listening
acceptance are **NOT RUN**.

## Regression isolation — 2026-12-08

Candidate source was kept on `task-105c-r1` at
`3cad2badd46319ae8ab2472a7d651dc1b8c27576`. The original PR tip was also
checked at `69a9288ff6c36f61ebe9f6e626934a6c2883cd91`; both are descendants of
`32ec68734bd41dd0c756fd405382bcf998eca1c7`.

The baseline worktree was created with:

```text
git worktree add --detach /tmp/neurogenic-105c-baseline 32ec68734bd41dd0c756fd405382bcf998eca1c7
cmake --preset dev
cmake --build --preset dev --parallel 4
```

Because network access was unavailable, the configure was completed with the
same pinned dependency source trees already present in the candidate build via
`FETCHCONTENT_SOURCE_DIR_MINIAUDIO`, `..._LUA`, `..._SOL2`, and
`..._LIBREMIDI`. The compiler was GCC 15.3.0 from the same Nix store, with
CLAP enabled and the same Debug/Ninja `dev` preset.

The successful baseline configure command was:

```text
cmake --preset dev -DFETCHCONTENT_SOURCE_DIR_MINIAUDIO=/home/emaj/git/neurogenic/build/dev/_deps/miniaudio-src -DFETCHCONTENT_SOURCE_DIR_LUA=/home/emaj/git/neurogenic/build/dev/_deps/lua-src -DFETCHCONTENT_SOURCE_DIR_SOL2=/home/emaj/git/neurogenic/build/dev/_deps/sol2-src -DFETCHCONTENT_SOURCE_DIR_LIBREMIDI=/home/emaj/git/neurogenic/build/dev/_deps/libremidi-src
```

Each baseline test was run separately with:

```text
ctest --test-dir build/dev --output-on-failure -R '^neurogenic_controller_mapping_authoring_tests$'
ctest --test-dir build/dev --output-on-failure -R '^neurogenic_interaction_navigation_tests$'
ctest --test-dir build/dev --output-on-failure -R '^neurogenic_slint_adapter_tests$'
```

All three baseline tests **PASSED** (`0.05s`, `0.07s`, and `0.60s`). The
original PR #7 worktree produced the same three passes, including five repeated
runs of the three-test set.

The candidate's existing `build/dev` produced three segmentation faults with
the same individual commands. A clean candidate isolation build was then
configured in `build/isolation` with the same Debug/Ninja/CLAP settings and
the same dependency-source overrides:

```text
cmake -S . -B build/isolation -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DNEUROGENIC_FETCH_DEPENDENCIES=ON -DNEUROGENIC_BUILD_TESTS=ON -DNEUROGENIC_ENABLE_CLAP=ON -DFETCHCONTENT_SOURCE_DIR_MINIAUDIO=/home/emaj/git/neurogenic/build/dev/_deps/miniaudio-src -DFETCHCONTENT_SOURCE_DIR_LUA=/home/emaj/git/neurogenic/build/dev/_deps/lua-src -DFETCHCONTENT_SOURCE_DIR_SOL2=/home/emaj/git/neurogenic/build/dev/_deps/sol2-src -DFETCHCONTENT_SOURCE_DIR_LIBREMIDI=/home/emaj/git/neurogenic/build/dev/_deps/libremidi-src
cmake --build build/isolation --target neurogenic_controller_mapping_authoring_tests neurogenic_interaction_navigation_tests neurogenic_slint_adapter_tests --parallel 4
ctest --test-dir build/isolation --output-on-failure -R '^neurogenic_controller_mapping_authoring_tests$'
ctest --test-dir build/isolation --output-on-failure -R '^neurogenic_interaction_navigation_tests$'
ctest --test-dir build/isolation --output-on-failure -R '^neurogenic_slint_adapter_tests$'
```

All three clean candidate tests **PASSED** (`0.05s`, `0.07s`, and `0.60s`).
This isolates the failures to the pre-existing `build/dev` environment or
stale artifacts; no source correction was required. GDB backtraces were not
available because workstation ptrace is denied (`Operation not permitted`),
and the clean-build comparison made a backtrace unnecessary. The lifecycle
review was also rechecked: active replacement rejection, callback ownership,
control-thread reclamation, graph retirement, and transactional failure tests
remain covered and passing.
