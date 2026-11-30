# Slint UI foundation

Task 101F retains the production Sample and Slice screens as the rich asset
interface. Waveform, slice, boundary and recording actions continue through
shared application services rather than a UI-owned device model.

The generated Sound and FX views consume the copied `generic_devices`
application snapshot. Registered instruments, selected instances, effect
chains, descriptor pages, formatted values, bypass and missing-device state are
authoritative application data; callbacks invoke shared semantic actions.
Dedicated sampler and subtractive-synth views remain during migration.

The Performance page projects authoritative checkpoint status and invokes
shared Capture/Restore/Clear actions. The generated component owns no checkpoint
data; callbacks round-trip through `SlintPresentationAdapter` and
`ApplicationService`. Controls remain reachable at both supported resolutions.

The generated Sequencer component exposes authoritative input quantization,
grid, strength, swing and selected-event microtiming with apply, restore and
reset callbacks. They invoke the same semantic operations as the controller.

The recording projection includes event source and policy, loop/range, current
pass, and pending/published counts. During capture the adapter services the
bounded application-side drain before publishing state; timeline preparation
never occurs in Slint or the audio callback.

The production shell publishes musical recording mode, phase, active state, and
pending event count alongside existing transport/count-in state. These values
come from `ApplicationState`; Slint owns no recording lifecycle or event buffer.

The shell publishes whether the musical clipboard is populated, its source
context/event count and compatibility with the current destination. These values
come from `ApplicationState`; Slint does not implement copy/paste or retain a
second payload.

The shell exposes click enablement/level, count-in configuration/activity and
external tempo authority without changing reference shell geometry.

## Task 097D evidence boundary

Existing generated assignment, Setup, modal and sixteen-destination fixtures
remain the graphical evidence for this closure. Task 097D adds controller- and
byte-stream-level musical reliability evidence but does not claim new
coordinate-driven touchscreen coverage. Physical display/touch validation is
still **NOT RUN**.

## Task 097C contextual publication

Slint context state includes destination-owned pad descriptors beside encoder
and function banks. Secondary destinations preserve their own identities even
when central content is reused. Generated tests are software evidence, not
coordinate or physical touchscreen validation.

## Task 097B assignment coverage

The generated production shell exposes all 48 Reference Performance positions,
shared four-field typed arguments, non-triggering pad assignment selection,
manual MIDI sources, binding behavior controls and structured conflict
replacement. Generated tests iterate every position, author representative
P1/P8, F1/F8 and PAD1/PAD16 assignments, and exercise conflict cancellation and
replacement at 1920x1200 and 1024x600. This is generated-callback and software
rendering evidence, not coordinate-driven touch or physical controller proof.

Task 096F adds production callbacks for Performance target selection,
confirmation and cancellation, and Setup manual MIDI-source creation with
explicit conflict replacement. Both use shared copied discovery data. Current
graphical limitations are listed in
[Task 096F validation](audit/task-088/TASK_096F_VALIDATION.md); generated callback
tests do not constitute coordinate, touchscreen or physical-controller testing.

The Performance page now publishes named bank selection and lifecycle, banked
pad assignments, and primary/SHIFT P/F labels from the shared resolver. Missing
targets remain visible as unavailable. The complete category/object/typed-
argument picker and final visual treatment remain open.

Task 096D copies shared bank/role/lock descriptors into the Slint model.
Generated encoder callbacks route step properties and locks through the same
semantic actions as controllers. This is callback/software-rendering evidence;
coordinate touch and physical display validation are NOT RUN.

The intended physical/display relationship is defined by
[Reference Controller V2](REFERENCE_CONTROLLER_V2.md). Slint remains an
independent presentation client: the locked panel does not make page indices,
control counts or coordinates application-state identities.
Alternative graphical and non-graphical clients are described in
[Frontend Design](FRONTEND_DESIGN.md); Slint is the production reference, not a
mandatory engine dependency or interchangeable runtime plugin system.

Task 096C adds no Slint-owned musical authority. Focus, history, recording,
Fill and transport remain copied application state. The shared bridge from
physical ENTER/BACK to a frontend-owned visual modal remains open.

