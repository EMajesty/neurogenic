# AGENTS.md

- Use C++20 and CMake. Keep engine state independent of UI and hardware.
- Keep file I/O, allocation, locks, logging, Lua, and blocking work out of audio callbacks.
- Publish live samples as immutable bounded versions. Audio callbacks may mark
  versions retired but must never destroy them; reclamation belongs to a
  non-audio thread, and active voices must retain valid old sample data.
- Keep frontend sample metadata callback-acknowledged: active fields describe
  the audio-active version, pending fields describe the newest command, and an
  older completion must never overwrite a newer revision's visible state.
- Put editing, generation, mutation, validation, revisions, and observable
  state in reusable C++ application services. Lua is a thin client adapter;
  hardware, UI, MIDI, and remote operations must not require Lua execution.
- Route controller inputs through stable semantic actions or parameters and
  expose copied revisioned state. Adapters must not mutate engine internals or
  encode a particular physical layout in the core.
- Use integer musical time and deterministic offline tests.
- Put audio/MIDI/platform details behind narrow adapters.
- Preserve dependency pins, licenses, notices, and stable external identifiers.
- Keep portable x86_64/AArch64 implementations as the baseline. Do not add
  `-march=native`, AVX/AVX2 requirements, or unconditional ISA-specific code;
  optimized paths require feature selection and a portable fallback.
- Distinguish host tests from physical audio/MIDI hardware tests.
- Do not rely on a global `LD_LIBRARY_PATH` for Nix runtime dependencies; retain
  required ELF dependencies and verify they resolve in a clean environment.
- Before committing build, backend, or Nix changes, run the dependency-enabled
  preset build and CTest suite, `nix build`, `nix flake check`, and the explicit
  headless device-enumeration smoke test. Report any command that was not run.
- For every behavioral bug fix, add a deterministic regression test. Before any
  commit, run the dependency-enabled build and CTest suite plus the ASan/UBSan
  preset where supported. Fix known failures; never knowingly commit one.
- Run `nix build`, `nix flake check`, and the headless smoke test before every
  commit that changes C++, CMake, dependencies, adapters, Nix, or CI. Only defer
  tests requiring physical hardware or subjective listening, and document them.

## Validated development build workflow

- Use `build/105d-dev` for dependency-enabled development builds and serial CTest.
- Use `build/109a-slint` for the integrated Slint frontend. It is the current
  validated fresh-tree configuration and links the current application.
- Use `build/105d-sanitize` for focused sanitizer checks where available.
- `build/105e-slint` is retained as historical build output, but is no longer
  the default frontend validation tree because stale Slint/Cargo byproducts
  made its dependency state non-reproducible.
- If an established tree becomes invalid, create a fresh equivalent tree rather
  than masking failures. The reproducible 109A configuration is:

  ```sh
  cmake -S . -B build/<milestone>-slint -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DNEUROGENIC_ENABLE_CLAP=ON \
    -DNEUROGENIC_ENABLE_GUI=ON \
    -DNEUROGENIC_ENABLE_SLINT=ON \
    -DNEUROGENIC_FETCH_DEPENDENCIES=ON \
    -DNEUROGENIC_BUILD_TESTS=OFF \
    -DNEUROGENIC_BUILD_SDK_TOOLS=ON \
    -DFETCHCONTENT_SOURCE_DIR_CORROSION=$PWD/build/slint/_deps/corrosion-src \
    -DFETCHCONTENT_SOURCE_DIR_SLINT=$PWD/build/slint/_deps/slint-src \
    -DFETCHCONTENT_SOURCE_DIR_MINIAUDIO=$PWD/build/dev/_deps/miniaudio-src \
    -DFETCHCONTENT_SOURCE_DIR_LIBREMIDI=$PWD/build/dev/_deps/libremidi-src \
    -DFETCHCONTENT_SOURCE_DIR_LUA=$PWD/build/dev/_deps/lua-src \
    -DFETCHCONTENT_SOURCE_DIR_SOL2=$PWD/build/dev/_deps/sol2-src
  cmake --build build/<milestone>-slint --parallel 4
  ```

- Limit compilation to four concurrent jobs and run CTest serially. Reuse
  cached dependency sources.
- Do not attempt full Nix builds inside the restricted Codex sandbox.
