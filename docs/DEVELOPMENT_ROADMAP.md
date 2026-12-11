# Development roadmap after 108C

This roadmap is ordered around practical music creation. Each item reuses
existing services and has a deterministic verification target.

## 1. Musical workflow blockers

1. **Generic preset and device-application bridge (completed in 107C).**
   Generic native instrument/effect and trusted-CLAP capture/application now
   use stable identities, bounded state, descriptor validation and the prepared
   graph path. Deterministic tests cover native and CLAP capture/apply,
   persistence, missing identities and failure preservation. Remaining work is
   multi-device preset authoring and owner acceptance.
2. **Sampler recording/resampling closure (completed in 107D).** The supported
   host workflow now covers internal mixer-tap capture, immutable publication,
   non-destructive slicing and pad assignment, sequenced playback, durable WAV
   export and project reopen. Cancellation, invalid sources, prior-version
   preservation and source-overwrite protection are deterministic checks.
   Physical-input latency, large-file behavior and subjective recording quality
   remain owner gates.
3. **Granular instrument workflow (completed in 107E; presentation pass in
   108B).** The existing
   controller-oriented Sources/Sound path now has application evidence for
   independent Cloud A/B assignment, sequenced rendering, balance and grain
   edits, macro control, generic preset capture/application, project reopen and
   missing-file preservation. The 108B presentation now shows both source
   identities/readiness, actual loaded-sample waveform peaks, source
   position/scan values and selected cloud/bank state. Engine grain-activity
   telemetry, arbitrary retained-version catalogues and
   physical/subjective acceptance remain open; direct mutable history binding
   remains unsupported by contract.
4. **Recording scope decision (P1).** Existing: audio, loop, arrangement and
   bounded live event recording. Missing: multi-track event capture,
   aftertouch and automation/CC capture, or an explicit product boundary. Verify
   the chosen scope with queue-saturation and rollback tests.

## 2. Hardware integration blockers

5. **Owner hardware bring-up (P1, owner gate).** Existing: semantic actions,
   protocol tests, desktop equivalence and current 58-button/9-encoder mapping.
   Verify on the assembled controller: connection, encoder direction/detents,
   pads, shift, LEDs/display, MIDI/audio backends and panic/focus recovery.
6. **Real backend and installed CLAP acceptance (P1, owner gate).** Existing:
   explicit trust and fixture-based CLAP graph workflow. Verify only explicitly
   authorized installed plugins, selected audio output, note playback, effect
   routing and save/reopen. Do not auto-install or authorize plugins.

## 3. UI and usability

7. **Generic device browser/library pass (completed in 108A, owner acceptance
   pending).** BROWSE now exposes registry-backed devices, instruments, effects
   and loaded assets with display names, descriptions, backend/trust/status and
   destination compatibility. Existing preset and filesystem pages remain the
   transactional application path; controller/keyboard selection and semantic
   browser-open routing are covered by adapter tests. Display-size and physical
   controller acceptance remain owner gates.
8. **Dedicated presentation where it earns its cost (P2; granular pass
   completed in 108B, drum pass in 108C).** SOUND now provides dual-cloud
   granular source feedback and a 16-slot drum-kit overview with selected-slot
   parameter filtering, using the existing semantic actions and descriptors.
   Improve sampler context only where generic banking cannot communicate the
   workflow. Do not add top-level pages or a mouse-only plugin GUI. Any future
   telemetry must be bounded and published by the engine rather than inferred
   by the UI.
9. **Shared workspace interaction framework (109A, host implementation
   complete; owner mapping gate remains).** The Slint shell now presents fixed
   eight-position destination and F1–F8 strips, a two-by-four P1–P8 matrix,
   contextual page name/count and shared modal boundaries. Existing semantic
   actions and device parameter pages remain authoritative. The exact global
   shifted action inventory and page language require an owner control-surface
   mapping exercise; screenshots and physical interaction remain unverified.

## 4. Sound design and DSP

10. **Native factory content (P3).** Add tested preset packages for devices that
   currently expose defaults rather than a browsable library. Verify stable IDs,
   bounded levels, round trips and deterministic renders. Keep 107A drone
   presets as reference content; subjective quality still requires listening.
11. **Targeted DSP work (P3).** Address only measured musical limitations from
    owner listening or deterministic analysis. Do not expand oscillator counts or
    rewrite functioning granular/drone code without evidence.

## 5. Optional future capabilities

12. **VST3 adapter (P4).** Planned only. Start with a concrete plugin/workflow
    requirement and reuse CLAP trust, stable identity, state and lifecycle rules.
13. **Public/loadable SDK ABI or native plugin GUI (P4).** Not required for the
    current groovebox workflow; keep the existing compiled-in/native boundary.

## 6. Technical debt and validation

14. Reconcile stale historical documentation whenever a milestone lands; keep
    historical records but label superseded claims.
15. Maintain serial full CTest, sanitizer, dependency-enabled, Nix and headless
    device-enumeration validation for C++/build changes. Keep physical hardware,
    real backend and subjective listening results explicitly separate.

Completion means a deterministic application workflow plus an honest owner-
acceptance record, not another service or descriptor.

## Next interaction-design gate: 109B

The 109B inventory in `docs/control-mapping/` records the current physical
controls, 442 registered application actions, sixteen workspace destinations,
device-specific operations and verified desktop/Reference Controller routes.
It intentionally does not choose new assignments. The next gate is an
owner-led review of those worksheets against the manufactured controller and
the current `neurogenic-control` revision
`6f13cb0c07ce023ca4e135d0618a757fb80734a0`. Only after that review should
provisional shifted actions, pagination ownership, LED policy and
workspace-specific mappings become normative.
