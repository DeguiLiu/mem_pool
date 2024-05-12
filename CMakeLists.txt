cmake_minimum_required(VERSION 3.10)

project(MemAllocatorProject)
set(CMAKE_CXX_FLAGS "-O0 -Wall -g -ggdb")
add_executable(mem_allocator_test mem_allocator.cpp mem_pool_manager.cpp mem_allocator_test.cpp)
add_executable(mem_pool_manager_test mem_allocator.cpp mem_pool_manager.cpp mem_pool_manager_test.cpp)
