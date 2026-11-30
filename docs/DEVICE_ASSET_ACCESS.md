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
PCM pointers or prepared views. Future granular and rolling-buffer devices may
consume this contract, but Task 101F adds no granular processing.
