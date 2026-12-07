# Third-party notices

No third-party source is vendored in this tree. Optional dependencies are
downloaded from their upstream projects at the pins in
`cmake/Dependencies.cmake` and retain their upstream notices.

Task 105A vendors the official free-audio/clap 1.2.6 header tree under
`third_party/clap`, with its MIT license and source archive hash recorded in
`third_party/clap/README.md`. It is compiled only with the opt-in CLAP build.

- miniaudio: David Reid, public domain or MIT No Attribution.
- libremidi: its contributors, BSD-2-Clause and MIT components.
- Lua 5.4: Lua.org, PUC-Rio, MIT.
- sol2: its contributors, MIT.
- SDL3: Sam Lantinga and contributors, zlib license; optional and supplied by
  the pinned nixpkgs input.
- Airwindows: Copyright 2018 Chris Johnson, MIT. Exact DSP source is not yet
  imported; the local integration point is original NEUROGENIC code.
