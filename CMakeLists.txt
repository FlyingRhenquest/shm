cmake_minimum_required(VERSION 4.2)

project(shmqueue LANGUAGES CXX)
set(CMAKE_DISABLE_SOURCE_CHANGES ON)
set(CMAKE_DISABLE_IN_SOURCE_BUILD ON)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SHMQUEUE_BUILD_TESTS "Build tests" ON)

#
# Threads should work for all the cross platform
# linkages we need (-lrt for Linux).
#

find_package(Threads REQUIRED)

add_library(shmqueue INTERFACE)
add_library(FR::shmqueue ALIAS shmqueue)

target_include_directories(shmqueue INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

target_link_libraries(shmqueue INTERFACE Threads::Threads)

if (SHMQUEUE_BUILD_TESTS)
  add_subdirectory(test)
endif()
