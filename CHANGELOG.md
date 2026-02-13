# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2025

### Added
- Complete rewrite as header-only C++14 library
- `FixedPool<BlockSize, MaxBlocks>`: compile-time sized memory pool with embedded free list
  - O(1) allocation and deallocation
  - `alignas(std::max_align_t)` alignment guarantee
  - Thread-safe via `std::mutex`
  - Zero heap allocation (all storage inline)
  - `OwnsPointer()` pointer validation
  - `DumpState()` debug output
- `ObjectPool<T, MaxObjects>`: type-safe wrapper with placement new
  - Variadic `Create()` with perfect forwarding
  - Explicit `Destroy()` with destructor call
  - Safe with `-fno-exceptions` (placement new never throws)
- Comprehensive test suite (27 test cases, Catch2 v3.5.2)
  - FixedPool unit tests (13 cases)
  - ObjectPool unit tests (9 cases)
  - Concurrent tests (5 cases)
- Performance benchmarks
  - Single-thread alloc/free throughput
  - Multi-thread contention scaling
  - vs new/delete comparison
  - Latency distribution (P50/P95/P99/Max)
- GitHub Actions CI/CD workflows
  - Multi-platform build and test (Ubuntu, macOS)
  - Sanitizer tests (ASan, TSan, UBSan)
  - `-fno-exceptions -fno-rtti` compatibility
  - Code quality checks (clang-format, cpplint)
- Documentation
  - Design document (Chinese)
  - Benchmark report
  - README with API reference

### Removed
- Legacy 3-layer architecture (MemAllocDelegate/DefaultMemAllocator/MemPoolManager)
- shared_ptr overhead
- O(n) linked list traversal
- Global singleton pattern

[1.0.0]: https://gitee.com/liudegui/mem_pool/releases/tag/v1.0.0
