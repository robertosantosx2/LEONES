cmake_minimum_required(VERSION 3.16)
project(leones_kvarn_reference LANGUAGES CXX)

add_executable(kvarn_k4v2_reference_test kvarn_k4v2_reference_test.cpp)
target_compile_features(kvarn_k4v2_reference_test PRIVATE cxx_std_17)
target_include_directories(kvarn_k4v2_reference_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
  target_compile_options(kvarn_k4v2_reference_test PRIVATE /W4 /permissive-)
else()
  target_compile_options(kvarn_k4v2_reference_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

enable_testing()
add_test(NAME kvarn_k4v2_reference COMMAND kvarn_k4v2_reference_test)
