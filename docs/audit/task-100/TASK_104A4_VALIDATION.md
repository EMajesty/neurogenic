# Task 104A4 validation

## Implemented corrections

- `cloud-*-stereo-width` again has an audible, independent role. The kernel
  performs bounded mid/side width before a separate per-grain stereo balance
  driven by `cloud-*-pan-variation`. An anti-phase fixture proves neutral
  stereo preservation and width-zero mono compatibility.
- The instrument low-pass is a prewarped topology-preserving-transform state
  variable filter. It no longer clamps the integration coefficient at 0.99,
  which had made the top half of the 20 Hz–20 kHz descriptor ineffective.
- Release slope is captured from the actual level at note-off. Sustain edits
  are smoothed, and generation-owned grains cannot attach to a reused voice.
- Existing pitch-mode identities remain stable. Two appended scale descriptors
  select major, natural minor or pentatonic; old state defaults to major.
- Host-tempo density scheduling re-arms its fractional phase and synchronized
  traversal re-locks its normalized runtime cursor on start, restart, seek/loop
  discontinuity and mode changes. The contract is block-start integer musical-
  tick resolution, not an independent BPM clock.

## Musician-facing asset workflow

The generated Sound page now has a reusable `Sources` view. It derives slots
from `DeviceDescriptor::asset_requirements`, lists loaded project sample slots,
and calls `device.asset-assign.v1`/`device.asset-clear.v1`. The adapter
regression assigns and clears Cloud B through acknowledged prepared-graph
transactions. Existing action-level workflows continue to prove independent A
and B binding, persistence, missing assets and immutable versions.

The picker does not create another sample library and never copies PCM into UI
state. Physical-controller focus traversal for this new view still needs owner
hardware acceptance.

## Audio and listening evidence

`audio.granular-musical` runs 43 production operations with eight PCM assertions
under irregular callback partitions. It covers finite stereo output, neutral
width, width-zero mono compatibility, filtered output and release retirement.
Focused kernel and production-processor tests retain shared admission, source
version, voice generation and transport checks.

The versioned workflow operation `audio.export` writes a deliberately named
successful capture without enabling arbitrary paths. Eight generated-source
listening renders are produced by:

```sh
tools/render-granular-listening-fixtures.sh \
  ./build/dev/neurogenic-scenario-runner OUTPUT_DIRECTORY
```

No WAV files are committed. Subjective listening remains owner acceptance.

## Acceptance boundary

Essential production processing and generic asset selection are software
accepted. Full Task 104A presentation acceptance is not claimed because a
bounded audio-thread-to-control-thread waveform/traversal/activity snapshot has
not been added. Portable presets cannot yet carry reviewed asset requirements;
the listening workflow is the reproducible substitute. Broader audible
automation, macro and lock combinations and physical G10 listening also remain
open.

## Validation results

The local 48 kHz production benchmark sampled zero deadline overruns. At the
representative 128-frame dual-cloud setting, median/p95/peak were
273/293/459 us for 64 linear grains, 325/339/420 us for 64 cubic grains,
502/524/568 us for 128 linear grains, and 612/635/694 us for 128 cubic grains.
At 256 grains they were 963/970/972 us linear and 1,182/1,242/1,469 us cubic.
The comparable Task 104A3 medians were 290, 326, 507, 610, 954 and 1,168 us;
these small changes are within short-run host/load variation. Desktop figures
are not G10 or N150 guarantees.

Validation on the final source tree before commit:

- dependency-enabled development build and CTest: **69/69 passed**;
- independent ASan/UBSan CTest: **69/69 passed** with leak detection disabled
  for the managed ptrace environment;
- focused TSan transaction/lifecycle/granular set: **4/4 passed**;
- production/Slint build and CTest: **73/73 passed**, including both rendered
  resolutions;
- clean-environment production headless device enumeration: **passed**;
- eight listening renders: **passed**, 47 operations;
- the latest observed baseline GitHub Actions run for
  `44ae1d751aa1177964be322a8d42567837c59c84`: **passed**. A post-push run must
  complete before the delivered revision can be called CI-green.

The managed Nix daemon accepted both commands but emitted no progress before
the bounded diagnostics expired: `nix build path:. --no-link` after 180 seconds
and `nix flake check path:. --no-build` after 60 seconds. Consequently the Nix
package, KMS closure and native AArch64 flake checks are **not completed** for
this revision; CI remains their authoritative follow-up.

Physical appliance acceptance is **NOT RUN**.