The Task 096B reference shell has four functional zones: eight shared page
labels at the top, existing editors in the central region, eight contextual
parameter fields ordered P1/P2 through P7/P8 in a right-side 2×4 grid, and
eight functions along the bottom. Effective SHIFT swaps only the page-label
model and destination layer; the selected secondary destination remains active
when SHIFT is released. This geometry is reference presentation policy, not an
application-state requirement.

The FX page's Modulation and Macros subviews are the shared standalone
authoring surface. Modulation creates and manages sources, edits parameters
from type descriptors, and routes the selected source to compatible effect
parameters. Macros use the shared keyboard for names, support multiple
assignments and inverted native ranges, and capture/recall macro-value scenes.
Sound presents track-local assignments without maintaining a second graph.

Production appliance builds use the `production` CMake preset and the launcher
selects `--frontend slint`. Supervision belongs in the user's graphical session;
see [REFERENCE_APPLIANCE.md](REFERENCE_APPLIANCE.md). Software-rendered target
layouts are not evidence of physical touchscreen behavior.

Task 086 adds stable-ID MIDI routes with port/channel descriptions, message
filters, explicit enable and removal. Controllers shows mappings and
capture/confirm/cancel learn; mapping removal and `.ngc` persistence use the
coordinator. A full manual scaling/inversion/target chooser remains deferred.

Slint 1.19.0 is the preferred frontend foundation. The existing SDL3 frontend
remains available while the Slint pages gain coverage. Neither frontend owns
musical state: both consume copied `ApplicationState` snapshots and invoke the
same semantic application actions.

## Build and run

The default Nix production package includes Slint. In CMake, Slint remains an
explicit preset/feature so a normal dependency-enabled or headless development
build does not resolve or compile it:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

Build the frontend with the dedicated preset. The production executable uses
the same appliance lifecycle as SDL and headless operation:

```sh
cmake --preset slint
cmake --build --preset slint
./build/slint/neurogenic --frontend slint --headless
./build/slint/neurogenic --frontend slint --fullscreen
# Development-only isolated adapter executable:
./build/slint/neurogenic-slint --width 1024 --height 600
```

The CMake integration first accepts an installed `Slint` 1.19 package and
otherwise fetches the pinned upstream `v1.19.0` source tag. Building from source
requires the Rust toolchain supported by that Slint release. Linux x86_64 and
AArch64 are supported by Slint and by NEUROGENIC's portable C++ baseline.
The source build disables jemalloc only for Slint's build-time compiler because
its configure probe is incompatible with Nix's wrapped GCC; this does not alter
the frontend runtime allocator.

For live preview, open `ui/slint/performance.slint` in `slint-viewer` or use the
official Slint editor extension. Preview shows presentation structure only;
real application state and semantic callbacks require `neurogenic-slint`.

## Structure

- `ui/slint/theme.slint` contains temporary presentation tokens.
- `ui/slint/components.slint` contains navigation, contextual controls,
  transport, track/content, parameter, waveform, notification and modal
  components.
- `ui/slint/performance.slint` contains the shared application shell and page
  registry. `performance_page.slint`, `sequencer_page.slint`,
  `sample_page.slint`, `sound_page.slint`, `mixer_page.slint`,
  `fx_page.slint` and `browser_page.slint` are independent typed page components.
- `SlintFrontendAdapter` is renderer-independent. Its `SlintUiState` separates
  shell, contextual, Performance, Sequencer and Sample presentation models
  while all values remain copied from production application services.
- `slint_frontend.cpp` marshals adapter snapshots onto Slint's event loop.

The page uses flexible layout at both 1920x1200 and the 1024x600 minimum rather
than scaling a fixed canvas. Longer labels elide, inactive assignments are
visibly unavailable, and touch/mouse hit handling is provided by Slint.

## Input and state

The shell exposes Performance, Sequencer, Sample, Sound, Mixer, FX, Browser and
Setup. All eight destinations have independent production page components.
Sequencer has Step and Arrangement subviews. Modulation remains under Sound/FX, and
MIDI/controller/system work under Setup.

