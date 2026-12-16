# nfs_shift2 - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(nfs_shift2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.15.0 REQUIRED CONFIG)
endif ()
rexglue_project(nfs_shift2 OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(NFSSHIFT2_HOST_SOURCES src/nfs_shift2_hooks.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(nfs_shift2_common OBJECT ${NFSSHIFT2_HOST_SOURCES})
rexglue_setup_host_library(nfs_shift2_common)

if (WIN32)
  add_executable(nfs_shift2 WIN32 src/main.cpp)
else ()
  add_executable(nfs_shift2 src/main.cpp)
endif ()

rexglue_setup_target(nfs_shift2)
target_link_libraries(nfs_shift2 PRIVATE nfs_shift2_common)
