cmake_minimum_required(VERSION 3.16)
project(ScoopBridge LANGUAGES CXX)

add_library(scoop_bridge SHARED bridge.cpp)
target_compile_features(scoop_bridge PRIVATE cxx_std_17)
target_compile_options(scoop_bridge PRIVATE -fno-exceptions -fno-rtti -Wall -Wextra -Werror -Wno-deprecated-declarations -Wno-unused-command-line-argument)
target_include_directories(scoop_bridge PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../../.scoop/include")
target_link_libraries(scoop_bridge PRIVATE libace_napi.z.so libace_ndk.z.so libnative_window.so libuv.so libdl.a)