Contextual buttons invoke the action IDs supplied by the shared controller
mapping. Encoders use `ParameterBindingService`; pads use `PerformanceGrid` and
then semantic commands when no performance launch slot is assigned. Assigned
performance slots dispatch `performance.slot-launch.v1`. Track navigation,
transport play/stop, and Return to Arrangement likewise use semantic actions.
Launch states and per-track arrangement/session ownership are copied from the
authoritative performance-launching snapshot. Record is visibly rejected
because there is not yet one unambiguous transport-record semantic action.

Development keyboard input maps Space to transport, Shift to the semantic
modifier, 1-8 to the first pad row and F1-F8 to registered pages. This is a
development convenience, not a physical-controller layout contract.

A 16 ms event-loop timer obtains copied revisioned snapshots. It does not touch
engine internals, perform audio callback work or establish another state
authority. Page-local focus and subview revisions are tracked separately, so a
subview or selection update is published without waiting for an unrelated
application revision. Shutdown stops the timer before releasing the adapter.

## Sequencer

The Step subview displays the selected track and pattern, length, resolution,
sixteen steps for the current page, playhead, selection and note presence.
Previous/next controls navigate arbitrary-length patterns in absolute 16-step
pages; a partial final page exposes unavailable cells instead of editable fake
steps. Optional playhead follow changes pages only when the playhead crosses a
page boundary. Manual paging disables follow so telemetry cannot steal the
editor's focus.

Step presses invoke `step.toggle.v1`. The compact inspector edits the selected
event's velocity, duration, pitch, probability, trigger condition, ratchet
count and timing offset through existing semantic actions. Parameter locks are
selected from discoverable modulatable parameter descriptors, then set,
adjusted or removed through `step.lock-*.v1`; the UI never asks for an internal
parameter string. Values are refreshed from authoritative snapshots.

Track controls select stable IDs, create sample or synth tracks, duplicate the
selected track, toggle mute and confirm deletion. Pattern controls select,
create, duplicate, queue, resize and confirm deletion. Shortening either a
track pattern or reusable arrangement pattern is rejected if it would exclude
events, rather than silently deleting notes. Deleting a referenced reusable
pattern is rejected by the timeline transaction, and a deleted selection
recovers to the first remaining pattern. Naming actions exist semantically but
touch text entry is deferred to Task 084. Track duplication copies the local
instrument, MIDI destination, mute state and legacy pattern; project-wide
routing, launcher assignments and modulation are not cloned.

The same 2x8 positions remain the step-entry surface without making the engine
depend on that layout. Selecting a reusable pattern changes the authoritative
step edit target; switching tracks shows that track's content in the pattern,
and the first explicit mutation creates empty track content predictably.

The Arrangement subview places the selected pattern or active sample, selects
stable pattern/audio clip identities, moves and resizes by the step quantum,
duplicates, confirms deletion, edits loop start/end and seeks to a clip. These
are discrete controls at both target resolutions. Pattern source length, clip
duration and audio sample-region state remain distinct.

Performance launch slots map to displayed positions by ascending stable slot
ID, independent of collection order. Empty positions are unavailable.
Recording presentation distinguishes Idle, Armed and Recording. Musical
position uses the configured denominator to determine beat length.

## Sample Editor

The Sample page is an application-service client, not an audio player or PCM
editor. Select a slot, enter a WAV path and load or replace it; the page updates
only after the immutable version becomes audio-active. The waveform consumes
the bounded stereo min/max overview already published by `SliceService`. Zoom
and horizontal position select a bounded view of that overview, so rendering
never scans PCM or retains a retired sample version.

Touch or click the waveform to insert a slice marker. Existing semantic actions
provide slice selection, deletion, pad assignment and sample/slice preview.
Regions expose precise start/end, loop and fade edits, and active voices keep
their copied region configuration. Transient analysis is asynchronous: Detect
creates a session, Accept atomically replaces the slice set, and Reject discards
the transient result. Normalize, Reverse, Trim and Fade create existing offline
processing jobs; their status and errors are shown without silently replacing
the active sample. Normal project saving persists accepted metadata.

At 1024x600 secondary metadata is compacted while waveform, essential editing
and contextual controls remain accessible. The 1920x1200 layout gives the
waveform and metadata more space. These are layout/model checks, not physical
touchscreen validation. The current application snapshot does not expose a
preview-playhead acknowledgement, so preview state is not fabricated.

