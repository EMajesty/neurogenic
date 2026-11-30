# Source-level device SDK

The provisional SDK is a C++20 source-integration contract. It re-exports the
production registry, descriptor, lifecycle, timed-event, NDS2 state and prepared
asset types through `<neurogenic/sdk/device.hpp>`; it is not a binary ABI.

## Start a device

Install NEUROGENIC, copy
`share/neurogenic/sdk/templates/device_project`, then configure with:

```sh
cmake -S . -B build -DNeurogenicDeviceSDK_DIR=/prefix/lib/cmake/NeurogenicDeviceSDK
cmake --build build
```

The target is `Neurogenic::neurogenic_device_sdk`. Implement
`sdk::Processor`, declare a stable namespaced type ID and descriptors, and
provide an explicit registrar. Integrate source with:

```sh
cmake -S /path/to/neurogenic -B host-build \
  -DNEUROGENIC_DEVICE_EXTENSION_SOURCES=/device/device.cpp \
  -DNEUROGENIC_DEVICE_EXTENSION_REGISTRARS=register_my_device
```

The generated registrar calls the function before generic presentation
discovery. No static constructor, enum, UI panel, controller map, or engine
dispatch branch is required. Multiple entries use CMake semicolon lists.

Preparation, capture/migration, registration and destruction run on the control
thread. `activate`, `process`, `reset`, and `deactivate` are bounded callback
operations: no allocation, locks, I/O, discovery, logging, exceptions, or
destruction. Devices receive preallocated stereo spans, ordered events,
transport state and stable numeric instance identity; they do not schedule.

`sdk/examples` contains a balance effect, an eight-voice oscillator and a
prepared-asset player. `neurogenic-device-validator` checks metadata, state and
the dependency-free TOML handoff manifest. `neurogenic-offline-renderer
output.wav` uses deliberately non-divisible 127-frame blocks.

Compiled descriptors are authoritative. TOML is build/distribution metadata;
the validator rejects SDK/type disagreements. Dynamic loading is unsupported.

Task 103's experimental granular reference is the first substantial external-
style SDK consumer. It uses the same lifecycle, timed events, descriptors and
prepared assets; see [`GRANULAR_DSP.md`](GRANULAR_DSP.md).
