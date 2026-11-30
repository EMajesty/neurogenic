#pragma once

#include "neurogenic/audio/sample.hpp"
#include "neurogenic/device/registry.hpp"
#include <array>
#include <memory>
#include <span>
#include <string>

namespace neurogenic {

// Control-thread prepared immutable asset reference. The shared owner lives in
// prepared/active graph resources and is therefore retired off the callback;
// callback consumers receive only this stable view.
struct PreparedSampleAsset {
    DeviceAssetId asset;
    std::uint64_t version{};
    std::shared_ptr<const Sample> owner;

    [[nodiscard]] const Sample *sample() const noexcept { return owner.get(); }
};

class PreparedDeviceAssets {
  public:
    static constexpr std::size_t maximum_assets = 32;

    bool prepare(std::span<const PreparedSampleAsset> assets,
                 std::uint32_t sample_rate, std::string &error);
    [[nodiscard]] const PreparedSampleAsset *find(DeviceAssetId) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return count_; }

  private:
    std::array<PreparedSampleAsset, maximum_assets> assets_{};
    std::size_t count_{};
};

} // namespace neurogenic