## Sound and Instrument

The Sound page follows the selected track and exposes the two production native
instrument types: `sample.main` and `synth.subtractive.v1`. Instrument changes
use `track.instrument-set.v1`. The synth panel is generated from authoritative
parameter descriptors and edits the selected track's stable instrument instance
through `instrument.instance-parameter-set.v1`; unsupported controls are never
invented. Parameters are grouped as oscillator, filter, envelope and output.

For sample instruments, the page displays the selected pad's playback mode,
tuning and ADSR settings and dispatches existing pad semantic actions. Detailed
waveform, region and slice editing stays on the Sample page. The Modulation
subview lists track-owned assignments and supports bounded depth, enable and
remove actions. The Presets subview opens the shared preset Browser, captures
the current instrument under a touch-entered name, and supports transactional
validate, prepare, apply and cancel. Capture freezes the stable source track
before the naming dialog opens.

## Mixer

The Mixer page is an independent `mixer_page.slint` component. It builds stable
track, group, auxiliary-return and master strips from copied `MixerState`
snapshots and never reads DSP objects or audio buffers. Selection, gain, pan,
mute, solo, aux sends, group levels and output routing use the existing
`mixer.*.v1` semantic actions. Eight-wide banking keeps the same component
usable at 1920x1200 and 1024x600. Peak and clip displays consume the mixer's
bounded non-real-time meter snapshot.

External FX rows show configured send/return pairs, wet level, return meters
and backend availability. The frontend does not infer extra physical outputs:
unsupported routes remain unavailable or produce the authoritative mixer
validation error. Complete external-loop remapping is deferred to FX/Setup.

## FX and modulation

`fx_page.slint` is an independent production page with Chain, Parameters,
Modulation, Macros and External FX subviews. `SlintFxPageState` copies stable
owner, effect, modulator, route and macro identities from `ApplicationState`;
the component never receives rack or graph runtime objects.

The Chain view selects track, group, aux or master owners and invokes the
existing create/insert/remove/delete/reorder/bypass actions. Parameters are
generated from native processor descriptors, including units, ranges and
automation/modulation eligibility. The Modulation view selects existing
sources, creates a route to the selected effect parameter, and edits route
depth, enable state and lifetime through graph actions. Macro values use the
performance-macro action, while External FX deliberately reuses the Mixer's
validated loop state and actions.

The Presets subview browses FX-chain presets and captures the selected track's
native chain. Group/aux/master FX capture, modulator creation and all
macro-assignment fields remain explicit unavailable states rather than UI-side
mutations. External loop pair and latency editing
remain semantic-API/Setup workflows; the page exposes availability and never
invents absent hardware channels.

## Browser and content management

`browser_page.slint` consumes `SlintBrowserPageState`; it never owns project,
sample or preset data. Projects, WAV samples, instrument presets and FX presets
are capability-backed categories. Listings are non-recursive, permission
errors are reported, unsupported files are filtered, and a control-side worker
publishes 128-row pages from bounded 1024-entry windows. Requests carry
generation IDs, so a slow result cannot replace a newer path; entries beyond
the former 8192 limit remain accessible. Ordering is deterministic inside an
unchanged window rather than falsely claiming a globally sorted snapshot while
a directory mutates. Filtering, sorting, parent navigation and refresh update
only Browser state.

Project open/save uses the project lifecycle service and dirty replacement
requires explicit confirmation. Loading a WAV targets the selected sample slot
and opens Sample only after dispatch through the immutable publication path.
Preset rows come from `PresetLibrary`; metadata includes type, compatibility
and missing-dependency count. Validation and prepared activation use the same
semantic actions and show their stable destination before activation. Save,
rename, duplicate, explicit update and confirmed delete use semantic operations
and the shared touch keyboard. **Export Portable** uses the existing
self-contained packaging action, writes adjacent to the current library and
rejects existing destinations. Arbitrary package-directory selection remains
deferred. Missing
assets can be relinked explicitly for
the prepared activation; stored package paths are not silently rewritten.

