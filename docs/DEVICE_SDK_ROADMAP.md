# Device SDK roadmap

SDK 0.1 packages registry, lifecycle, descriptors, state, assets, examples,
validation and offline rendering as a provisional source boundary. Task 103
now supplies its first substantial consumer: deterministic granular scheduling,
interpolation, windows, bounded grains and voices, immutable sources and offline
fixtures. Task 104A now has a bounded dual-cloud production milestone; its
custom activity visualization and physical listening gates remain open. Task 104B
now supplies the production live-history granular insert; Task 104C extends its
absolute-addressed ring contract into the rolling buffer. Task 104D drone and
Task 104E drum synthesis remain independent. Task 104E2 adds an optional
source-level semantic performance-slot descriptor contract; it remains
provisional and does not freeze a binary ABI or physical controller layout.

Task 108A completes the first user-facing registry browser pass: registered
native devices and admitted/discovered CLAP identities are presented through
the existing BROWSE/SETUP and generic Sound/FX authorities with explicit
backend, trust, availability and destination compatibility feedback. Device
instantiation remains transactional through the existing graph path; browser
presentation does not authorize or execute an untrusted plugin.

Task 104A2 establishes strict shared admission and generation-aware ownership.
Task 104A3 uses the TEST-001–004 harness foundation for full ADSR, deterministic
authored variation, pitch modes, host-tempo scheduling and resonant tone
shaping. Task 104A4 corrects width/pan, filter and envelope semantics, adds
major/minor/pentatonic scales, transport seek re-phasing and a reusable
generated asset-slot picker. Reviewed portable presets, bounded custom
visualization and physical listening remain explicit acceptance work.

Task 101C3 establishes the mixed legacy/generic processing bridge, unified
graph history and stable ordinary automation/modulation destinations needed by
native migration. Task 101C2 establishes project-owned generic graph persistence and shared
presentation/controller pages. T100-009 retains coherent structural history
and ordinary automation/modulation authoring as gates to full workflow parity.

This document proposes an out-of-tree development workflow after the unified
host model is proven. Task 100 does not publish or freeze an SDK or binary ABI.

## Source-level phase

Task 102 should first ship versioned headers, a CMake template, one instrument
and one effect outside the core source tree, descriptor/state examples, license
and installation metadata, and deterministic offline rendering tools. A device
author implements lifecycle, processing, parameters, bounded state and tests;
they do not modify the sequencer, application service, Slint pages or controller
firmware.

Task 101F's bounded `PreparedDeviceAssets` contract is the source-level asset
foundation for sampler, granular and live-buffer examples. The precise Task 102
entry gate is recorded in `docs/audit/task-100/DEVICE_SDK_READINESS.md`.

Tooling should validate IDs, descriptor ranges, port layouts, state migration,
maximum block/event capacities, NaN/denormal behaviour, allocation/lock probes,
determinism, preset round-trips and malformed-state recovery. Standalone offline
rendering uses the same block events and transport view. Shared DSP utilities
are optional libraries, not hidden host dependencies.

Discovery initially uses explicitly installed manifests and linked factories.
The host reports incompatible versions without loading or redirecting a project
to a similarly named device. Templates target portable C++20 on x86_64 and
AArch64 and avoid `-march=native`.

## Binary boundary evaluation

C++ virtual tables, STL objects, exceptions and host allocators must not cross
an independently loadable binary boundary. Once the source API stabilizes,
evaluate a versioned C ABI with:

- ABI version negotiation and structure-size fields;
- opaque handles and explicit ownership/destruction functions;
- host-provided allocator/log callbacks restricted to non-real-time phases;
- plain fixed-width types and span-like pointer/count pairs;
- capability negotiation and optional function-table tails;
- explicit thread/lifetime rules and error codes;
- architecture, implementation and state-format compatibility metadata.

Rust or other languages can target that C ABI. Do not freeze it until native
migrations demonstrate that sampler, synth, effects, automation, modulation,
state and missing-device recovery fit without backend-specific leakage.

## External formats and export

CLAP hosting follows the host model rather than defining it. A future CLAP
export adapter for suitable native devices may be explored after lifecycle and
event contracts stabilize. VST3 hosting comes later and uses the same generic
parameter/state presentation. No separate SDK repository is warranted until
the in-tree contract and validation tooling have at least two out-of-tree
consumers.

## Acceptance gates

