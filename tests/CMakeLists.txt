include(FetchContent)
set(CATCH2_VERSION v3.5.2)
FetchContent_Declare(
  Catch2
  URL https://github.com/catchorg/Catch2/archive/refs/tags/${CATCH2_VERSION}.zip
  DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(Catch2)

include(Catch)

find_package(Threads REQUIRED)

add_executable(mp_tests
    test_fixed_pool.cpp
    test_object_pool.cpp
    test_concurrent.cpp)
target_link_libraries(mp_tests Catch2::Catch2WithMain mem_pool Threads::Threads)
catch_discover_tests(mp_tests)
