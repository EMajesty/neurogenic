if(NOT DEFINED NEUROGENIC_FRONTEND_EXECUTABLE OR
   NOT DEFINED NEUROGENIC_EXPECTED_DIAGNOSTIC)
  message(FATAL_ERROR "frontend failure fixture is missing required arguments")
endif()

set(environment_command ${CMAKE_COMMAND} -E env
  --unset=DISPLAY --unset=WAYLAND_DISPLAY --unset=SLINT_BACKEND_LINUXFB)
if(DEFINED NEUROGENIC_BACKEND)
  list(APPEND environment_command "SLINT_BACKEND=${NEUROGENIC_BACKEND}")
endif()
if(DEFINED NEUROGENIC_DRM_FIXTURE)
  file(REMOVE_RECURSE "${NEUROGENIC_DRM_FIXTURE}")
  file(MAKE_DIRECTORY "${NEUROGENIC_DRM_FIXTURE}")
  list(APPEND environment_command
    "NEUROGENIC_DRM_DIRECTORY=${NEUROGENIC_DRM_FIXTURE}")
endif()

execute_process(
  COMMAND ${environment_command} ${NEUROGENIC_FRONTEND_EXECUTABLE}
    --frontend slint --headless --run-for 0.05
  RESULT_VARIABLE frontend_result
  OUTPUT_VARIABLE frontend_stdout
  ERROR_VARIABLE frontend_stderr
  TIMEOUT 8)
if(frontend_result EQUAL 0)
  message(FATAL_ERROR "frontend unexpectedly succeeded\n${frontend_stdout}\n${frontend_stderr}")
endif()
set(frontend_output "${frontend_stdout}\n${frontend_stderr}")
if(NOT frontend_output MATCHES "${NEUROGENIC_EXPECTED_DIAGNOSTIC}")
  message(FATAL_ERROR
    "frontend failed without the expected diagnostic (${frontend_result})\n${frontend_output}")
endif()
message(STATUS "frontend rejected unavailable backend prerequisites as expected")
