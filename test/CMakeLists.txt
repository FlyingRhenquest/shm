cmake_minimum_required(VERSION 4.2)

find_package(GTest REQUIRED)
find_package(OpenSSL REQUIRED)
include(GoogleTest)

set(TEST_SRC
  ${CMAKE_CURRENT_SOURCE_DIR}/BasicTests.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/SizeProtocolTests.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/TwoProcessDataIntegrity.cpp
)

add_executable(test
  ${TEST_SRC}
)

target_link_libraries(test PUBLIC
  GTest::GTest
  GTest::Main
  shmqueue
  OpenSSL::Crypto
)
