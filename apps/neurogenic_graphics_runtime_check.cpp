#include <dlfcn.h>
#include <iostream>
#include <string>
#include <string_view>

namespace {
bool check(std::string_view name) {
    dlerror();
    void *library = dlopen(std::string(name).c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        const auto *error = dlerror();
        std::cerr << "graphics runtime unavailable: " << name << ": "
                  << (error ? error : "unknown loader error") << '\n';
        return false;
    }
    std::cout << "graphics runtime resolved: " << name << '\n';
    dlclose(library);
    return true;
}
} // namespace

int main() {
    // Resolution-only probe: no DRM device is opened and no EGL display is
    // initialized. Slint/glutin load these libraries dynamically at runtime.
    return check("libEGL.so.1") && check("libgbm.so.1") ? 0 : 1;
}
