# Task 101B validation

Status: software implementation and deterministic acceptance complete.
Physical audio, MIDI, display, controller, and appliance hardware are **NOT
RUN**.

## Baseline and scope

The exact starting revision was
`bc049b5fd95dea6274a0e6966cb30b18c354a767`. Task 101B changes the internal
prepared publication and native device foundations only. Existing sampler,
subtractive synth, and native effect DSP remain on legacy processing paths; no
public ABI, dynamic loading, CLAP/VST3, project-format revision, controller
protocol change, or `neurogenic-control` change was made.

## Transaction lifetime evidence

Prepared admission now uses `{slot, sequence}` handles and explicit preparation,
queued, cancellation-requested, activating, cancellation-consumed, retained-
acknowledgement, retirement, and free ownership. Reclamation before callback
cancellation consumption does not free a slot. Activated acknowledgements
persist until their owner finalizes or abandons them. The callback makes no
payload access after the terminal release-store. Project generation is checked
at admission and at the callback activation linearization point.

`neurogenic_prepared_transaction_tests` covers preparation failure in all
three existing domains, pressure, reclaim-before-consume, PANIC, retry, delayed
independent acknowledgements, old-project rejection, ordinary publication
ordering, and 64 synchronized producer/callback cancellation races. The focused
transaction and lifecycle tests pass under ThreadSanitizer with no diagnostic.
The first isolated TSan configure could not resolve GitHub in the managed
sandbox; it was repeated with the already pinned local dependency sources.

Checkpoint restore retains application-side mixer/macros/solo/Scene/history
state until activation acknowledgement. Cancellation restores the previous
desired timeline without an engine rollback publication. Existing checkpoint
PCM, pressure, history, generation, dirty-state, controller, and Slint tests
pass. Large pending timeline and device-event storage is heap-owned; this also
corrected sanitizer stack overflows found during the candidate run.

## Device lifecycle and PCM evidence

`DeviceRegistry` accepts an internal source factory only when descriptor and
callback agree. `PreparedDeviceGraph` resolves identity, allocates and prepares
away from the callback, processes one source/instrument plus ordered stereo
effects, and retires replaced resources for control-thread destruction. Bounds
are four graph slots, sixteen instances per graph, 256 queued/staged events,
512 parameters, 32 assets, and 64 KiB opaque state.

`neurogenic_device_lifecycle_tests` creates a proof instrument and proof effect
through factories, activates them through the ordinary engine transaction, and
asserts exact stereo PCM at sample offsets 4, 8, and 12, including ordinary
master gain, targeted parameter timing, and stable note ownership. It verifies
replacement/retirement, PANIC reset, deterministic little-endian state round-
trip, malformed-state rejection, missing-instrument silence, and missing-effect
bypass. Proof state migrates deterministically from format 1 to 2 and rejects
an unrelated format. No `EffectProcessorType` value or device-specific engine branch was
added for either proof type.

## Final sequential matrix

- Development: `cmake --build --preset dev -j8 && ctest --preset dev
  --output-on-failure`: PASS, **54/54**.
- ASan/UBSan: `cmake --build --preset sanitize -j6` and
  `ASAN_OPTIONS=detect_leaks=0 ctest --preset sanitize --output-on-failure`:
  PASS, **54/54**. ASan and UBSan remained enabled; LeakSanitizer alone was
  disabled because ptrace is unavailable in the managed runner.
- Focused TSan using pinned dependency directories: transaction and lifecycle
  tests PASS, **2/2**, with no ThreadSanitizer diagnostics.
- Slint: configure/build plus `ctest --preset slint --output-on-failure`: PASS,
  **57/57**, including generated components and both rendered resolutions.
- Production: configure/build plus `ctest --preset production
  --output-on-failure`: PASS, **57/57**.
- Immutable index-derived Git snapshot:
  `nix build path:/tmp/neurogenic-101b-final...#default
  path:/tmp/neurogenic-101b-final...#kms --no-link`: PASS for both packages.
- `nix flake check path:/tmp/neurogenic-101b-final...
  --no-write-lock-file`: PASS. Its built checks include headless build/test and
  renderer-independent AArch64 cross-compilation. Nix noted native
  `aarch64-linux` checks are omitted on this x86_64 host.
- Installed runtime with `LD_LIBRARY_PATH` removed: headless device listing,
  protocol 1.3 simulator, and negotiated protocol 1.4 diagnostic PASS. No
  physical devices were present.

LinuxKMS is build evidence only. AArch64 execution and all physical hardware
acceptance remain NOT RUN.

## Performance

The comparable second production audio run reported integrated peak callback
**391,341 ns**, zero deadline overruns, zero MIDI drops, and zero recording
overflows. Task 101A was 398,759 ns (-1.9%). The first run peaked at 576,887 ns;
both met the budget, and this host variation is not a physical latency claim.

The production Slint repeat reported full median **252,011 ns**, incremental
median **75,100 ns**, and one discovery rebuild. Task 101A was 249,489 / 73,719
/ 1 (+1.0% / +1.9% / unchanged). No material regression is established.

## Remaining work / Task 101C

Task 101C should unify stable parameter descriptors, mapping/formatting,
automation/modulation capabilities, prepared numeric indices, and generic
Sound/FX/controller presentation without creating another value authority.
Native effect, synth, and sampler DSP/state migrations remain Tasks 101D-101F.
T100-002 and T100-003 therefore remain open; the proof factories do not imply
that production native devices are generically instantiated.
