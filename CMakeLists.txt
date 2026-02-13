cmake_minimum_required(VERSION 3.14)
project(mem_pool VERSION 1.0.0 LANGUAGES CXX)

# --- Core: header-only interface library ---
add_library(mem_pool INTERFACE)
target_include_directories(mem_pool INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_compile_features(mem_pool INTERFACE cxx_std_14)

# --- Examples ---
option(MP_BUILD_EXAMPLES "Build examples" ON)
if(MP_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# --- Tests ---
option(MP_BUILD_TESTS "Build tests" ON)
if(MP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# --- Install ---
include(CMakePackageConfigHelpers)
install(TARGETS mem_pool EXPORT mem_poolTargets)
install(DIRECTORY include/mp DESTINATION include)
install(EXPORT mem_poolTargets
    FILE mem_poolConfig.cmake
    NAMESPACE mp::
    DESTINATION lib/cmake/mem_pool)
