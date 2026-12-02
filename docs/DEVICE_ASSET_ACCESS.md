# Prepared device asset access

`neurogenic::sdk::PreparedAssets` and `PreparedAsset` are supported aliases for
this immutable contract. The asset example demonstrates retained ownership;
filesystem lookup remains outside processing.

`DevicePrepareSpecification::prepared_assets` supplies an optional immutable
table during control-thread preparation. A processor copies/retains the bounded
owners it needs; the pointer itself is never persisted or used for discovery in
the callback.

Task 101F introduces `PreparedDeviceAssets`, the bounded source-level contract
for immutable sample data consumed by devices. Asset discovery and validation
occur on the control thread. Each entry contains a stable numeric asset ID, an
explicit version and a shared immutable `Sample` owner. Callback code receives
only the prepared view and performs a bounded numeric lookup across at most 32
entries; it performs no filesystem access, string resolution or allocation.

The owner is held by prepared/active graph resources and is destroyed only when
those resources are reclaimed on the control thread. A device must not retain a
bare pointer beyond that ownership lifetime. Existing sampler voices continue
to use AudioEngine's sample-version slots: retiring versions remain available
until every old voice ends, then the control thread reclaims them. This existing
path is the production proof of immutable replacement semantics.

Missing, duplicate, empty, malformed, wrong-rate and over-capacity assets are
rejected during preparation. Project files persist stable asset references, not
PCM pointers or prepared views.

TEST-003A adds the production authoring boundary for sample-backed generic
slots. `device.asset-assign.v1` addresses a stable device instance and stable
descriptor requirement such as `cloud-a.sample`; `device.asset-clear.v1`
retains the positional slot with a zero/unassigned identity so clearing A never
shifts B. Project sample slot N is encoded as `DeviceAssetId(N+1)`, leaving zero
for unassigned. Assignment validates the current immutable publication,
prepares a coherent graph transaction, participates in unified history and
dirty state, and survives save/reopen. Missing publications remain preserved
and locally silent until recoverable; no PCM owner or filesystem path enters
the callback.

## Volatile rolling capture

`granular::RollingCapture` is a mutable producer and is not itself a prepared
immutable asset. A selected history range is copied incrementally into a
preallocated bank and becomes eligible for device/sample publication only
after completion. The published `shared_ptr<const Sample>` is an ordinary
bounded immutable version; active consumers may retain it while capture and
later replacements continue. Transient history is never serialized or exposed
as a persistent raw pointer. Task 104C2 publishes completed versions through
the application capture service. Volatile identities can bind to Cloud A/B but
cannot be saved. Explicit commit publishes the immutable owner through
`SampleManager`; repeated observation is read-only and old consumers survive
replacement.