Directory and preset enumeration run away from both the UI and audio threads.
The single bounded worker accepts a superseding request, drops stale results,
and is joined on frontend shutdown. Recursive indexing, removable-media
watching and persistent multi-dependency preset-package repair remain deferred.

## Standalone text and file selection

`TouchKeyboard` is a shell-level modal shared by Browser, Sequencer, Sample and
Setup. Its temporary UTF-8 buffer supports insertion, code-point-safe cursor
movement/backspace, clear, case/symbol layers, confirm and cancel. Confirm
validates the operation and dispatches the authoritative semantic action;
cancel never mutates project state. Filenames reject path separators and the
special `.`/`..` values. Existing files require explicit confirmation.

Project open/save-as, new-project naming, sample selection, track/pattern
renaming, processing/recording export names and controller-profile save use the
shared Browser/keyboard workflow. Sample loading is initiated from Browser and
targets the already selected slot, avoiding raw absolute-path entry.

Missing project samples appear in the Browser inspector. The user explicitly
selects a missing identity and a candidate WAV before invoking the existing
transactional relink action. “Map this folder” proposes only
`selected-directory/original-filename`; it does not silently search by name or
perform an atomic multi-asset prefix rewrite.

## Current limits

This is a functional shell, not a replacement-complete frontend. Macro services
are represented by contextual mappings but do not yet have dedicated widgets.
Full arrangement clip movement and resizing remain deferred. The Sample
page uses the shared Browser instead of raw path entry, and processing-job
results use the explicit keyboard-named save/publish workflow.
Preset authoring and library mutation are available for existing version-1
scopes; group/aux/master capture, persistent repair of relinked packages and
arbitrary portable-export destinations remain deferred. Modulator-instance
creation and detailed graph editing remain incomplete.
Browser confirmation covers dirty project replacement, while a portable native
file picker remains deferred. Some arrangement activity
lacks a single authoritative active-object field and is shown as `Unavailable`
rather than inferred. Physical touch quality, accessibility and screenshot
validation still require display hardware; model tests remain headless.

## Setup and system configuration

`setup_page.slint` consumes `SlintSetupPageState` and is divided into Audio,
MIDI, Controllers, Preferences, Diagnostics and System subviews. The production
appliance supplies a copy-only runtime snapshot; Slint never receives an
`AudioDevice`, MIDI endpoint, controller session or mutable DSP object.

Audio device, channel-count and buffer changes are saved as requested appliance
preferences and marked **restart required**. Active negotiated values remain
separate. NEUROGENIC stays fixed at 48 kHz and the page offers no engine-rate
selector. Fullscreen and UI scale are persistent next-start preferences.

MIDI clock source changes use `midi.clock-source-set.v1`. Controller MIDI learn
and `.ngc` profile save go through synchronized `ControllerCoordinator`
operations. Ordinary musical MIDI routing stays independent. The initial
mapping inspector can re-learn a physical MIDI message for an existing logical
profile control; semantic binding creation/removal remains a profile-file
workflow.

Diagnostics present existing bounded callback-load and backend-XRUN telemetry;
unavailable metrics stay visibly unavailable. Graceful exit uses the same
dirty-project policy as window close. No privileged system operation is exposed.

The eight pages now cover Performance, Sequencer, Sample, Sound, Mixer, FX,
Browser and Setup. A touchscreen keyboard, native file picker, safe live audio
device replacement, full MIDI route editing and graphical controller-layout
editing remain deferred. Styling remains provisional.

## Recording and processing workflows

The global Record control opens explicit mode, source, destination and timing
configuration. `RecordingWorkflowCoordinator` composes existing external,
resampling, live-loop, arrangement and performance-capture actions; it does not
own a recorder. The Sample page exposes processing progress, cancellation,
explicit WAV save and explicit destination publication, and only offers the
published result after immutable-version acknowledgement.

Live-loop mode lists authoritative stable-ID sessions and displays the active
pass, waiting/recording/finalizing state, loop iteration and errors. Initial
capture, overdub, replacement, cancellation, float-WAV export and confirmed
clear use the shared recording coordinator. Closing the modal is presentation
only and never cancels a pass. Reopening reconstructs the current state from
the application snapshot. Generated-component tests exercise create/arm,
selection and cancellation and render the modal at 1920x1200 and 1024x600.

