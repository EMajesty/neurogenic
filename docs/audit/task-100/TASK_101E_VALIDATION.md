# Task 101E validation

## Baseline and corrections

Starting revision: `2fde5bdb3548f82311edde870c034898931e314e`.

Native-effect project conversion now builds and validates a complete copied
candidate before adoption. Capacity, identity, routing or conversion failure
cannot partially append devices and clear the legacy rack. Chain bypass and
instance enabled state are retained on the compatibility rack when their
independent authored semantics cannot be represented by one device bypass bit.
Mixed compatibility playback retains the actual Task 101C3 generic-before-
legacy order; the contrary Task 101D prose is corrected without changing audio.

Prepared graph activation now transfers compatible processor ownership with a
bounded `unique_ptr` swap. The callback neither copies mutable DSP storage nor
destroys resources. Exact uninterrupted-reference fixtures cover Stereo Delay
feedback tails and sustained subtractive-synth voices.

## Synth evidence

`synth.subtractive.v1` has a functional common factory and 12 stable parameter
descriptors. The lifecycle suite compares exact stereo PCM against the unchanged
legacy synth for Sine, Triangle, Saw and Pulse, including note-on at frame 4 and
note-off at frame 47. An ordinary scheduler fixture proves canonical timeline
events select the prepared instance without legacy double rendering.

Old independent synth instances migrate to stable graph state and dependent
automation, macro and modulation identities. Capacity-limited, shared-instance
and voice-scoped-modulation projects retain the complete legacy path. This is a
compatibility decision, not a claim that those configurations migrated.

## Validation

- `cmake --build build/dev -j2 && ctest --test-dir build/dev
  --output-on-failure`: **55/55 passed** (5.73 s).
- `cmake --preset sanitize && cmake --build --preset sanitize -j2 &&
  ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build/sanitize
  --output-on-failure`: **55/55 passed** (31.18 s). ASan and UBSan were
  enabled; LeakSanitizer alone is disabled because the managed ptrace runner
  cannot start it.
- Focused pinned-dependency ThreadSanitizer build and CTest for prepared
  transactions plus device lifecycle: **2/2 passed** (1.92 s), with no TSan
  diagnostic.
- Separate Slint build/CTest: **58/58 passed** (13.12 s), including generated
  callbacks and software rendering at both supported resolutions.
- Production build/CTest: **58/58 passed** (7.14 s).
- Installed production tree with `LD_LIBRARY_PATH` removed: headless device
  enumeration and the production V2 protocol simulator passed. The simulator
  negotiated the exact 1.3 baseline; dedicated 1.4 production codec tests are
  included in the 58-test production matrix.

The production integrated benchmark reports **499,643 ns peak callback**, zero
deadline overruns, zero MIDI drops and zero recording overflow. The comparable
`generic_native_fx_8_tracks_2_each` case is **51,859 ns/256-frame block**,
**102.843x realtime**, and **53,112,832 resident bytes** (Task 101D: 50,249 ns,
106.138x, 53,641,216 bytes; +3.2% time and -1.0% memory, subject to host load).
Slint medians are **72,796 ns idle**, **281,386 ns full** and **95,749 ns
incremental** (Task 101D: 69,710 / 267,510 / 87,493 ns; +4.4%, +5.2%, +9.4%).

`timeout 60 nix build path:. --no-link -L`, the equivalent `#kms` build and
`timeout 60 nix flake check path:. -L` were each attempted. Sandbox invocation
was denied access to the daemon; approved daemon invocations connected but
produced no evaluation/build log before the bounded timeout and terminated.
Consequently default/KMS packages, flake checks and the flake-owned AArch64
cross-build are **INCOMPLETE**, not passing. A CMake-installed production tree
was validated, but no Nix-installed closure was available. Physical audio,
MIDI, controller, display and appliance acceptance is **NOT RUN**.

The shared event capacity remains 256 per prepared block and the authored graph
limit remains 16 devices. Overflow uses existing explicit dropped-command
diagnostics; this task did not increase either bound. Capacity parity is
preserved through compatibility retention: projects exceeding generic graph
admission are not partially migrated.
