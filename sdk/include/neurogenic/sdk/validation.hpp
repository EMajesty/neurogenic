#pragma once
#include "neurogenic/sdk/device.hpp"
namespace neurogenic::sdk {
struct ValidationReport { bool valid{}; std::string message; };
[[nodiscard]] ValidationReport validate(const Descriptor &,
                                        const ResourceDeclaration & = {});
} // namespace neurogenic::sdk
