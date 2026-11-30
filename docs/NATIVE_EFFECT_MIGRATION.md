# Production native effect migration

Task 101D moves Gain, Low-pass Filter, Saturation and Stereo Delay behind the
common `DeviceProcessor` lifecycle without changing their DSP equations. Their
canonical type IDs remain `native.gain.v1`, `native.low-pass.v1`,
`native.saturation.v1` and `native.stereo-delay.v1`.

## Processing and routing

Each descriptor now owns a functional source factory and the common stable
parameter inventory. A common `wet` parameter represents the legacy instance
wet/dry stage; the delay and saturation devices retain their existing internal
mix parameters as distinct authored controls. Delay storage is allocated in
`prepare()` and reset without allocation in the callback.

Authored instances carry a stable routing scope and routing ID:

- track: after the track source/instrument and before pan, fader, mute/solo and
  sends;
- group: after group summing and before group pan/fader and sends;
- auxiliary: after send summing and before the existing auxiliary processor,
  return gain and output routing;
- master: after master gain and before the remaining global processor path.

The mixer remains the routing authority. `PreparedDeviceGraph` is invoked at
those existing mixer boundaries; it does not introduce another mixer. During
compatibility coexistence the established Task 101C3 order is generic effects
first, then the legacy chain. Task 101E corrects the contradictory Task 101D
wording rather than silently changing saved mixed-project playback. A
successfully migrated chain is removed from the legacy rack, so audio is
processed once.

## Compatibility migration

`devices.ngd` version 2 persists routing scope and identity. Version 1 remains
readable and maps its track field to track routing. Loading an older project
converts each unambiguously owned native effect to identity-owned NDS2 state,
preserving type, parameter values, wet, bypass/enabled state, order and scope.
Device instance IDs prefer the old effect ID and are deterministically moved
only to avoid a collision.

Legacy `fx.<instance>.<numeric-parameter>` automation and lock destinations,
macro assignment strings, and numeric modulation destinations are rewritten to
`device.<instance>.<stable-parameter>`. Re-saving writes the generic graph and
an empty migrated rack, so reopening is idempotent.

An old project that deliberately references one mutable effect instance from
more than one chain is not auto-split. It remains on `NativeEffectRack`, because
duplicating it would change shared filter/delay state and make one old
automation destination ambiguous. Routing Scene mixer snapshots and legacy FX
presets also retain their compatibility decoder until a later Scene/preset
state migration can preserve those ownership semantics exactly.

## Runtime and real-time policy

Factory construction, descriptor resolution, state validation and delay-buffer
allocation occur on the control thread. Activation, processing, timed parameter
events, bypass and reset are bounded and allocation-free. Bypass consumes
controls without advancing delay/filter state, matching the legacy rack. Graph retirement and
processor destruction remain control-thread work. The shared block event limit
remains 256; overflow is reported by the existing engine diagnostics and is
never resolved by dropping a required note release inside an effect.

Structural graph edits still prepare complete replacement resources. Task 101E
adds a callback-bounded ownership swap for strictly compatible instances, so an
unrelated edit preserves an active migrated delay tail without shared mutable
ownership or callback destruction. Ordinary parameter changes and timed
automation do not rebuild the graph. Removing, incompatibly replacing,
resetting or PANIC-resetting an effect ends its tail.

## Acceptance boundary

The deterministic lifecycle test compares every migrated factory against the
unchanged legacy rack for stereo impulse/sine input, representative non-default
values, outer wet/dry and callback sizes 1, 7, 31 and 64. Additional routing
fixtures address all four stable scopes. Existing application history,
descriptor-generated Slint pages and Reference Controller parameter/RGB paths
operate on the same common descriptors.

The old enum, rack decoder and legacy actions remain compatibility mechanisms,
not the preferred authoring path. They must not be removed until routing Scene
and preset migration, shared-instance policy, and seamless runtime transfer are
resolved with deterministic evidence.
