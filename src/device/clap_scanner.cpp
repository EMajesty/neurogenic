#include <clap/clap.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <dlfcn.h>

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    void *module = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!module) return 3;
    const auto *entry = static_cast<const clap_plugin_entry_t *>(dlsym(module, "clap_entry"));
    if (!entry || entry->clap_version.major != 1 || entry->clap_version.minor > 2 || !entry->init(argv[1])) { dlclose(module); return 4; }
    const auto *factory = static_cast<const clap_plugin_factory_t *>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    bool ok = factory != nullptr;
    const auto count = ok ? std::min<std::uint32_t>(factory->get_plugin_count(factory), 256U) : 0U;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto *d = factory->get_plugin_descriptor(factory, i);
        if (!d || d->clap_version.major != 1 || d->clap_version.minor > 2 || !d->id || !d->name || !d->version ||
            std::strlen(d->id) > 512 || std::strlen(d->name) > 512 || std::strlen(d->version) > 128) { ok = false; break; }
        std::printf("CLAP1\t%s\t%s\t%s\t%s\t%u.%u.%u\n", d->id, d->name,
                    d->vendor ? d->vendor : "", d->version,
                    d->clap_version.major, d->clap_version.minor, d->clap_version.revision);
    }
    entry->deinit(); dlclose(module); return ok ? 0 : 5;
}
