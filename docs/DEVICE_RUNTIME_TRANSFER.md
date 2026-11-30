# Prepared device runtime transfer

Task 101E adds bounded ownership transfer between a retiring prepared graph and
its replacement. It preserves mutable DSP state without shared ownership and
without copying delay lines or synth voice pools in the audio callback.

## Compatibility contract

A runtime processor is transferable only when all of these authored and
prepared properties match:

- stable instance and device type identity;
- implementation and state-format versions;
- sample rate, maximum block size and event capacity;
- audio port configuration, category, track and routing identity;
- parameter, asset and opaque state.

Numeric identity alone is never sufficient. Parameter changes normally arrive
through bounded device events and therefore do not rebuild a graph. A graph
replacement containing different authored state prepares a fresh processor
rather than applying stale prepared values to a live processor.

## Activation and ownership

Preparation still constructs a complete replacement graph on the control
thread. At acknowledged callback activation, each compatible `unique_ptr` is
swapped with the corresponding prepared processor. The replacement graph then
owns the live processor; the retiring graph owns the unused freshly prepared
processor. Transferred processors are not activated twice. The retiring graph
is marked by the callback and deactivated, reclaimed and destroyed only by the
control thread.

Task 101F precomputes compatibility on the control thread. Activation validates
an expected source graph generation plus bounded numeric entry/instance IDs.
The operation is bounded by the 16-instance prepared graph limit and performs
no allocation, destruction, locking, discovery, persistent string lookup or
parameter/asset/opaque-state comparison.
Cancellation before activation performs no transfer. Project-generation
validation remains the prepared-transaction admission and activation guard.
PANIC resets the active graph and deliberately ends retained voices and tails.

## Demonstrated semantics

Deterministic fixtures compare replacement rendering with an uninterrupted
reference. A compatible Stereo Delay retains its feedback buffer across an
unrelated graph edit. A compatible production subtractive synth retains active
voices, oscillator phase, envelopes, filter history, voice age and note
ownership. Explicit removal, incompatible replacement, project replacement or
PANIC may reset the affected processor.
