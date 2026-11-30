cmake_minimum_required(VERSION 3.22)
project(neurogenic_granular_sdk_consumer LANGUAGES CXX)
find_package(NeurogenicDeviceSDK 0.1 REQUIRED CONFIG)
add_executable(granular_sdk_consumer main.cpp)
target_link_libraries(granular_sdk_consumer PRIVATE
  Neurogenic::neurogenic_device_sdk)
