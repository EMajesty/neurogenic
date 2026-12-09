# Neurogenic development gaps

This list separates missing user-facing integration from already-working DSP
and lifecycle foundations. It is based on the 107B inventory, not on copying
future work from older roadmaps.

## Highest-impact gaps

| Priority | Gap | What already exists | What is missing and how to verify it |
|---|---|---|---|
| P0 | Generic preset/application bridge | Stable descriptors, graph persistence, `SoundPreset.device_type`, `device_parameters` and the `device.ngd` sidecar. 107C adds generic native/effect/trusted-CLAP capture and transactional application with identity, asset, opaque-state and rollback validation. | Remaining work is multi-device preset authoring and richer browser content; installed-plugin and physical acceptance remain separate gates. |
| P0 | Complete sampler production loop | Async WAV loading, immutable samples, slicing, playback modes, sequencing and project asset references. 107D closes the supported host workflow for internal resampling: record → publish → trim/slice → pad/sequence → export → save/reopen, with cancellation and source-overwrite protection. | Physical input latency, large-file/streaming limits and subjective recording quality remain owner acceptance; multi-track live event capture is intentionally outside this task. |
| P0 | Granular practical integration | Production dual-cloud DSP, descriptor/factory, prepared assets, history, generic Sources presentation and preset infrastructure. 107E adds the application workflow for independent Cloud A/B assignment, sequencing, balance/parameter control, macro use, generic preset capture/apply, project reopen and missing-file preservation, plus deterministic renders. 108B adds independent source/readiness metadata, actual loaded-sample waveform overviews, source position/scan feedback and cloud/bank selection in SOUND. | Grain activity is not exposed by the engine and is explicitly labelled unavailable; arbitrary historical retained-version catalogues and portable asset-bearing preset UX remain incomplete; direct mutable live-history binding remains intentionally unsupported. |
| P1 | Live recording scope | Audio capture, loop/overdub, arrangement recording and bounded live event recording are real. | Event recording is intentionally one destination/session and does not capture aftertouch or automation/CC; multi-track capture is absent. Decide the supported workflow, expose limits clearly, and test any expansion. |
| P1 | Device presentation and library | Generic parameter banking and contextual actions support every registered descriptor. 108A adds registry-backed device/instrument/effect/asset browser categories, display-name metadata, trust/availability/compatibility feedback and existing semantic browser routing. 108B adds a focused granular SOUND view and 108C adds a focused drum-kit SOUND view. 109A makes the shell regions and contextual page metadata shared without changing generic parameter authority. | Device/browser, granular, drum and shared-shell host coverage is deterministic; 1920x1200/small-window layout, physical controller operation and installed-plugin acceptance remain owner gates. Final shifted action mapping is intentionally unresolved. |
| P1 | Physical acceptance | Protocol semantics, desktop emulation and host tests exist; current control inventory is in neurogenic-control. | No assembled-controller, physical audio/MIDI, LED, encoder-detent or subjective listening evidence exists. Owner-run acceptance is the verification, not more host abstractions. |
| P2 | Routing edges | Fixed group/aux/master routing, native effects and external route configuration exist. | Group feedback and group-to-external-device routing are unsupported; real external FX loop behavior is unverified. Keep the bounded routing authority and document unsupported connections. |
| P2 | VST3 | Architecture names the backend and CLAP provides a tested adapter pattern. | No VST3 discovery, trust, state or graph adapter exists. Do not start until a real plugin/workflow requirement justifies it. |
| P3 | Native factory content | Drone has eight generated directions; native devices have stable defaults and deterministic DSP tests. | Consistent factory preset packages for sampler, subtractive, granular, drums and effects are incomplete. Add content only after the workflow can browse/apply/save it. |

## Findings that are not rewrite justifications

- The registry and prepared graph are production foundations: native effects,
  subtractive, sampler, granular, drone, drums and trusted CLAP instances use
  the same lifecycle boundary. Replacing the registry or DSP would increase
  risk without closing the P0 gaps.
- Stable parameter IDs, locks, automation, modulation, macros and scenes share
  application authorities. Remaining work is exposure, validation and failure
  UX, not a second modulation system.
- The current physical specification has eight contextual parameter encoders
  plus DATA and does not have eight encoders above the display. Future work must
  use current neurogenic-control documents, not historical UI sketches.

## Classification of remaining work

| Classification | Current examples |
|---|---|
| IMPLEMENTED AND TESTED | Native effect factories, core sequencing, stable graph lifecycle, parameter destinations, deterministic offline rendering, CLAP fixture admission. |
| IMPLEMENTED BUT PARTIALLY TESTED | Sampler/granular/drum application workflows, arrangement/performance, macros/scenes/XY, Slint presentation, installed CLAP plugins, real backends. |
| PARTIAL IMPLEMENTATION | Recording breadth beyond supported taps, device browser/library completeness for multi-device content, grain activity telemetry and arbitrary retained-version catalogues. |
| PLANNED ONLY | VST3 adapter, public loadable SDK ABI, native plugin GUI. |
| NOT IMPLEMENTED | Multi-track live event capture, aftertouch/automation-CC capture, group feedback routing. |
| OWNER ACCEPTANCE REQUIRED | Physical controller, physical audio/MIDI, installed third-party plugins and subjective sound quality. |

Older audit documents under `docs/audit/` remain useful historical evidence,
but their future labels must be read with the 105C–107A completion entries in
`DEVICE_SDK_ROADMAP.md` and this inventory.
