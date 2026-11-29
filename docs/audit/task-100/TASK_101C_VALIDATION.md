# Task 101C validation

Date: 2026-11-29. Baseline: `97d534016bc984a60c4239791ea4f853f63ee007`.

## Evidence

- Rich validated descriptors and deterministic eight-control pages.
- NDS2 identity-owned parameter state with NDS1 compatibility.
- Duplicate instance, category, port and parameter validation before admission.
- Active graph capture rejection; quiescent capture uses host-owned values.
- Bypassed effects consume parameter events while returning dry audio.
- Graph generations reject stale events after replacement.
- Ordinary timeline notes drive two independent generic tracks through the
  mixer. The deterministic acceptance mix is `0.300000` per channel.
- Tests cover log/bipolar/discrete mapping, capability rejection,
  modulation/base separation, failed admission and descriptor reordering.

## Development validation

`cmake --build --preset dev -j2`: PASS after removing a corrupted Ninja
dependency database left by an earlier overlapping build.

`ctest --test-dir build/dev --output-on-failure`: PASS, 55/55, 0 failed,
0 skipped, 5.38 seconds.

`cmake --preset slint && cmake --build --preset slint -j2`: PASS. The first
58-test run had two load-related CTest timeouts; both executables passed when
rerun (2/2). Generated rendering passed at 1920x1200 and 1024x600.

`cmake --preset production && cmake --build --preset production -j2 && ctest
--test-dir build/production --output-on-failure`: PASS, 58/58.

ASan/UBSan built successfully. With `ASAN_OPTIONS=detect_leaks=0`, 54/55 tests
passed; the monolithic `neurogenic_tests` exhausted its instrumented stack.
The four device-focused tests passed 4/4 with no sanitizer diagnostic.
LeakSanitizer cannot operate under the managed ptrace environment. Increasing
the stack to unlimited makes ASan shadow placement fail, so it is not reported
as a pass. Focused TSan was not available in the configured presets.

`nix build path:. --no-link`, `nix build path:.#kms --no-link`, and `nix flake
check path:.`: PASS with escalated daemon access. The attempted temporary
installed-result link was not produced by this managed Nix invocation, so the
final installed-runtime smoke is NOT RUN. Flake checks retain the existing
renderer-independent AArch64 build; AArch64 execution is NOT RUN.

Production audio benchmark: integrated scenario peak callback 415617 ns, zero
deadline overruns, and budget PASS. Slint benchmark: idle median 56706 ns, full
publication median 247603 ns, incremental median 71704 ns. These results are
not directly comparable to Task 101B because that report used a different
host/load sample.

Physical audio, MIDI, controller and display validation is NOT RUN.

## Remaining work

Generic scheduling, mixing and parameter interaction are functional, but the
existing production devices still use legacy state and dedicated presentation.
Generic project graph persistence, complete generated Slint browsing, RGB
projection and all legacy automation/macro adapters are not claimed complete.
Task 101D should migrate native effects, remove their four-parameter persistence
limit, and complete ordinary automation, locks, macros, Slint and controller
acceptance before legacy effect dispatch is removed.