The `slint-production-build-and-test` CI job configures pinned Slint 1.19,
compiles generated components, links the production appliance and runs the
Slint-enabled CTest suite. Headless builds remain independent. Rendered UI
interaction testing remains Task 082.

## Incremental publication and generated-component validation

Task 082 separates structural rebuilds from transport, meter, playhead,
recording/processing and parameter telemetry. Stable Slint models update by row
when shape is unchanged, and inactive page models are not republished for
telemetry-only refreshes. Page activation performs a full authoritative refresh.
See [SLINT_FRONTEND_PERFORMANCE.md](SLINT_FRONTEND_PERFORMANCE.md) for commands,
measurements and exact coverage.

Before appliance release, manually verify at 1920x1200 and 1024x600: touch
activation; scrolling to every essential action; focus/back behavior; recording
confirmation/cancellation; contextual labels against the physical controller;
clipping; and readable meters/playheads. Repeat mouse-only and touchscreen-only.
Automated software rendering is not physical touchscreen validation.

Task 095 adds generated Undo/Redo callbacks, authoritative arrangement-state
round trips and structured geometry checks for actual shell strips at both
resolutions. Slint 1.19's offscreen C++ integration here has no reliable public
coordinate-level pointer injection; generated callbacks, structured layout,
software rendering and physical input are separate evidence categories.

## Context banks and performance assignments

The shell displays the authoritative context bank beside the eight provisional
encoder labels and provides explicit previous/next bank controls. The lower
function labels are copied with their typed bound arguments; invoking the Slint
label and invoking the corresponding physical context control therefore use
the same semantic command.

Performance pads use persisted logical-position assignments rather than the
first sixteen sorted launch slots. Unassigned positions are visibly
unavailable, unrelated slot creation cannot reorder a surface, and assignment
edits use `performance.pad-assign.v1`/`performance.pad-clear.v1`. The generated
component exposes assignment callbacks for the compact editor integration.

Setup lists discovered semantic actions and parameters as mapping targets and
applies the selected target through the coordinator-facing profile service.
Opaque target IDs are not the primary UI. MIDI learn remains available for
source capture. Complex typed action-argument editing and modal physical focus
remain intentionally touch-assisted in this iteration.

The current shell does not yet implement the complete V2 screen contract. V2
requires eight shifted static-page labels at the top, a right-side 2×4 encoder
field region and eight shifted function labels at the bottom. Existing shared
models and callbacks are reusable, but current placement and primary/secondary
fallback are not the locked interaction.

The shell now publishes distinct focus, navigation scope, DATA role and active
shared modal state. Browser scrolling and representative Sequencer destructive
confirmation consume physical requests. Generated tests verify publication and
focus restoration; complete assignment/profile traversal remains Task 097B.
## Task 097F generated authoring

The generated Setup page exposes profile lifecycle and recovery callbacks plus
a descriptor-sized typed-argument model. Performance uses the same dynamic
argument representation. Generated acceptance checks that more than four
fields are not truncated; essential forms remain scrollable at both reference
resolutions. Coordinate-driven touch and physical hardware remain NOT RUN.

Track rows receive explicit solo, recording-arm, and effective-audibility
fields in addition to mute. Generated callbacks and rendered structure remain
separate evidence from simulated protocol input and physical validation.
# Task 098C presentation

The production shell publishes repeat active state, straight/triplet division,
and live-erase activity at both supported resolutions. These are projections of
application/engine authority, not frontend-owned musical state.
## Generic FX catalogue and mixed chains

Task 101C3 makes the generated FX catalogue registry-driven while retaining
legacy production entries during migration. Experimental generic effects use
the shared `device.effect-insert.v1` operation and the same descriptor pages as
the controller. Native and generic positions are authored independently and
presented as one track chain. The structural fingerprint includes generic graph
and inventory revisions, so callback acknowledgement refreshes the generated
component rather than leaving stale presentation state.

Task 101D production effects use that same registry insertion and common
descriptor panel. Stable routing ownership exposes track, group, auxiliary and
master chains without device-specific panels. Legacy entries are shown only
when a compatibility chain could not be migrated safely.
