# Live granular capture

Tasks 104C/104C2 deliver the reusable capture/retention foundation and its
ordinary application authoring path. Direct mutable-history playback and a
polished waveform editor remain future work.

## Implemented contract

`granular::RollingCapture` extends `StereoHistory` rather than introducing a
second ring implementation. A prepared instance owns one continuously written
stereo history, monotonic absolute addressing and capture generation, two
logical retained slots, four preallocated stereo materialization banks, and a
bounded revisioned diagnostic snapshot.

The engine can feed a capture from a stable track post-fader identity, group
post-fader identity, auxiliary return, master pre-effects, or master
post-effects tap. Capture observes those mixer outputs and does not alter their
ordinary route. Physical input is not wired in this milestone.

Retention is a control-to-audio transaction. The control thread validates a
slot, recent-frame range and stable nonzero region identity. The callback then
copies at most 4096 frames per invocation (hard ceiling 16384) into a prepared
bank. It publishes only after the complete range is copied. If the source
generation changes or the writer overtakes the requested range, the request
expires locally. Cancellation is bounded.

Published regions are `shared_ptr<const Sample>` versions. Replacing a slot
uses another bank; consumers of the old version retain valid PCM until release.
Shared-owner destruction and bank allocation never occur in the callback.
Rolling reset advances the capture generation without reusing addresses.

## Freeze distinctions

Three operations remain separate: disabling `RollingCapture` pauses new
history writes; retaining a region creates an immutable version while capture
may continue; granular traversal freeze remains a processor parameter. No
transient history or retained PCM is serialized implicitly.

## Resource limits

The current target is an eight-second rolling history and up to an eight-second
region. At 48 kHz stereo float, each bank costs 3,072,000 bytes. Four banks plus
history reserve 15,360,000 bytes per maximum-size capture instance. Requests
larger than the prepared bound are rejected. Two slots can be current; old
versions may occupy the remaining banks until consumers release them.

## Production authoring slice (Task 104C2)

`ApplicationService` owns capture and exposes acknowledged actions for source
selection, enable/disable, exact or recent retention, cancellation, clearing,
Cloud A/B binding and explicit library commit. Acceptance is distinct from the
pending, completed, canceled, expired and rejected snapshot states.

The Sound Sources view exposes physical input, track/group post-fader,
auxiliary return and master pre/post-effects taps. Selection activates at a
callback boundary and advances capture generation. Beat/bar shortcuts use the
current tempo and are duration conveniences, not exact historical boundaries.

Retained bindings are volatile and project save rejects them with a diagnostic.
Explicit commit publishes through `SampleManager` on the control thread;
rebinding the resulting sample enables persistence. Direct mutable live-history
binding and physical acceptance remain open.

## Audited follow-up backlog

The 104C2 path is application-owned and callback-acknowledged, but four
follow-ups remain explicit rather than being hidden by the completed workflow:

- retained identities supplied by callers are validated against active and
  pending identities, but a future public capture API should make identity
  allocation exclusively application-owned;
- a volatile version remains valid for active processors through its immutable
  owner, while preparation of an unrelated later graph can resolve only the
  two currently published volatile slots; a bounded application-side version
  catalogue is required before arbitrary old volatile bindings are supported;
- library commit writes its WAV before `SampleManager` activation. A failed
  publication can leave a file at the explicitly requested destination; safe
  cleanup needs creation/overwrite provenance so it never deletes a
  caller-owned pre-existing file;
- `ApplicationService` currently prepares the 15.36 MiB capture allocation
  eagerly. Lazy preparation is a resource optimization, not a callback-safety
  correction, and must preserve tap publication and failure diagnostics.

The existing workflow intentionally rejects project save while volatile
bindings remain. Explicit library commit plus ordinary persistent assignment
is the supported save/reopen contract. Subjective listening, physical input,
controller operation, G10 performance and physical audio acceptance remain
**NOT RUN**.

Render the deterministic retained-A, retained-B and dual-cloud listening files:

```sh
./build/dev/neurogenic-scenario-runner \
  --workflow tests/scenarios/device/live-capture-retained.json \
  --output /tmp/neurogenic-live-capture
```
