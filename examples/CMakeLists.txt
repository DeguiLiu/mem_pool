add_executable(mp_basic_example basic_example.cpp)
target_link_libraries(mp_basic_example mem_pool pthread)

add_executable(mp_benchmark benchmark.cpp)
target_link_libraries(mp_benchmark mem_pool pthread)
target_compile_options(mp_benchmark PRIVATE -O3 -march=native)
