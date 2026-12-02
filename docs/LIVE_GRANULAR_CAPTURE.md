# Live granular capture

Task 104C currently delivers the reusable capture and retention foundation. It
does not yet claim the complete musician-facing live granular device.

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

## Original Task 104C remaining production slice

The ordinary `AudioEngine` tap and immutable retained-region publication are
implemented and tested with actual engine PCM. The application command/history
boundary, sample-library commit action, generic source picker, controller/UI
operations, and retained-version binding to `synth.granular.v1` are not yet
published. An attempted direct command binding exposed that the request did
not survive the existing command synchronization boundary, so it was removed
rather than reporting false acceptance.

The next coherent Task 104C slice must add an acknowledged application-owned
capture service, publish retained versions through `SampleManager`, reuse
`device.asset-assign.v1` for Cloud A/B, add undo/dirty/persistence semantics for
explicitly committed assets, and provide TEST-001–004 workflows. Until then,
retained regions are compatible with the immutable sample contract but are not
available through an ordinary musician-facing project workflow.

Listening fixtures depend on that authoring slice and are not provided yet.
Subjective listening, physical input, controller operation, G10 performance,
and physical audio acceptance remain **NOT RUN**.

Render the deterministic retained-A, retained-B and dual-cloud listening files:

```sh
./build/dev/neurogenic-scenario-runner \
  --workflow tests/scenarios/device/live-capture-retained.json \
  --output /tmp/neurogenic-live-capture
```
