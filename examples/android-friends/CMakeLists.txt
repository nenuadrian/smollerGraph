# Friends, an Android app whose people and friendships are kept in
# smollerGraph, in a folder of the app's own, as another app would keep its
# data in SQLite. Its native part is smollerGraph's library, fetched at a
# version, and a thin layer that Java calls through JNI, built here with the
# Android NDK: cmake --preset android && cmake --build --preset android.
cmake_minimum_required(VERSION 3.28)
project(friends VERSION 1.0.0 LANGUAGES CXX)

if(NOT ANDROID)
  message(FATAL_ERROR
    "Friends runs on Android: configure it with the NDK's toolchain, as "
    "cmake --preset android does")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# With Clang, CMake looks for C++20 modules, which we don't use.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
# libfriends.so exports the functions Java calls and nothing else, so the
# linker leaves out whatever of smollerGraph's, Abseil's and the C++ standard
# library's they don't reach. What's compiled here hides its names, as below
# does for the libraries that come compiled, such as the NDK's libc++.
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

include(FetchContent)
FetchContent_Declare(
  smollergraph
  URL https://github.com/nenuadrian/smollerGraph/archive/refs/tags/v0.24.0.tar.gz
)
FetchContent_MakeAvailable(smollergraph)

# libfriends.so, which Java loads with System.loadLibrary("friends"): the
# JNI layer, with smollerGraph, Abseil and the C++ standard library linked
# into it, and Android's log library.
add_library(friends SHARED app/jni/friends.cc)
target_link_libraries(friends PRIVATE smollergraph::smollergraph log)
target_link_options(friends PRIVATE -Wl,--exclude-libs,ALL)

