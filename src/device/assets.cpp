#include "neurogenic/device/assets.hpp"
#include <algorithm>
#include <set>

namespace neurogenic {

bool PreparedDeviceAssets::prepare(
    std::span<const PreparedSampleAsset> assets, std::uint32_t sample_rate,
    std::string &error) {
    if (!sample_rate || assets.size() > maximum_assets) {
        error = "invalid prepared device asset capacity";
        return false;
    }
    std::set<std::uint64_t> identities;
    for (const auto &asset : assets) {
        const auto *sample = asset.sample();
        if (!asset.asset.value || !asset.version || !sample ||
            !identities.insert(asset.asset.value).second ||
            sample->sample_rate != sample_rate ||
            (sample->channels != 1 && sample->channels != 2) ||
            sample->interleaved.empty() ||
            sample->interleaved.size() % sample->channels != 0) {
            error = "invalid or duplicate prepared sample asset";
            return false;
        }
    }
    std::copy(assets.begin(), assets.end(), assets_.begin());
    count_ = assets.size();
    error.clear();
    return true;
}

const PreparedSampleAsset *PreparedDeviceAssets::find(
    DeviceAssetId identity) const noexcept {
    for (std::size_t index = 0; index < count_; ++index)
        if (assets_[index].asset == identity) return &assets_[index];
    return nullptr;
}

} // namespace neurogenic