1. An out-of-tree gain effect builds without core source changes and appears in
   browser, generic Slint and eight-encoder pages.
2. An out-of-tree instrument receives stable note ownership and produces exact
   offline/engine-equivalent PCM.
3. Parameters work through automation, modulation, locks, macros, presets,
   project save/reopen and controller feedback.
4. Missing/incompatible implementations preserve opaque state and project
   readability.
5. Validation detects callback allocation/locking and rejects malformed or
   over-capacity descriptors/state.
6. x86_64 and renderer-independent AArch64 builds pass before any binary ABI is
   declared stable.

## Proposed sequence

- 101A: completed registry identities, metadata, capabilities, compatibility
  aliases and coordinated prepared-publication foundation.
- 101B: completed internal prepared instance lifecycle, block audio/event
  boundary, graph transaction ownership, bounded state envelope, placeholders,
  and generic ordinary-engine proof.
- 101C/101C2/101C3: completed common descriptors, generic Sound/FX/controller
  pages, authored persistence, acknowledged history, mixed processing and
  stable automation/modulation/lock destinations without parallel authorities.
- 101D: completed production native effect source factories, scoped routing
  and backward-compatible project migration.
- 101E: compatible runtime ownership transfer plus the production subtractive
  synth factory and conservative independent-instance migration; shared and
  voice-scoped configurations retain their compatibility path.
- 101F: sampler/asset/slice migration and legacy-path retirement gates.
- 102: source-level SDK, templates, offline renderer and validation tools.
- 103: shared granular kernel as the first substantial SDK consumer.
- 104: native granular instrument/effect, rolling live-buffer processor, drum
  synthesizer and dedicated drone synthesizer candidates. The drone is an
  independently registered continuous-generation instrument; activation,
  transport independence, mute/solo, PANIC and feedback semantics must be
  explicit. VHIKK X is conceptual inspiration only, not a compatibility target.

  The rolling live-buffer foundation now provides generation-aware prepared
  capture and immutable retained versions. Task 104C2 adds application
  authoring, explicit library commit and playable Cloud A/B binding. Direct
  live-history binding and polished waveform editing remain future work.
- 104D: `synth.drone.v1` implements a bounded oscillator/interaction/resonator
  topology, deterministic internal motion, continuous/PANIC latching and
  ordinary pitched ownership. It is a native reference design, not another SDK
  processing boundary.
- 104E: `synth.drums.v1` implements a bounded 16-slot, eight-engine percussion
  kit with 224 stable destinations, 32 fixed voices, deterministic noise,
  choke groups and ordinary note ownership. Dedicated kit presentation and a
  future general multi-output contract remain separate work.
- 105A: bounded Linux `.clap` discovery, scanner isolation policy, pinned
  official headers, and a prepared explicitly-trusted stereo adapter. The
  review correction adds deadline-safe EOF/reap handling, deterministic
  traversal/metadata limits, explicit identity ambiguity and architecture
  diagnostics, transactional lifecycle rollback, and CLAP-enabled development
  verification while preserving an explicit CLAP-off preset. The adapter is
  isolated from ordinary graph admission pending descriptor, parameter/state/
  note mapping and missing-plugin persistence design.
- 105B: map CLAP parameters, state and notes into the common revisioned
  authorities; add generic UI/project persistence and a tested graph gate.
- 105C-R1: completed CLAP graph integration for bounded stereo instruments and
  effects, including ordinary routing, sample-accurate note/parameter events,
  callback-owned processing, transactional graph preparation, and callback
  retirement before control-thread reclamation. Active graph preparation is
  rejected until quiescence; generic UI and persistence remain out of scope.
- 105D: completed generic CLAP parameter descriptors, stable-ID parameter
  banking through the existing Sound/FX/controller surfaces, transactional
  project state and bounded opaque-state persistence, plus missing-plugin and
  native-project compatibility coverage. No native plugin GUI or new physical
  controller layout is introduced. Physical and subjective acceptance remain
  separate gates.
- 105E: completed the end-to-end CLAP workflow seam: explicit Setup discovery
  and authorization, identity/type/trust feedback, normal generic instrument
  and FX insertion, sequencing and parameter-control paths, and graceful scan
  or initialization failure reporting. The deterministic fixture workflow is
  covered; installed-plugin and physical audio acceptance remain explicit
  owner-run gates.
