#include "neurogenic/ui/slint_adapter.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}
}

int main() {
    using neurogenic::SlintBackendCapabilities;
    std::string error;
    const SlintBackendCapabilities desktop{true, false, false};
    const SlintBackendCapabilities kms_software{false, true, false};
    const SlintBackendCapabilities kms_all{false, true, true};

    require(!neurogenic::slint_frontend_preflight(
                {}, false, false, false, desktop, error),
            "desktop default must require a display");
    require(error.find("Wayland or X11") != std::string::npos,
            "desktop diagnostic must identify missing display services");
    require(neurogenic::slint_frontend_preflight(
                "winit", false, true, false, desktop, error),
            "desktop backend with X11 must pass");
    require(neurogenic::slint_frontend_preflight(
                "linuxkms-software", false, false, false,
                kms_software, error),
            "compiled LinuxKMS software must not require desktop variables");
    require(neurogenic::slint_frontend_preflight(
                "linuxkms-femtovg", false, false, false, kms_all, error),
            "compiled LinuxKMS FemtoVG must not require desktop variables");
    require(neurogenic::slint_frontend_preflight(
                "linuxkms", false, false, false, kms_all, error),
            "pinned Slint bare LinuxKMS selector remains supported");
    require(neurogenic::slint_frontend_preflight(
                "winit-skia", true, false, false, desktop, error),
            "desktop renderer-qualified selectors remain supported");
    require(neurogenic::slint_frontend_preflight(
                {}, false, false, false, kms_software, error),
            "a LinuxKMS-only build may use its compiled default backend");
    require(!neurogenic::slint_frontend_preflight(
                "linuxkms-software", false, false, false, desktop, error),
            "desktop build must reject LinuxKMS selection");
    require(error.find("not supported by this build") != std::string::npos,
            "unsupported backend diagnostic missing");
    require(!neurogenic::slint_frontend_preflight(
                "linuxkms-femtovg", false, false, false,
                kms_software, error),
            "software-only KMS build must reject FemtoVG selection");
    require(!neurogenic::slint_frontend_preflight(
                "qt", true, true, false, desktop, error),
            "uncompiled backend selection must be rejected");
    require(neurogenic::slint_frontend_preflight(
                "unsupported-test-backend", false, false, true, {}, error),
            "interaction-test backend must preserve its explicit platform");

    std::cout << "neurogenic.slint-frontend-preflight-tests.v1 passed\n";
}
