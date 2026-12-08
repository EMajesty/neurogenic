cmake_minimum_required(VERSION 3.22)
project(neurogenic VERSION 0.1.0 LANGUAGES C CXX)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(NEUROGENIC_BUILD_COMMIT "" CACHE STRING "Source commit recorded in diagnostics")
if(NOT NEUROGENIC_BUILD_COMMIT)
  execute_process(COMMAND git rev-parse --short=12 HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE NEUROGENIC_BUILD_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
endif()
if(NOT NEUROGENIC_BUILD_COMMIT)
  set(NEUROGENIC_BUILD_COMMIT "unknown")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(NEUROGENIC_FETCH_DEPENDENCIES "Fetch pinned audio, MIDI, Lua and sol2 dependencies" OFF)
option(NEUROGENIC_BUILD_TESTS "Build tests" ON)
option(NEUROGENIC_BUILD_SDK_TOOLS "Build source SDK examples and tools" ON)
option(NEUROGENIC_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(NEUROGENIC_ENABLE_GUI "Build the optional SDL3 graphical frontend" ON)
option(NEUROGENIC_ENABLE_SLINT "Build the optional Slint graphical frontend" OFF)
option(NEUROGENIC_ENABLE_CLAP "Build the opt-in CLAP scanner and prepared adapter" OFF)
option(NEUROGENIC_ENABLE_SLINT_LINUXKMS
  "Enable Slint's LinuxKMS backend with libseat/libinput and software/FemtoVG renderers" OFF)
option(NEUROGENIC_ENABLE_SLINT_LINUXKMS_GPU
  "Include Slint's FemtoVG EGL/GBM renderer in the LinuxKMS build" ON)
set(NEUROGENIC_DEVICE_EXTENSION_SOURCES "" CACHE STRING
  "Semicolon-separated source files for source-linked SDK devices")
set(NEUROGENIC_DEVICE_EXTENSION_REGISTRARS "" CACHE STRING
  "Semicolon-separated C++ registrar symbols matching extension sources")

if(NEUROGENIC_ENABLE_SLINT_LINUXKMS)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "NEUROGENIC_ENABLE_SLINT_LINUXKMS requires Linux")
  endif()
  set(NEUROGENIC_ENABLE_SLINT ON CACHE BOOL "" FORCE)
  # These are the exact public options exported by pinned Slint 1.19.0. Set
  # them before FetchContent configures api/cpp; software is the deterministic
  # fallback and FemtoVG is the verified OpenGL/EGL renderer candidate.
  set(SLINT_FEATURE_BACKEND_LINUXKMS ON CACHE BOOL "" FORCE)
  set(SLINT_FEATURE_BACKEND_LINUXKMS_LIBSEAT ON CACHE BOOL "" FORCE)
  set(SLINT_FEATURE_BACKEND_LINUXKMS_LIBINPUT ON CACHE BOOL "" FORCE)
  set(SLINT_FEATURE_BACKEND_WINIT OFF CACHE BOOL "" FORCE)
  set(SLINT_FEATURE_RENDERER_SOFTWARE ON CACHE BOOL "" FORCE)
  set(SLINT_FEATURE_RENDERER_FEMTOVG
    ${NEUROGENIC_ENABLE_SLINT_LINUXKMS_GPU} CACHE BOOL "" FORCE)
endif()

if(NEUROGENIC_ENABLE_SANITIZERS)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
  else()
    message(FATAL_ERROR "NEUROGENIC_ENABLE_SANITIZERS requires GCC or Clang")
  endif()
endif()

include(cmake/Dependencies.cmake)
find_package(Threads REQUIRED)

add_library(neurogenic_granular STATIC src/dsp/granular.cpp
  src/dsp/granular_history.cpp)
target_include_directories(neurogenic_granular PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(neurogenic_granular PUBLIC cxx_std_20)
target_compile_options(neurogenic_granular PRIVATE -Wall -Wextra -Wpedantic)

set(NEUROGENIC_DEVICE_REGISTRAR_DECLARATIONS "")
set(NEUROGENIC_DEVICE_REGISTRAR_CALLS "")
foreach(registrar IN LISTS NEUROGENIC_DEVICE_EXTENSION_REGISTRARS)
  string(APPEND NEUROGENIC_DEVICE_REGISTRAR_DECLARATIONS
    "bool ${registrar}(neurogenic::DeviceRegistry &, std::string &);\n")
  string(APPEND NEUROGENIC_DEVICE_REGISTRAR_CALLS
    "  if (!${registrar}(registry, error)) return false;\n")
endforeach()
configure_file(cmake/device_extensions.cpp.in
  ${CMAKE_CURRENT_BINARY_DIR}/generated/device_extensions.cpp @ONLY)

add_library(neurogenic_engine STATIC
  src/application/control.cpp src/application/device_parameters.cpp src/application/assignment_picker.cpp src/application/controller.cpp src/application/controller_coordinator.cpp src/application/controller_profile_library.cpp src/application/controller_protocol.cpp src/application/controller_v2_protocol.cpp src/application/controller_session.cpp src/application/discovery.cpp src/application/input_gesture.cpp src/application/reference_controller.cpp src/application/parameter_binding.cpp src/application/lifecycle.cpp src/application/performance_macros.cpp src/application/recording_workflow.cpp src/application/tap_tempo.cpp
  src/audio/engine.cpp src/audio/live_loop.cpp src/audio/mixer.cpp src/audio/recording.cpp src/audio/sample.cpp src/audio/sample_analysis.cpp src/audio/sample_manager.cpp src/audio/sample_processing.cpp src/audio/slicing.cpp src/core/command.cpp src/core/control_dispatcher.cpp
  src/dsp/effect_chain.cpp src/dsp/modulation.cpp src/dsp/voice_modulation.cpp src/dsp/purest_gain.cpp src/dsp/processor.cpp src/dsp/parameter_destination.cpp src/dsp/time_stretch.cpp src/device/registry.cpp src/device/parameters.cpp src/device/lifecycle.cpp src/device/assets.cpp src/device/sdk_validation.cpp src/instrument/subtractive_synth.cpp src/midi/application_input.cpp src/midi/mapping.cpp src/midi/routing.cpp src/project/project.cpp src/project/preset.cpp
  src/diagnostics/hardware.cpp
  src/performance/monitor.cpp
  src/sequencer/scheduler.cpp src/sequencer/pattern_adapter.cpp src/scripting/runtime.cpp src/timeline/arrangement.cpp src/timeline/arrangement_recording.cpp src/timeline/edit.cpp src/timeline/io.cpp src/timeline/performance_launching.cpp src/timeline/playback.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/generated/device_extensions.cpp
  ${NEUROGENIC_DEVICE_EXTENSION_SOURCES})
if(NEUROGENIC_ENABLE_CLAP)
  target_sources(neurogenic_engine PRIVATE src/device/clap.cpp)
  target_compile_definitions(neurogenic_engine PRIVATE NEUROGENIC_ENABLE_CLAP_RUNTIME=1)
  target_include_directories(neurogenic_engine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include)
  target_link_libraries(neurogenic_engine PRIVATE ${CMAKE_DL_LIBS})
endif()
target_include_directories(neurogenic_engine PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/sdk/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_options(neurogenic_engine PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(neurogenic_engine PRIVATE
  NEUROGENIC_VERSION="${PROJECT_VERSION}"
  NEUROGENIC_COMMIT="${NEUROGENIC_BUILD_COMMIT}")
target_link_libraries(neurogenic_engine PUBLIC Threads::Threads neurogenic_granular)
if(NEUROGENIC_ENABLE_CLAP)
  add_executable(neurogenic_clap_scanner src/device/clap_scanner.cpp)
  target_include_directories(neurogenic_clap_scanner PRIVATE third_party/clap/include)
  target_link_libraries(neurogenic_clap_scanner PRIVATE ${CMAKE_DL_LIBS})
  set_target_properties(neurogenic_clap_scanner PROPERTIES OUTPUT_NAME neurogenic-clap-scanner)
endif()
add_library(neurogenic_device_sdk INTERFACE)
add_library(Neurogenic::DeviceSDK ALIAS neurogenic_device_sdk)
target_include_directories(neurogenic_device_sdk INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/sdk/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(neurogenic_device_sdk INTERFACE cxx_std_20)
target_link_libraries(neurogenic_device_sdk INTERFACE neurogenic_granular)

if(NEUROGENIC_BUILD_SDK_TOOLS)
  add_library(neurogenic_sdk_examples STATIC sdk/examples/example_devices.cpp
    sdk/examples/granular_reference.cpp)
  target_include_directories(neurogenic_sdk_examples PUBLIC sdk/examples)
  target_link_libraries(neurogenic_sdk_examples PUBLIC
    neurogenic_device_sdk neurogenic_engine)
  add_executable(neurogenic_device_validator sdk/tools/device_validator.cpp)
  target_link_libraries(neurogenic_device_validator PRIVATE neurogenic_sdk_examples)
  set_target_properties(neurogenic_device_validator PROPERTIES
    OUTPUT_NAME neurogenic-device-validator)
  add_executable(neurogenic_offline_renderer sdk/tools/offline_renderer.cpp)
  target_link_libraries(neurogenic_offline_renderer PRIVATE neurogenic_sdk_examples)
  set_target_properties(neurogenic_offline_renderer PROPERTIES
    OUTPUT_NAME neurogenic-offline-renderer)
endif()

add_library(neurogenic_gui STATIC src/ui/gui.cpp src/ui/sdl_backend.cpp)
target_include_directories(neurogenic_gui PUBLIC include)
target_link_libraries(neurogenic_gui PUBLIC neurogenic_engine)
target_compile_options(neurogenic_gui PRIVATE -Wall -Wextra -Wpedantic)
if(NEUROGENIC_ENABLE_GUI)
  find_package(SDL3 QUIET CONFIG)
  if(SDL3_FOUND)
    target_compile_definitions(neurogenic_gui PRIVATE NEUROGENIC_HAS_SDL3)
    target_link_libraries(neurogenic_gui PRIVATE SDL3::SDL3)
    message(STATUS "NEUROGENIC: SDL3 graphical frontend enabled")
  else()
    message(STATUS "NEUROGENIC: SDL3 not found; building GUI-unavailable stub")
  endif()
endif()

# The renderer-independent adapter is always available so headless builds test
# the same state/action bridge. Slint itself is resolved only when explicitly
# requested, keeping graphical dependencies out of headless configurations.
add_library(neurogenic_slint_adapter STATIC src/ui/slint_adapter.cpp)
target_include_directories(neurogenic_slint_adapter PUBLIC include)
target_link_libraries(neurogenic_slint_adapter PUBLIC neurogenic_engine)
target_compile_options(neurogenic_slint_adapter PRIVATE -Wall -Wextra -Wpedantic)
if(NEUROGENIC_ENABLE_SLINT)
  # Dependency-enabled builds deliberately use the pinned source declaration,
  # even if a prior install tree is nearby. This prevents an installed compiler
  # or config package from contaminating a subsequent reproducible build.
  if(NOT NEUROGENIC_FETCH_DEPENDENCIES)
    find_package(Slint 1.19.0 QUIET CONFIG)
  endif()
  if(NOT Slint_FOUND)
    include(FetchContent)
    FetchContent_Declare(Slint
      GIT_REPOSITORY https://github.com/slint-ui/slint.git
      GIT_TAG v1.19.0
      GIT_SHALLOW TRUE
      PATCH_COMMAND ${CMAKE_COMMAND}
        -DSLINT_SOURCE_DIR=<SOURCE_DIR>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/DisableSlintCompilerJemalloc.cmake
      SOURCE_SUBDIR api/cpp)
    FetchContent_MakeAvailable(Slint)
  endif()
  # FetchContent source builds accept an externally prepared host compiler but
  # do not create the imported compiler target/macro in that configuration.
  if(SLINT_COMPILER AND NOT TARGET Slint::slint-compiler)
    add_executable(Slint::slint-compiler IMPORTED GLOBAL)
    set_target_properties(Slint::slint-compiler PROPERTIES
      IMPORTED_LOCATION "${SLINT_COMPILER}")
    include("${slint_SOURCE_DIR}/api/cpp/cmake/SlintMacro.cmake")
  endif()
  add_library(neurogenic_slint_frontend STATIC src/ui/slint_frontend.cpp)
  target_include_directories(neurogenic_slint_frontend PUBLIC include)
  target_link_libraries(neurogenic_slint_frontend PUBLIC
    neurogenic_slint_adapter Slint::Slint)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
     NOT NEUROGENIC_ENABLE_SLINT_LINUXKMS)
    # Slint's winit backend loads this library dynamically. Retain it as an
    # ELF dependency so Nix records a clean RUNPATH; do not depend on a global
    # LD_LIBRARY_PATH in CI or the appliance.
    find_library(NEUROGENIC_XKBCOMMON_X11 xkbcommon-x11 REQUIRED)
    target_link_libraries(neurogenic_slint_frontend PRIVATE
      "-Wl,--no-as-needed" ${NEUROGENIC_XKBCOMMON_X11} "-Wl,--as-needed")
  endif()
  target_compile_options(neurogenic_slint_frontend PRIVATE
    -Wall -Wextra -Wpedantic)
  if(NEUROGENIC_ENABLE_SLINT_LINUXKMS)
    target_compile_definitions(neurogenic_slint_frontend PRIVATE
      NEUROGENIC_SLINT_LINUXKMS)
    if(NEUROGENIC_ENABLE_SLINT_LINUXKMS_GPU)
      target_compile_definitions(neurogenic_slint_frontend PRIVATE
        NEUROGENIC_SLINT_LINUXKMS_GPU)
    endif()
  endif()
  slint_target_sources(neurogenic_slint_frontend ui/slint/performance.slint
    EDITION 1.19)
  add_executable(neurogenic_slint apps/neurogenic_slint.cpp)
  target_link_libraries(neurogenic_slint PRIVATE neurogenic_slint_frontend)
  set_target_properties(neurogenic_slint PROPERTIES OUTPUT_NAME neurogenic-slint
    INSTALL_RPATH "$ORIGIN/../lib64;$ORIGIN/../lib")
  install(TARGETS neurogenic_slint RUNTIME DESTINATION bin)
  message(STATUS "NEUROGENIC: Slint 1.19 frontend enabled")
  if(NEUROGENIC_ENABLE_SLINT_LINUXKMS)
    if(NEUROGENIC_ENABLE_SLINT_LINUXKMS_GPU)
      message(STATUS "NEUROGENIC: Slint LinuxKMS enabled (software and FemtoVG renderers)")
    else()
      message(STATUS "NEUROGENIC: Slint LinuxKMS enabled (software renderer)")
    endif()
  endif()
else()
  target_sources(neurogenic_slint_adapter PRIVATE src/ui/slint_stub.cpp)
endif()

if(NEUROGENIC_FETCH_DEPENDENCIES)
  target_compile_definitions(neurogenic_engine PRIVATE NEUROGENIC_HAS_MINIAUDIO PUBLIC NEUROGENIC_HAS_LUA)
  target_link_libraries(neurogenic_engine PRIVATE neurogenic_miniaudio sol2::sol2 lua_static)
endif()

add_library(neurogenic_live STATIC src/audio/device.cpp src/midi/input.cpp src/midi/output.cpp)
target_include_directories(neurogenic_live PUBLIC include)
target_link_libraries(neurogenic_live PUBLIC neurogenic_engine)
if(NEUROGENIC_FETCH_DEPENDENCIES)
  target_compile_definitions(neurogenic_live PRIVATE NEUROGENIC_HAS_MINIAUDIO NEUROGENIC_HAS_LIBREMIDI)
  target_link_libraries(neurogenic_live PRIVATE neurogenic_miniaudio libremidi)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Retain ALSA as an ELF dependency so Nix records alsa-lib in RUNPATH.
    target_compile_definitions(neurogenic_live PRIVATE NEUROGENIC_HAS_ALSA)
    target_link_libraries(neurogenic_live PUBLIC ALSA::ALSA)
  endif()
endif()

add_executable(neurogenic apps/neurogenic.cpp)
target_link_libraries(neurogenic PRIVATE neurogenic_engine neurogenic_live neurogenic_gui
  neurogenic_slint_adapter)
if(NEUROGENIC_ENABLE_SLINT)
  target_link_libraries(neurogenic PRIVATE neurogenic_slint_frontend)
  set_target_properties(neurogenic PROPERTIES
    INSTALL_RPATH "$ORIGIN/../lib64;$ORIGIN/../lib")
endif()
add_executable(neurogenic_diagnostics apps/neurogenic_diagnostics.cpp)
target_link_libraries(neurogenic_diagnostics PRIVATE neurogenic_engine neurogenic_live neurogenic_gui)
set_target_properties(neurogenic_diagnostics PROPERTIES OUTPUT_NAME neurogenic-diagnostics)
add_executable(neurogenic_discovery apps/neurogenic_discovery.cpp)
target_link_libraries(neurogenic_discovery PRIVATE neurogenic_engine)
set_target_properties(neurogenic_discovery PROPERTIES OUTPUT_NAME neurogenic-discovery)
install(TARGETS neurogenic neurogenic_diagnostics neurogenic_discovery RUNTIME DESTINATION bin)
if(NEUROGENIC_BUILD_SDK_TOOLS)
  install(TARGETS neurogenic_device_validator neurogenic_offline_renderer
    RUNTIME DESTINATION bin)
endif()
install(TARGETS neurogenic_device_sdk neurogenic_granular
  EXPORT NeurogenicDeviceSDKTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/neurogenic DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY sdk/include/neurogenic DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
configure_package_config_file(cmake/NeurogenicDeviceSDKConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/NeurogenicDeviceSDKConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/NeurogenicDeviceSDK)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/NeurogenicDeviceSDKConfigVersion.cmake
  VERSION 0.1.0 COMPATIBILITY SameMajorVersion)
install(EXPORT NeurogenicDeviceSDKTargets NAMESPACE Neurogenic::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/NeurogenicDeviceSDK)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/NeurogenicDeviceSDKConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/NeurogenicDeviceSDKConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/NeurogenicDeviceSDK)
install(DIRECTORY sdk/examples sdk/templates
  DESTINATION ${CMAKE_INSTALL_DATADIR}/neurogenic/sdk)
set_target_properties(neurogenic neurogenic_diagnostics neurogenic_discovery
  PROPERTIES INSTALL_RPATH "$ORIGIN/../lib64;$ORIGIN/../lib")
if(TARGET libremidi)
  install(TARGETS libremidi LIBRARY DESTINATION lib64)
endif()
install(FILES examples/generate.lua examples/timeline_drums.lua examples/timeline_mutate.lua
  examples/timeline_polyrhythm.lua examples/timeline_variation.lua DESTINATION share/neurogenic/examples)
install(DIRECTORY examples/controllers DESTINATION share/neurogenic/examples)
install(PROGRAMS packaging/neurogenic-appliance packaging/neurogenic-preflight
  DESTINATION bin)
if(NEUROGENIC_ENABLE_SLINT_LINUXKMS)
  if(NEUROGENIC_ENABLE_SLINT_LINUXKMS_GPU)
    set(NEUROGENIC_KMS_DEFAULT_BACKEND linuxkms-femtovg)
  else()
    set(NEUROGENIC_KMS_DEFAULT_BACKEND linuxkms-software)
  endif()
  configure_file(packaging/neurogenic-kms
    ${CMAKE_CURRENT_BINARY_DIR}/neurogenic-kms @ONLY)
  install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/neurogenic-kms DESTINATION bin)
  add_executable(neurogenic_graphics_runtime_check
    apps/neurogenic_graphics_runtime_check.cpp)
  target_link_libraries(neurogenic_graphics_runtime_check PRIVATE ${CMAKE_DL_LIBS})
  install(TARGETS neurogenic_graphics_runtime_check RUNTIME DESTINATION bin)
endif()
install(FILES packaging/neurogenic-appliance.service DESTINATION share/neurogenic/appliance)

if(NEUROGENIC_BUILD_TESTS)
  if(NEUROGENIC_ENABLE_CLAP)
    add_library(neurogenic_clap_fixture MODULE tests/fixtures/clap_fixture.cpp)
    target_include_directories(neurogenic_clap_fixture PRIVATE third_party/clap/include)
    set_target_properties(neurogenic_clap_fixture PROPERTIES PREFIX "" SUFFIX ".clap"
      OUTPUT_NAME "fixture-gain")
    add_library(neurogenic_clap_fixture_crash MODULE tests/fixtures/clap_fixture.cpp)
    target_include_directories(neurogenic_clap_fixture_crash PRIVATE third_party/clap/include)
    target_compile_definitions(neurogenic_clap_fixture_crash PRIVATE FIXTURE_MODE=1)
    set_target_properties(neurogenic_clap_fixture_crash PROPERTIES PREFIX "" SUFFIX ".clap"
      OUTPUT_NAME "fixture-crash")
    add_library(neurogenic_clap_fixture_hang MODULE tests/fixtures/clap_fixture.cpp)
    target_include_directories(neurogenic_clap_fixture_hang PRIVATE third_party/clap/include)
    target_compile_definitions(neurogenic_clap_fixture_hang PRIVATE FIXTURE_MODE=2)
    set_target_properties(neurogenic_clap_fixture_hang PROPERTIES PREFIX "" SUFFIX ".clap"
      OUTPUT_NAME "fixture-hang")
    add_library(neurogenic_clap_fixture_eof_hang MODULE tests/fixtures/clap_fixture.cpp)
    target_include_directories(neurogenic_clap_fixture_eof_hang PRIVATE third_party/clap/include)
    target_compile_definitions(neurogenic_clap_fixture_eof_hang PRIVATE FIXTURE_MODE=3)
    set_target_properties(neurogenic_clap_fixture_eof_hang PROPERTIES PREFIX "" SUFFIX ".clap"
      OUTPUT_NAME "fixture-eof-hang")
    add_library(neurogenic_clap_fixture_bad MODULE tests/fixtures/clap_fixture.cpp)
    target_include_directories(neurogenic_clap_fixture_bad PRIVATE third_party/clap/include)
    target_compile_definitions(neurogenic_clap_fixture_bad PRIVATE FIXTURE_ID="" )
    set_target_properties(neurogenic_clap_fixture_bad PROPERTIES PREFIX "" SUFFIX ".clap"
      OUTPUT_NAME "fixture-bad")
    add_library(neurogenic_clap_fixture_incompatible MODULE tests/fixtures/clap_fixture.cpp)
    target_include_directories(neurogenic_clap_fixture_incompatible PRIVATE third_party/clap/include)
    target_compile_definitions(neurogenic_clap_fixture_incompatible PRIVATE FIXTURE_CLAP_MINOR=3)
    set_target_properties(neurogenic_clap_fixture_incompatible PROPERTIES PREFIX "" SUFFIX ".clap"
      OUTPUT_NAME "fixture-incompatible")
    add_library(neurogenic_clap_fixture_callbacks MODULE tests/fixtures/clap_fixture.cpp)
    target_include_directories(neurogenic_clap_fixture_callbacks PRIVATE third_party/clap/include)
    target_compile_definitions(neurogenic_clap_fixture_callbacks PRIVATE FIXTURE_MODE=4)
    set_target_properties(neurogenic_clap_fixture_callbacks PROPERTIES PREFIX "" SUFFIX ".clap"
      OUTPUT_NAME "fixture-callbacks"
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/clap-callback")
    add_library(neurogenic_clap_fixture_instrument MODULE tests/fixtures/clap_fixture.cpp)
    target_include_directories(neurogenic_clap_fixture_instrument PRIVATE third_party/clap/include)
    target_compile_definitions(neurogenic_clap_fixture_instrument PRIVATE FIXTURE_MODE=5
      FIXTURE_ID="org.neurogenic.fixture.instrument" FIXTURE_NAME="Neurogenic Fixture Instrument")
    set_target_properties(neurogenic_clap_fixture_instrument PROPERTIES PREFIX "" SUFFIX ".clap"
      OUTPUT_NAME "fixture-instrument"
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/clap-instrument")
    add_executable(neurogenic_clap_tests tests/clap_tests.cpp)
    target_link_libraries(neurogenic_clap_tests PRIVATE neurogenic_engine)
    target_compile_definitions(neurogenic_clap_tests PRIVATE
      CLAP_SCANNER_PATH="$<TARGET_FILE:neurogenic_clap_scanner>"
      CLAP_FIXTURE_PATH="$<TARGET_FILE:neurogenic_clap_fixture>"
      CLAP_CRASH_PATH="$<TARGET_FILE:neurogenic_clap_fixture_crash>"
      CLAP_HANG_PATH="$<TARGET_FILE:neurogenic_clap_fixture_hang>"
      CLAP_EOF_HANG_PATH="$<TARGET_FILE:neurogenic_clap_fixture_eof_hang>"
      CLAP_BAD_PATH="$<TARGET_FILE:neurogenic_clap_fixture_bad>"
      CLAP_INCOMPATIBLE_PATH="$<TARGET_FILE:neurogenic_clap_fixture_incompatible>"
      CLAP_CALLBACK_PATH="$<TARGET_FILE:neurogenic_clap_fixture_callbacks>"
      CLAP_INSTRUMENT_PATH="$<TARGET_FILE:neurogenic_clap_fixture_instrument>")
    add_dependencies(neurogenic_clap_tests neurogenic_clap_scanner
      neurogenic_clap_fixture
      neurogenic_clap_fixture_crash neurogenic_clap_fixture_hang neurogenic_clap_fixture_eof_hang
      neurogenic_clap_fixture_bad neurogenic_clap_fixture_incompatible
      neurogenic_clap_fixture_callbacks neurogenic_clap_fixture_instrument)
    add_test(NAME neurogenic_clap_tests COMMAND neurogenic_clap_tests)
    set_tests_properties(neurogenic_clap_tests PROPERTIES TIMEOUT 10
      PASS_REGULAR_EXPRESSION "neurogenic.clap-tests.v1 passed")
    add_executable(neurogenic_clap_workflow_tests tests/clap_workflow_tests.cpp)
    target_link_libraries(neurogenic_clap_workflow_tests PRIVATE neurogenic_engine)
    target_compile_definitions(neurogenic_clap_workflow_tests PRIVATE
      CLAP_SCANNER_PATH="$<TARGET_FILE:neurogenic_clap_scanner>"
      CLAP_FIXTURE_ROOT="$<TARGET_FILE_DIR:neurogenic_clap_fixture>")
    add_dependencies(neurogenic_clap_workflow_tests neurogenic_clap_scanner
      neurogenic_clap_fixture neurogenic_clap_fixture_instrument)
    add_test(NAME neurogenic_clap_workflow_tests COMMAND neurogenic_clap_workflow_tests)
    set_tests_properties(neurogenic_clap_workflow_tests PROPERTIES TIMEOUT 10
      PASS_REGULAR_EXPRESSION "neurogenic.clap-workflow.v1 passed")
  endif()
  enable_testing()
  if(NEUROGENIC_BUILD_SDK_TOOLS)
    add_test(NAME neurogenic_sdk_validator COMMAND neurogenic_device_validator
      ${CMAKE_CURRENT_SOURCE_DIR}/sdk/examples/device-manifest.toml)
    add_test(NAME neurogenic_sdk_offline_renderer
      COMMAND neurogenic_offline_renderer
        ${CMAKE_CURRENT_BINARY_DIR}/sdk-example.wav)
    add_test(NAME neurogenic_granular_offline_renderer
      COMMAND neurogenic_offline_renderer
        ${CMAKE_CURRENT_BINARY_DIR}/granular-example.wav granular)
  endif()
  add_executable(neurogenic_tests tests/tests.cpp)
  target_link_libraries(neurogenic_tests PRIVATE neurogenic_engine neurogenic_gui)
  target_compile_definitions(neurogenic_tests PRIVATE NEUROGENIC_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME neurogenic_tests COMMAND neurogenic_tests)
  add_executable(neurogenic_metronome_tests tests/metronome_tests.cpp)
  target_link_libraries(neurogenic_metronome_tests PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_metronome_tests COMMAND neurogenic_metronome_tests)
  add_executable(neurogenic_solo_arm_panic_tests
                 tests/solo_arm_panic_tests.cpp)
  target_link_libraries(neurogenic_solo_arm_panic_tests PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_solo_arm_panic_tests
           COMMAND neurogenic_solo_arm_panic_tests)
  add_executable(neurogenic_note_repeat_live_erase_tests
                 tests/note_repeat_live_erase_tests.cpp)
  target_link_libraries(neurogenic_note_repeat_live_erase_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_note_repeat_live_erase_tests
           COMMAND neurogenic_note_repeat_live_erase_tests)
  add_executable(neurogenic_musical_clipboard_tests
                 tests/musical_clipboard_tests.cpp)
  target_link_libraries(neurogenic_musical_clipboard_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_musical_clipboard_tests
           COMMAND neurogenic_musical_clipboard_tests)
  add_executable(neurogenic_live_event_recording_tests
                 tests/live_event_recording_tests.cpp)
  target_link_libraries(neurogenic_live_event_recording_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_live_event_recording_tests
           COMMAND neurogenic_live_event_recording_tests)
  add_executable(neurogenic_loop_recording_overdub_tests
                 tests/loop_recording_overdub_tests.cpp)
  target_link_libraries(neurogenic_loop_recording_overdub_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_loop_recording_overdub_tests
           COMMAND neurogenic_loop_recording_overdub_tests)
  add_executable(neurogenic_timing_workflow_tests
                 tests/timing_workflow_tests.cpp)
  target_link_libraries(neurogenic_timing_workflow_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_timing_workflow_tests
           COMMAND neurogenic_timing_workflow_tests)
  add_executable(neurogenic_performance_checkpoint_tests
                 tests/performance_checkpoint_tests.cpp)
  target_link_libraries(neurogenic_performance_checkpoint_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_performance_checkpoint_tests
           COMMAND neurogenic_performance_checkpoint_tests)
  add_executable(neurogenic_device_registry_tests
                 tests/device_registry_tests.cpp)
  target_link_libraries(neurogenic_device_registry_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_device_registry_tests
           COMMAND neurogenic_device_registry_tests)
  add_executable(neurogenic_prepared_transaction_tests
                 tests/prepared_transaction_tests.cpp)
  target_link_libraries(neurogenic_prepared_transaction_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_prepared_transaction_tests
           COMMAND neurogenic_prepared_transaction_tests)
  add_executable(neurogenic_device_lifecycle_tests
                 tests/device_lifecycle_tests.cpp)
  target_link_libraries(neurogenic_device_lifecycle_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_device_lifecycle_tests
           COMMAND neurogenic_device_lifecycle_tests)
  add_executable(neurogenic_drone_tests tests/drone_tests.cpp)
  target_link_libraries(neurogenic_drone_tests PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_drone_tests COMMAND neurogenic_drone_tests)
  add_executable(neurogenic_drum_tests tests/drum_tests.cpp)
  target_link_libraries(neurogenic_drum_tests PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_drum_tests COMMAND neurogenic_drum_tests)
  add_executable(neurogenic_device_parameter_tests
                 tests/device_parameter_tests.cpp)
  target_link_libraries(neurogenic_device_parameter_tests
                        PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_device_parameter_tests
           COMMAND neurogenic_device_parameter_tests)
  add_executable(neurogenic_granular_tests tests/granular_tests.cpp)
  target_include_directories(neurogenic_granular_tests PRIVATE sdk/examples)
  target_link_libraries(neurogenic_granular_tests PRIVATE
    neurogenic_sdk_examples neurogenic_engine)
  add_test(NAME neurogenic_granular_tests COMMAND neurogenic_granular_tests)
  add_executable(neurogenic_rolling_capture_concurrency_tests
                 tests/rolling_capture_concurrency_tests.cpp)
  target_link_libraries(neurogenic_rolling_capture_concurrency_tests PRIVATE
                        neurogenic_granular Threads::Threads)
  add_test(NAME neurogenic_rolling_capture_concurrency_tests
           COMMAND neurogenic_rolling_capture_concurrency_tests)
  add_executable(neurogenic_live_capture_application_tests
                 tests/live_capture_application_tests.cpp)
  target_link_libraries(neurogenic_live_capture_application_tests PRIVATE
                        neurogenic_engine)
  add_test(NAME neurogenic_live_capture_application_tests
           COMMAND neurogenic_live_capture_application_tests)
  add_executable(neurogenic_gui_smoke tests/gui_smoke.cpp)
  target_link_libraries(neurogenic_gui_smoke PRIVATE neurogenic_engine neurogenic_gui)
  add_test(NAME neurogenic_gui_smoke COMMAND neurogenic_gui_smoke)
  set_tests_properties(neurogenic_gui_smoke PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  add_test(NAME neurogenic_diagnostics_schema
    COMMAND neurogenic_diagnostics --headless --json)
  set_tests_properties(neurogenic_diagnostics_schema PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.hardware-diagnostics.v2" TIMEOUT 10
    ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  add_test(NAME neurogenic_appliance_packaging
    COMMAND ${CMAKE_COMMAND}
      -DNEUROGENIC_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DNEUROGENIC_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyAppliancePackaging.cmake)
  set_tests_properties(neurogenic_appliance_packaging PROPERTIES TIMEOUT 15)
  if(UNIX)
    add_executable(neurogenic_process_shutdown_tests
      tests/process_shutdown_tests.cpp)
    add_test(NAME neurogenic_process_shutdown_tests
      COMMAND neurogenic_process_shutdown_tests $<TARGET_FILE:neurogenic>)
    set_tests_properties(neurogenic_process_shutdown_tests PROPERTIES TIMEOUT 15)
  endif()
  add_test(NAME neurogenic_discovery_schema COMMAND neurogenic-discovery --json)
  set_tests_properties(neurogenic_discovery_schema PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.application-discovery.v1" TIMEOUT 10)
  add_executable(neurogenic_discovery_tests tests/discovery_tests.cpp)
  target_link_libraries(neurogenic_discovery_tests PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_discovery_tests COMMAND neurogenic_discovery_tests)
  set_tests_properties(neurogenic_discovery_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.discovery-tests.v1 passed" TIMEOUT 10)
  add_executable(neurogenic_parameter_binding_tests
    tests/parameter_binding_tests.cpp)
  target_link_libraries(neurogenic_parameter_binding_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_parameter_binding_tests
    COMMAND neurogenic_parameter_binding_tests)
  set_tests_properties(neurogenic_parameter_binding_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.parameter-binding-tests.v1 passed"
    TIMEOUT 10)
  add_executable(neurogenic_client_independence_tests
    tests/client_independence_tests.cpp)
  target_link_libraries(neurogenic_client_independence_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_client_independence_tests
    COMMAND neurogenic_client_independence_tests)
  set_tests_properties(neurogenic_client_independence_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.client-independence-tests.v1 passed"
    TIMEOUT 15)
  add_executable(neurogenic_input_gesture_tests tests/input_gesture_tests.cpp)
  target_link_libraries(neurogenic_input_gesture_tests PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_input_gesture_tests
    COMMAND neurogenic_input_gesture_tests)
  set_tests_properties(neurogenic_input_gesture_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.input-gesture-tests.v1 passed"
    TIMEOUT 15)
  add_executable(neurogenic_reference_controller_tests
    tests/reference_controller_tests.cpp)
  target_link_libraries(neurogenic_reference_controller_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_reference_controller_tests
    COMMAND neurogenic_reference_controller_tests)
  set_tests_properties(neurogenic_reference_controller_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.reference-controller-tests.v1 passed"
    TIMEOUT 15)
  add_executable(neurogenic_contextual_coverage_tests
    tests/contextual_coverage_tests.cpp)
  target_link_libraries(neurogenic_contextual_coverage_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_contextual_coverage_tests
    COMMAND neurogenic_contextual_coverage_tests)
  set_tests_properties(neurogenic_contextual_coverage_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.contextual-coverage-tests.v1 passed"
    TIMEOUT 15)
  add_executable(neurogenic_performance_banks_tests
    tests/performance_banks_tests.cpp)
  target_link_libraries(neurogenic_performance_banks_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_performance_banks_tests
    COMMAND neurogenic_performance_banks_tests)
  set_tests_properties(neurogenic_performance_banks_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.performance-banks-tests.v1 passed"
    TIMEOUT 20)
  add_executable(neurogenic_controller_mapping_authoring_tests
    tests/controller_mapping_authoring_tests.cpp)
  target_link_libraries(neurogenic_controller_mapping_authoring_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_controller_mapping_authoring_tests
    COMMAND neurogenic_controller_mapping_authoring_tests)
  set_tests_properties(neurogenic_controller_mapping_authoring_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.controller-mapping-authoring-tests.v1 passed"
    TIMEOUT 20)
  add_executable(neurogenic_controller_profile_library_tests
    tests/controller_profile_library_tests.cpp)
  target_link_libraries(neurogenic_controller_profile_library_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_controller_profile_library_tests
    COMMAND neurogenic_controller_profile_library_tests)
  set_tests_properties(neurogenic_controller_profile_library_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.controller-profile-library-tests.v1 passed"
    TIMEOUT 20)
  add_executable(neurogenic_controller_v2_protocol_tests
    tests/controller_v2_protocol_tests.cpp)
  target_link_libraries(neurogenic_controller_v2_protocol_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_controller_v2_protocol_tests
    COMMAND neurogenic_controller_v2_protocol_tests)
  set_tests_properties(neurogenic_controller_v2_protocol_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.controller-v2-protocol-tests.v1 passed"
    TIMEOUT 20)
  add_executable(neurogenic_controller_v2_protocol_14_tests
    tests/controller_v2_protocol_14_tests.cpp)
  target_link_libraries(neurogenic_controller_v2_protocol_14_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_controller_v2_protocol_14_tests
    COMMAND neurogenic_controller_v2_protocol_14_tests)
  set_tests_properties(neurogenic_controller_v2_protocol_14_tests PROPERTIES
    PASS_REGULAR_EXPRESSION
      "neurogenic.controller-v2-protocol-1.4-tests.v1 passed"
    TIMEOUT 20)
  add_executable(neurogenic_interaction_navigation_tests
    tests/interaction_navigation_tests.cpp)
  target_link_libraries(neurogenic_interaction_navigation_tests PRIVATE
    neurogenic_slint_adapter)
  add_test(NAME neurogenic_interaction_navigation_tests
    COMMAND neurogenic_interaction_navigation_tests)
  set_tests_properties(neurogenic_interaction_navigation_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.interaction-navigation-tests.v1 passed"
    TIMEOUT 30)
  add_executable(neurogenic_modulation_authoring_tests
    tests/modulation_authoring_tests.cpp)
  target_link_libraries(neurogenic_modulation_authoring_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_modulation_authoring_tests
    COMMAND neurogenic_modulation_authoring_tests)
  set_tests_properties(neurogenic_modulation_authoring_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.modulation-authoring-tests.v1 passed"
    TIMEOUT 30)
  add_executable(neurogenic_slint_adapter_tests tests/slint_adapter_tests.cpp)
  target_link_libraries(neurogenic_slint_adapter_tests PRIVATE
    neurogenic_slint_adapter)
  add_test(NAME neurogenic_slint_adapter_tests
    COMMAND neurogenic_slint_adapter_tests)
  set_tests_properties(neurogenic_slint_adapter_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.slint-adapter-tests.v1 passed"
    TIMEOUT 10)
  add_test(NAME neurogenic_optional_frontend_configuration
    COMMAND ${CMAKE_COMMAND}
      -DNEUROGENIC_ENABLE_SLINT=${NEUROGENIC_ENABLE_SLINT}
      -DNEUROGENIC_SLINT_TARGET=$<TARGET_EXISTS:neurogenic_slint>
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyOptionalSlint.cmake)
  add_test(NAME neurogenic_frontend_selection_validation
    COMMAND neurogenic --frontend invalid)
  set_tests_properties(neurogenic_frontend_selection_validation PROPERTIES
    WILL_FAIL TRUE TIMEOUT 10)
  if(NEUROGENIC_ENABLE_SLINT AND NOT NEUROGENIC_ENABLE_SLINT_LINUXKMS)
    add_test(NAME neurogenic_slint_missing_display
      COMMAND ${CMAKE_COMMAND}
        -DNEUROGENIC_FRONTEND_EXECUTABLE=$<TARGET_FILE:neurogenic>
        -DNEUROGENIC_EXPECTED_DIAGNOSTIC=Slint.desktop.backend.requires
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyFrontendFailure.cmake)
    set_tests_properties(neurogenic_slint_missing_display PROPERTIES
      TIMEOUT 10)
  endif()
  if(NEUROGENIC_ENABLE_SLINT_LINUXKMS)
    add_test(NAME neurogenic_slint_missing_drm
      COMMAND ${CMAKE_COMMAND}
        -DNEUROGENIC_FRONTEND_EXECUTABLE=$<TARGET_FILE:neurogenic>
        -DNEUROGENIC_EXPECTED_DIAGNOSTIC=no.DRM.card.found
        -DNEUROGENIC_BACKEND=linuxkms-software
        -DNEUROGENIC_DRM_FIXTURE=${CMAKE_CURRENT_BINARY_DIR}/missing-drm-fixture
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyFrontendFailure.cmake)
    set_tests_properties(neurogenic_slint_missing_drm PROPERTIES
      TIMEOUT 10)
  endif()
  if(NEUROGENIC_ENABLE_SLINT)
    add_executable(neurogenic_slint_rendered_tests
      tests/slint_rendered_tests.cpp)
    target_link_libraries(neurogenic_slint_rendered_tests PRIVATE
      neurogenic_slint_frontend)
    add_test(NAME neurogenic_slint_rendered_primary
      COMMAND neurogenic_slint_rendered_tests 1920 1200
        ${CMAKE_CURRENT_BINARY_DIR}/slint-primary.ppm)
    add_test(NAME neurogenic_slint_rendered_minimum
      COMMAND neurogenic_slint_rendered_tests 1024 600
        ${CMAKE_CURRENT_BINARY_DIR}/slint-minimum.ppm)
    set_tests_properties(neurogenic_slint_rendered_primary
      neurogenic_slint_rendered_minimum PROPERTIES
      PASS_REGULAR_EXPRESSION "neurogenic.slint-rendered-tests.v1 passed"
      TIMEOUT 30 ENVIRONMENT "DISPLAY=;WAYLAND_DISPLAY=")
    add_executable(neurogenic_slint_frontend_preflight_tests
      tests/slint_frontend_preflight_tests.cpp)
    target_link_libraries(neurogenic_slint_frontend_preflight_tests PRIVATE
      neurogenic_slint_frontend)
    add_test(NAME neurogenic_slint_frontend_preflight
      COMMAND neurogenic_slint_frontend_preflight_tests)
    set_tests_properties(neurogenic_slint_frontend_preflight PROPERTIES
      PASS_REGULAR_EXPRESSION
        "neurogenic.slint-frontend-preflight-tests.v1 passed"
      TIMEOUT 10 ENVIRONMENT "DISPLAY=;WAYLAND_DISPLAY=")
  endif()
  add_executable(neurogenic_slint_benchmark tests/slint_benchmark.cpp)
  target_link_libraries(neurogenic_slint_benchmark PRIVATE
    neurogenic_slint_adapter)
  add_test(NAME neurogenic_slint_incremental_publication
    COMMAND neurogenic_slint_benchmark)
  set_tests_properties(neurogenic_slint_incremental_publication PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.slint-benchmark.v1 passed"
    TIMEOUT 20)
  add_executable(neurogenic_preset_tests tests/preset_tests.cpp)
  target_link_libraries(neurogenic_preset_tests PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_preset_tests COMMAND neurogenic_preset_tests)
  set_tests_properties(neurogenic_preset_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.preset-tests.v1 passed" TIMEOUT 10)
  add_executable(neurogenic_sample_analysis_tests
    tests/sample_analysis_tests.cpp)
  target_link_libraries(neurogenic_sample_analysis_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_sample_analysis_tests
    COMMAND neurogenic_sample_analysis_tests)
  set_tests_properties(neurogenic_sample_analysis_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.sample-analysis-tests.v1 passed"
    TIMEOUT 10)
  add_executable(neurogenic_sample_processing_tests
    tests/sample_processing_tests.cpp)
  target_link_libraries(neurogenic_sample_processing_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_sample_processing_tests
    COMMAND neurogenic_sample_processing_tests)
  set_tests_properties(neurogenic_sample_processing_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.sample-processing-tests.v1 passed"
    TIMEOUT 10)
  add_executable(neurogenic_audio_clip_tests tests/audio_clip_tests.cpp)
  target_link_libraries(neurogenic_audio_clip_tests PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_audio_clip_tests COMMAND neurogenic_audio_clip_tests)
  set_tests_properties(neurogenic_audio_clip_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.audio-clip-tests.v1 passed"
    TIMEOUT 10)
  add_executable(neurogenic_live_loop_tests tests/live_loop_tests.cpp)
  target_link_libraries(neurogenic_live_loop_tests PRIVATE neurogenic_engine)
  add_test(NAME neurogenic_live_loop_tests COMMAND neurogenic_live_loop_tests)
  set_tests_properties(neurogenic_live_loop_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.live-loop-tests.v1 passed"
    TIMEOUT 10)
  add_executable(neurogenic_performance_launching_tests
    tests/performance_launching_tests.cpp)
  target_link_libraries(neurogenic_performance_launching_tests PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_performance_launching_tests
    COMMAND neurogenic_performance_launching_tests)
  set_tests_properties(neurogenic_performance_launching_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.performance-launching-tests.v1 passed"
    TIMEOUT 10)
  add_test(NAME neurogenic_diagnostics_stress
    COMMAND neurogenic_diagnostics --headless --stress 0.05 --buffer 127
      --sample-voices 8 --synth-voices 4)
  set_tests_properties(neurogenic_diagnostics_stress PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.hardware-test-report.v1" TIMEOUT 10
    ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  add_test(NAME neurogenic_diagnostics_device_lifecycle
    COMMAND neurogenic_diagnostics --headless --realtime --stress 0.05
      --output-channels 2)
  set_tests_properties(neurogenic_diagnostics_device_lifecycle PROPERTIES
    PASS_REGULAR_EXPRESSION
      "realtime-device-stress.*starts.:[ ]*1.*stops.:[ ]*1"
    TIMEOUT 10
    ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  add_test(NAME neurogenic_diagnostics_requested_period
    COMMAND neurogenic_diagnostics --headless --realtime --stress 0.05
      --buffer 64 --output-channels 2)
  set_tests_properties(neurogenic_diagnostics_requested_period PROPERTIES
    PASS_REGULAR_EXPRESSION
      "requested_buffer_frames.:[ ]*64.*negotiated_buffer_frames.:[ ]*64"
    TIMEOUT 10 ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  add_test(NAME neurogenic_display_diagnostics
    COMMAND neurogenic_diagnostics --display-test)
  set_tests_properties(neurogenic_display_diagnostics PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.display-test.v1" TIMEOUT 10
    ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  add_test(NAME neurogenic_diagnostics_invalid_configuration
    COMMAND neurogenic_diagnostics --stress 1 --buffer 0)
  set_tests_properties(neurogenic_diagnostics_invalid_configuration PROPERTIES
    WILL_FAIL TRUE TIMEOUT 10)
  add_test(NAME neurogenic_appliance_lifecycle_schema
    COMMAND neurogenic_diagnostics --lifecycle-test)
  set_tests_properties(neurogenic_appliance_lifecycle_schema PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.appliance-lifecycle.v1" TIMEOUT 10)
  add_test(NAME neurogenic_controller_protocol_schema
    COMMAND neurogenic_diagnostics --controller-protocol-test)
  set_tests_properties(neurogenic_controller_protocol_schema PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.controller-protocol.v1" TIMEOUT 10)
  add_test(NAME neurogenic_appliance_start_stop
    COMMAND neurogenic --headless --gui --run-for 0.05 --preferences
      ${CMAKE_CURRENT_BINARY_DIR}/appliance-smoke.conf)
  set_tests_properties(neurogenic_appliance_start_stop PROPERTIES
    PASS_REGULAR_EXPRESSION "Stopped. dropped MIDI=" TIMEOUT 10
    ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  add_test(NAME neurogenic_appliance_missing_hardware
    COMMAND neurogenic --headless --gui --audio definitely-missing-audio
      --midi definitely-missing-midi --run-for 0.05 --preferences
      ${CMAKE_CURRENT_BINARY_DIR}/appliance-missing-hardware.conf)
  set_tests_properties(neurogenic_appliance_missing_hardware PROPERTIES
    PASS_REGULAR_EXPRESSION "\"degraded\":true" TIMEOUT 10
    ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  add_test(NAME neurogenic_appliance_missing_controller
    COMMAND neurogenic --headless --gui --controller
      /dev/neurogenic-definitely-missing-controller --run-for 0.05
      --preferences ${CMAKE_CURRENT_BINARY_DIR}/appliance-missing-controller.conf)
  set_tests_properties(neurogenic_appliance_missing_controller PROPERTIES
    PASS_REGULAR_EXPRESSION "controller unavailable.*will retry exact path"
    TIMEOUT 10 ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  add_executable(neurogenic_workflows tests/workflow_scenarios.cpp)
  target_link_libraries(neurogenic_workflows PRIVATE neurogenic_engine neurogenic_gui)
  add_test(NAME neurogenic_workflows COMMAND neurogenic_workflows all)
  set_tests_properties(neurogenic_workflows PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.workflow.summary.v1 passed=6"
    TIMEOUT 30)
  add_library(neurogenic_test_support STATIC
    tests/support/audio_analysis.cpp
    tests/support/declarative_workflow.cpp
    tests/support/scenario_harness.cpp
    tests/support/virtual_peripherals.cpp)
  target_include_directories(neurogenic_test_support PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/support)
  target_link_libraries(neurogenic_test_support PUBLIC neurogenic_engine)
  execute_process(COMMAND git rev-parse --verify HEAD
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE NEUROGENIC_TEST_BUILD_REVISION
    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
  if(NOT NEUROGENIC_TEST_BUILD_REVISION)
    set(NEUROGENIC_TEST_BUILD_REVISION "source-snapshot")
  endif()
  target_compile_definitions(neurogenic_test_support PRIVATE
    NEUROGENIC_TEST_BUILD_REVISION="${NEUROGENIC_TEST_BUILD_REVISION}")
  add_executable(neurogenic-scenario-runner tests/scenario_runner.cpp)
  target_link_libraries(neurogenic-scenario-runner PRIVATE
    neurogenic_test_support)
  add_test(NAME neurogenic_scenarios_commit
    COMMAND neurogenic-scenario-runner --group commit --seed 104001
      --output ${CMAKE_CURRENT_BINARY_DIR}/scenario-artifacts)
  set_tests_properties(neurogenic_scenarios_commit PROPERTIES
    PASS_REGULAR_EXPRESSION
      "neurogenic.scenario.summary.v1 passed=6 selected=6"
    TIMEOUT 30)
  add_test(NAME neurogenic_scenarios_peripheral
    COMMAND neurogenic-scenario-runner --group peripheral --seed 2002
      --output ${CMAKE_CURRENT_BINARY_DIR}/scenario-peripheral-artifacts)
  set_tests_properties(neurogenic_scenarios_peripheral PROPERTIES
    PASS_REGULAR_EXPRESSION
      "neurogenic.scenario.summary.v1 passed=12 selected=12"
    TIMEOUT 30)
  add_executable(neurogenic_scenario_harness_tests
    tests/scenario_harness_tests.cpp)
  target_link_libraries(neurogenic_scenario_harness_tests PRIVATE
    neurogenic_test_support)
  add_test(NAME neurogenic_scenario_harness_tests
    COMMAND neurogenic_scenario_harness_tests)
  set_tests_properties(neurogenic_scenario_harness_tests PROPERTIES
    PASS_REGULAR_EXPRESSION
      "neurogenic.scenario-harness-tests.v1 passed=16"
    TIMEOUT 15)
  add_executable(neurogenic_virtual_peripheral_tests
    tests/virtual_peripheral_tests.cpp)
  target_link_libraries(neurogenic_virtual_peripheral_tests PRIVATE
    neurogenic_test_support)
  add_test(NAME neurogenic_virtual_peripheral_tests
    COMMAND neurogenic_virtual_peripheral_tests)
  set_tests_properties(neurogenic_virtual_peripheral_tests PROPERTIES
    PASS_REGULAR_EXPRESSION
      "neurogenic.virtual-peripheral-tests.v1 passed=6"
    TIMEOUT 15)
  add_executable(neurogenic_declarative_workflow_tests
    tests/declarative_workflow_tests.cpp)
  target_link_libraries(neurogenic_declarative_workflow_tests PRIVATE
    neurogenic_test_support)
  add_test(NAME neurogenic_declarative_workflow_tests
    COMMAND neurogenic_declarative_workflow_tests)
  set_tests_properties(neurogenic_declarative_workflow_tests PROPERTIES
    TIMEOUT 20)
  add_executable(neurogenic_audio_analysis_tests tests/audio_analysis_tests.cpp)
  target_link_libraries(neurogenic_audio_analysis_tests PRIVATE neurogenic_test_support)
  add_test(NAME neurogenic_audio_analysis_tests COMMAND neurogenic_audio_analysis_tests)
  set_tests_properties(neurogenic_audio_analysis_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.audio-analysis-tests.v1 passed=13" TIMEOUT 20)
  add_executable(neurogenic_input_ownership_pressure_tests tests/input_ownership_pressure_tests.cpp)
  target_link_libraries(neurogenic_input_ownership_pressure_tests PRIVATE neurogenic_test_support)
  add_test(NAME neurogenic_input_ownership_pressure_tests COMMAND neurogenic_input_ownership_pressure_tests)
  set_tests_properties(neurogenic_input_ownership_pressure_tests PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.input-ownership-pressure-tests.v1 admitted=" TIMEOUT 20)
  add_test(NAME neurogenic_workflows_declarative_commit
    COMMAND neurogenic-scenario-runner --workflow-directory
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/scenarios --group declarative-commit
      --output ${CMAKE_CURRENT_BINARY_DIR}/declarative-workflow-artifacts)
  set_tests_properties(neurogenic_workflows_declarative_commit PROPERTIES
    PASS_REGULAR_EXPRESSION
      "neurogenic.workflow.summary.v1 passed="
    TIMEOUT 30)
  add_test(NAME neurogenic_workflows_audio_regression
    COMMAND neurogenic-scenario-runner --workflow-directory
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/scenarios --group audio-regression
      --output ${CMAKE_CURRENT_BINARY_DIR}/audio-regression-artifacts)
  set_tests_properties(neurogenic_workflows_audio_regression PROPERTIES
    TIMEOUT 30 LABELS "audio-regression")
  add_executable(neurogenic_integration_validation
    tests/integration_validation.cpp)
  target_link_libraries(neurogenic_integration_validation PRIVATE
    neurogenic_engine)
  add_test(NAME neurogenic_integration_validation
    COMMAND neurogenic_integration_validation)
  set_tests_properties(neurogenic_integration_validation PROPERTIES
    PASS_REGULAR_EXPRESSION
      "neurogenic.integration-validation.summary.v1 passed=5"
    TIMEOUT 30)
  add_executable(neurogenic_benchmark benchmarks/timeline_benchmark.cpp)
  target_link_libraries(neurogenic_benchmark PRIVATE neurogenic_engine neurogenic_gui)
  # CTest validates every scenario and runs it under sanitizers, but does not
  # collect performance data. Keep this bounded independently of runner speed;
  # the benchmark executable retains its 2,000-iteration measurement default.
  add_test(NAME neurogenic_benchmark_schema COMMAND neurogenic_benchmark --iterations 100)
  set_tests_properties(neurogenic_benchmark_schema PROPERTIES
    PASS_REGULAR_EXPRESSION "neurogenic.benchmark.summary.v1" TIMEOUT 30)
  add_executable(neurogenic_granular_benchmark benchmarks/granular_benchmark.cpp)
  target_link_libraries(neurogenic_granular_benchmark PRIVATE neurogenic_engine)
  add_executable(neurogenic_drone_benchmark benchmarks/drone_benchmark.cpp)
  target_link_libraries(neurogenic_drone_benchmark PRIVATE neurogenic_engine)
  add_executable(neurogenic_drum_benchmark benchmarks/drum_benchmark.cpp)
  target_link_libraries(neurogenic_drum_benchmark PRIVATE neurogenic_engine)
  add_executable(neurogenic_rolling_capture_benchmark
    benchmarks/rolling_capture_benchmark.cpp)
  target_link_libraries(neurogenic_rolling_capture_benchmark PRIVATE neurogenic_engine)
  if(NEUROGENIC_FETCH_DEPENDENCIES AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME neurogenic_alsa_runtime_link COMMAND ${CMAKE_COMMAND}
      -DNEUROGENIC_EXECUTABLE=$<TARGET_FILE:neurogenic>
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyAlsaRuntime.cmake)
    add_executable(neurogenic_midi_runtime_tests tests/midi_runtime_tests.cpp)
    target_link_libraries(neurogenic_midi_runtime_tests PRIVATE neurogenic_live)
    add_test(NAME neurogenic_midi_missing_infrastructure
      COMMAND neurogenic_midi_runtime_tests)
    set_tests_properties(neurogenic_midi_missing_infrastructure PROPERTIES
      PASS_REGULAR_EXPRESSION "neurogenic.midi-runtime-tests.v1 passed"
      TIMEOUT 10)
  endif()
endif()
