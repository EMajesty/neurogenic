# Task 101D validation

## Baseline and implementation

Starting revision: `c10823539723d52f9679ddc31a83f14c11d78ef1`.

Gain, Low-pass Filter, Saturation and Stereo Delay are registered source
factories using the common lifecycle and stable descriptor/state model. The
legacy DSP equations remain the reference oracle. Generic routing now has
explicit track, group, auxiliary and master identities and invokes prepared
devices at the mixer’s existing processing points.

Old project chains with one owner per instance migrate deterministically to the
generic graph. Stable destinations in timeline events, arrangement automation,
macros and modulation routes migrate with the instance and parameter identity.
Ambiguous shared legacy instances remain on the compatibility rack.

## Deterministic evidence

- `neurogenic_device_lifecycle_tests` compares factory PCM against
  `NativeEffectRack` for all four effects, stereo input, non-default parameters,
  outer wet/dry and variable callback sizes. The comparison tolerance is
  `1e-6`, appropriate because both paths retain the same single-precision
  operation order.
- The same suite proves stable processing for track, group, auxiliary and
  master routing identities.
- `neurogenic_tests` covers old-project conversion, stable parameter/wet state,
  master and group scope migration, and retained routing Scene data.
- `neurogenic_device_registry_tests` proves the production descriptors expose
  functional factories and a common wet parameter.

## Explicit partial gates

Runtime transfer between prepared graphs is not yet safe: structural edits
construct new processors and can reset an unrelated delay tail. The legacy
runtime remains for multi-chain shared instances, routing Scene snapshots and
legacy FX presets. Those paths are not described as migrated or removed.

## Final validation matrix

- `cmake --build --preset dev -j2 && ctest --test-dir build/dev
  --output-on-failure`: **55/55 passed** (8.56 s).
- `cmake --build --preset sanitize -j2 && ASAN_OPTIONS=detect_leaks=0 ctest
  --test-dir build/sanitize --output-on-failure`: **55/55 passed** (34.91 s).
  An unmodified run cannot start LeakSanitizer in this managed ptrace runner;
  ASan and UBSan remain enabled, while leak detection is the explicitly disabled
  check.
- `cmake --preset slint && cmake --build --preset slint -j2 && ctest
  --test-dir build/slint --output-on-failure`: **58/58 passed** (9.72 s),
  including generated software-rendered 1920x1200 and 1024x600 fixtures.
- `cmake --preset production && cmake --build --preset production -j2 && ctest
  --test-dir build/production --output-on-failure`: **58/58 passed** (6.85 s).
  Ninja recovered a pre-existing truncated production build log before the clean
  candidate rebuilt successfully.

Production benchmarks on the Ryzen 7 7800X3D host report a bounded
`generic_native_fx_8_tracks_2_each` workload of **50,249 ns/256-frame block**,
**106.138x realtime**, and **53,641,216 resident bytes**. The Slint publication
medians were **69,710 ns idle**, **267,510 ns full**, and **87,493 ns
incremental**. Against Task 101C3's samples (67,907 / 271,046 / 86,722 ns),
these are +2.7%, -1.3%, and +0.9%; host/load variation applies.

`timeout 60 nix build path:. --no-link -L` was attempted first in the sandbox
(daemon socket denied) and then with approved daemon access. `nix store ping
--store daemon` reports Nix 2.34.9 and a responsive untrusted daemon, but the
build produced no log and hit the bounded 60-second timeout (exit 124). The KMS
package, flake check, focused ThreadSanitizer, renderer-independent AArch64 and
installed-runtime checks are therefore **NOT RUN**, not passing. Physical audio,
MIDI, controller, display and appliance acceptance remain **NOT RUN**.
