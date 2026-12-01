# Virtual test peripherals

TEST-002 adds test-only adapters around production controller and MIDI
boundaries. They are linked through `neurogenic_test_support`; appliance builds
do not depend on them.

## Reference Controller V2

`VirtualReferenceController` owns the production `ControllerHost` and
`ReferenceV2FirmwareSimulator`. HELLO, capabilities, inventory, input-state,
button, encoder, heartbeat and LED feedback pass through production packet
encoding and frame decoding. The adapter never invokes an action directly.

The baseline personality negotiates protocol 1.3. Protocol 1.4 personalities
independently advertise contextual encoder pushes and RGB feedback. Typed
operations cover connect, reconnect, press/release/tap, encoder rotation,
optional encoder push and input-state synchronization.

`ControllerFaultPlan` provides bounded deterministic fragmentation,
duplication, drop and CRC corruption. Explicit packets cover stale generation,
sequence gaps and unknown messages. The exact delivered bytes remain available
for failure artifacts. LED_RENDER feedback is selected by canonical wire ID.

Inventory comes from production `reference_v2_wire_controls()`. The locked
layout remains eight page buttons above the display, F1–F8 below, P1–P8 at
right in two columns/four rows, DATA/navigation at left, editing lower-left,
transport lower-right and sixteen pads in two rows of eight.

## MIDI

`VirtualMidiEndpoint` submits bounded 1–3 byte `MidiMessage` values through the
production `MidiMapper`. It supports notes (including note-on velocity
zero), control change, pitch bend, clock, Start, Continue and Stop. Logical port
and endpoint identity model independent sources. Output observation drains the
production `MidiOutputScheduler`.

This is the message boundary of the platform MIDI backend. ALSA/libremidi
supplies already framed messages; NEUROGENIC has no second Standard MIDI byte
parser. These tests therefore prove message validation, queueing, routing,
ownership and clock handling, not ALSA parsing or physical transport.

## Timing, faults and evidence

Delivery is explicit and reproducibly ordered. Packet timestamps and fixture
audio frames are retained, and the real engine advances with regular or
irregular callback partitions. No wall-clock sleep is used. Zero-size fragments
and delivery beyond the configured byte budget are rejected.

```cpp
ApplicationFixture fixture({.callback_partitions = {31, 7, 64}});
VirtualReferenceController controller(
    fixture, ReferenceV2Personality::push_and_rgb);
std::string error;
scenario.require(controller.connect(error), "controller connect", {}, error);
scenario.require(controller.tap("page.4", error), "Sound page", {}, error);
fixture.process_control_cycle();

VirtualMidiEndpoint keyboard(fixture, 1, "keyboard-a");
scenario.require(keyboard.connect(error), "MIDI connect", {}, error);
scenario.require(keyboard.note_on(0, 60, 100, 1'000, error),
                 "MIDI note-on", {}, error);
auto pcm = fixture.advance_frames(256);
```

The commit suite covers baseline and optional negotiation, semantic dispatch,
feedback, fragmented stale frames, CRC rejection, reconnectable MIDI endpoints,
multiple source identities and external clock transport.

The application startup wiring is mirrored exactly: each virtual MIDI endpoint
feeds a production `MidiMapper`; its raw handler queues the packet to the
application/engine and its note-event handler drives the selected native synth
path. This is what makes the note scenarios audible while retaining clock,
routing and recording capture through the raw handler.

PTY `ControllerSerialTransport`, optional ALSA virtual endpoints and extended
stress remain environment-dependent groups. PTY evidence is not USB CDC
acceptance; ALSA virtual ports are not physical MIDI acceptance. Future
cross-repository firmware tests must use versioned wire contracts or pinned
neurogenic-control artifacts rather than copying firmware here.
