#pragma once
#include "neurogenic/sdk/device.hpp"

inline constexpr std::string_view neurogenic_granular_reference_type =
    "org.neurogenic.experimental.granular-reference.v1";

bool register_neurogenic_granular_reference(neurogenic::DeviceRegistry &,
                                             std::string &);
