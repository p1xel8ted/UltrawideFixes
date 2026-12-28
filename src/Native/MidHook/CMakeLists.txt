cmake_minimum_required(VERSION 3.28)
project(NativeMidHook LANGUAGES C CXX)
include(FetchContent)

set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/lib")
set(SAFETYHOOK_FETCH_ZYDIS OFF)
set(ZYDIS_BUILD_EXAMPLES OFF CACHE BOOL "")
set(ZYDIS_BUILD_TOOLS OFF CACHE BOOL "")
set(ZYDIS_BUILD_DOXYGEN OFF CACHE BOOL "")
set(ZYDIS_BUILD_TESTS OFF CACHE BOOL "")

# SafetyHook v0.9.0, its Zydis v4.1.0 and that release's Zycore submodule.
FetchContent_Declare(zycore
    URL https://codeload.github.com/zyantific/zycore-c/tar.gz/74620eefd233bec20daeb66e78e744ff06e273b7
    URL_HASH SHA256=51717E66BC94966ECC8AE415B2D90AAE5E624D8DA9198332A1E81AA898F82A55
    SOURCE_SUBDIR unused) # Zydis adds Zycore itself.
FetchContent_MakeAvailable(zycore)
set(ZYAN_ZYCORE_PATH "${zycore_SOURCE_DIR}" CACHE PATH "")
FetchContent_Declare(zydis
    URL https://codeload.github.com/zyantific/zydis/tar.gz/569320ad3c4856da13b9dbf1f0d9e20bda63870e
    URL_HASH SHA256=E091F7925FCF3A0FA72D2DC5B89D262F082397677A49CB69DD80578B54AB6254
    OVERRIDE_FIND_PACKAGE)
FetchContent_Declare(safetyhook
    URL https://codeload.github.com/cursey/safetyhook/tar.gz/be6ba4beaa226c6f51b361f2616fcf7042461bd1
    URL_HASH SHA256=201283C7707F7825EEE2A7321CB8A56E50EF9FD1D8113C27005D7FE19D8BA4DB)
FetchContent_MakeAvailable(zydis safetyhook)

foreach(dep SafetyHook Zydis Zycore)
    string(TOLOWER "${dep}" id)
    configure_file("${${id}_SOURCE_DIR}/LICENSE" "Licenses/${dep}.txt" COPYONLY)
    file(COPY "${${id}_SOURCE_DIR}/include/" DESTINATION "${CMAKE_BINARY_DIR}/include")
endforeach()
