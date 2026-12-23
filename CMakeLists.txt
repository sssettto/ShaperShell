cmake_minimum_required(VERSION 3.25)
project(ShaperShell VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJC OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_ARCHITECTURES arm64)
set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0)
# Apple silicon refuses unsigned binaries: sign everything ad hoc for local use.
set(CMAKE_XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "-")
set(CMAKE_XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Manual")

if(MSVC)
    # Sources are UTF-8. The C++ runtime is built in, so users don't have to install it.
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(cmake/deps.cmake)

add_subdirectory(src/core)
add_subdirectory(src/host)
add_subdirectory(src/plugin)
if(APPLE)
    add_subdirectory(tools/sbprobe)
endif()

enable_testing()
add_subdirectory(tests)
