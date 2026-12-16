cmake_minimum_required(VERSION 3.22)
project(leones_a30s_vulkan_smoke LANGUAGES CXX)

add_executable(a30s-vulkan-compute-smoke main.cpp)
target_compile_features(a30s-vulkan-compute-smoke PRIVATE cxx_std_17)
target_compile_options(a30s-vulkan-compute-smoke PRIVATE -Wall -Wextra -Wpedantic)
find_library(VULKAN_LIBRARY vulkan REQUIRED)
target_link_libraries(a30s-vulkan-compute-smoke PRIVATE ${VULKAN_LIBRARY})

add_executable(a30s-vulkan-compute-bench benchmark.cpp)
target_compile_features(a30s-vulkan-compute-bench PRIVATE cxx_std_17)
target_compile_options(a30s-vulkan-compute-bench PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(a30s-vulkan-compute-bench PRIVATE ${VULKAN_LIBRARY})