- 105F: completed interactive-acceptance readiness validation for the Slint
  build, audio/MIDI selection and scanner placement. The application fixture
  now renders a sequenced CLAP instrument through a CLAP effect and validates
  project save/reopen, bounded opaque state, missing-plugin preservation and
  trust-gated restoration. Workstation compositor availability, physical
  audio/MIDI and subjective listening remain owner-run gates.
- 106A: completed desktop controller emulation through the existing Slint
  semantic adapter. The default keyboard covers primary/secondary reference
  pages, contextual controls, all sixteen pads, navigation, DATA/contextual
  encoders, editing, transport, shifted actions, text-entry protection and
  focus-loss cleanup. The physical controller inventory and UI layout remain
  unchanged; desktop and hardware acceptance remain separate gates.
- 106B: completed a targeted sequencer usability pass. Pattern authoring,
  long-pattern paging, note-property editing, history, native-synth playback
  and project round-trip are covered by an application workflow. Desktop
  contextual labels now omit unavailable placeholders, numeric status values
  use compact units, standard keyboards expose all eight encoder positions
  without F13-F16, and the headless shutdown test explicitly selects null
  audio so persisted workstation output preferences cannot affect it.
- 106C: completed the practical native sampler and slicing workflow audit.
  Deterministic application coverage exercises asynchronous WAV loading,
  waveform/slice/region editing, looping, reverse and pad playback settings,
  sequencer rendering, missing-file failure preservation and project restore.
  Desktop encoder modifiers now provide coarse and fine adjustment in both
  directions through ordinary keys. Physical layout, realtime ownership and
  immutable sample-version contracts remain unchanged; physical, interactive
  desktop and subjective audio acceptance remain separate gates.
- 106D: completed the practical performance, macro and scene workflow pass.
  Existing performance banks, quantized launches, checkpoints, modulation
  macros and scene morphs remain the single application authority. The FX page
  now exposes scene rename/duplicate/morph-stop and mapping-curve cycling
  through the existing controller-oriented actions. Deterministic authoring
  coverage includes multi-destination mappings, invalid destinations, scene
  lifecycle and project restoration; physical, interactive desktop and
  subjective audio acceptance remain separate gates.
- 107A: completed the native drone sound-design pass without changing its
  stable 40-parameter contract. The existing oscillator/interactions, fold and
  feedback path now feed a voice-local, independently moving resonator bank for
  evolving spectral motion at bounded levels. Eight factory directions are
  available in the native preset-library format through the reproducible
  generator in `tools/generate-drone-presets.py`. Offline demonstrations and
  numerical analysis are owner-listening aids only; physical and subjective
  acceptance remain separate gates.
- 107B: completed a repository-wide implementation inventory and development-gap
  analysis. This is an audit milestone, not a new DSP or SDK architecture
  phase; remaining work is prioritized in
  [`DEVELOPMENT_ROADMAP.md`](DEVELOPMENT_ROADMAP.md).
- 107C: completed the generic preset capture/application bridge. Native
  instruments, native effects and explicitly trusted CLAP devices can capture
  stable identity-owned parameter values, bounded opaque state and asset
  references through `ApplicationService`; application uses prepared graph
  validation and preserves the previous graph on failure. The versioned
  `device.ngd` sidecar remains backward compatible, and browser feedback now
  includes generic device identity. Deterministic native, drone and trusted
  CLAP tests pass; multi-device authoring, physical hardware and subjective
  listening remain separate acceptance gates.
- 107D: completed the supported recording/resampling workflow closure. The
  existing bounded recorder and mixer taps now have application-level evidence
  for internal capture, immutable sample publication, slicing, pad/sequencer
  use, durable WAV export and project reopen. Cancellation, invalid sources,
  active-version preservation and source-overwrite protection are covered;
  physical audio input, latency and subjective listening remain owner gates.
- 107E: completed the practical dual-cloud granular workflow using the existing
  production device. Application evidence covers independent Cloud A/B sample
  assignment, sequenced nonzero rendering, balance/grain parameter changes,
  macro control, generic preset capture/application, project reopen and missing
  asset preservation. Dedicated waveform/activity presentation, arbitrary old
  retained-version catalogues, physical hardware and subjective listening
  remain separate gates.
- 106 (historical placeholder): VST3 adapter after CLAP evidence. VST3 remains
  planned only; no implementation was started because the current workflow is
  covered by the native and CLAP paths.
