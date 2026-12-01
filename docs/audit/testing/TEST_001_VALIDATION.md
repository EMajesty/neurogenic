# TEST-001 validation

## Implemented

- Test-only reusable application fixture with isolated services and roots.
- Exact frame/duration/tick/beat/bar advancement with fractional carry.
- Configurable irregular callback partitions and actual stereo PCM capture.
- Bounded command, worker, project and callback synchronization diagnostics.
- Production `ControllerSession` semantic input boundary.
- Named/grouped/seeded scenario runner, list/run CLI and versioned JSON results.
- Compact versioned failure artifacts and optional WAV foundation.
- Six commit scenarios: empty lifecycle, sample playback, sequencer timing,
  controller navigation, undo/redo persistence and granular missing-asset smoke.

## Source audit

The previous workflow suite contained private `Context`, `TempDirectory`, WAV
writer, audio pump and open-project synchronization code. Timing tests repeated
engine/application construction and partition render loops. Controller and
navigation tests repeated session construction and input sequencing. Lifecycle,
persistence and appliance tests each provide useful focused assertions but no
shared scenario ownership. TEST-001 extracts the common production-path layer;
it does not remove historical coverage.

## Evidence

- Commit scenario group: 6/6 passed with seed 104001.
- Sequencer scenario: 48,000 frames for two beats at 120 BPM; regular 64-frame
  and irregular 31/127/5/89 partitions produced equal PCM at 1e-6 tolerance.
- Sample scenario: generated WAV imported and activated through application and
  sample authorities; live action produced finite non-silent engine PCM.
- Controller scenario: actual session page/SHIFT/pad ordering retained silence
  for the selection gesture.
- Persistence scenario: track create/undo/redo/save and fresh-service reopen.
- Granular scenario: acknowledged assignment, finite missing-asset silence and
  PANIC. Audible assets are blocked by the missing generic asset-binding action.

## Validation matrix

- Development build/CTest: **61/61 passed**, 10.19 s.
- Commit scenario group: **6/6 passed**, 0.16 s; successful runs emitted no
  failure artifacts (compact failure JSON is produced only on failure).
- ASan/UBSan build/CTest (`detect_leaks=0`): **61/61 passed**, 41.49 s.
- Separate Slint build/CTest: **65/65 passed**, 22.43 s, including rendered
  component tests and both reference resolutions.
- Production build/CTest: **65/65 passed**, 11.40 s.
- Focused TSan: **NOT RUN**; no configured TSan preset is present. The only
  harness thread is the existing bounded project-open callback pump.
- Local `nix flake check path:. --no-write-lock-file`: **INCOMPLETE**, bounded
  at 60 seconds with no diagnostic output (the recurring managed-environment
  stall). Installed package, KMS and AArch64: **NOT RUN on this final
  candidate**. Run 145 for the preceding Task 104A2 revision remained in
  progress when inspected; no success claim is made for it or this revision.
- Physical hardware, controller protocol transport and MIDI transport:
  **NOT RUN / outside TEST-001**.

No production callback or DSP code changed, so production audio performance is
unchanged by construction; the harness is linked only into test executables.
