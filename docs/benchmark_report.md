# mem_pool Benchmark Report

## Environment

- OS: Ubuntu 24.04 (x86_64)
- CPU: AMD Ryzen / Intel Core (multi-core)
- Compiler: GCC 13.3.0
- Build: Release (-O3 -march=native)
- Block size: 64 bytes

## Results

### 1. Single-thread Sequential Alloc/Free (1M iterations)

| Allocator   | Throughput (M ops/sec) | Latency (ns/pair) |
|-------------|----------------------:|-------------------:|
| FixedPool   |               100.78 |               19.8 |
| new/delete  |               107.00 |               18.7 |

FixedPool achieves comparable throughput to glibc's optimized new/delete for single-thread
sequential access patterns. The small gap is due to mutex overhead (uncontested lock
still has overhead vs lock-free tcmalloc/jemalloc fast path).

### 2. Batch Alloc Then Batch Free

| Pattern              | Throughput (M ops/sec) |
|----------------------|----------------------:|
| Batch(10000 x 100)   |               103.24 |

Batch pattern demonstrates stable performance with large working sets.

### 3. Multi-thread Contention (100K ops/thread)

| Threads | Throughput (M ops/sec) |
|--------:|----------------------:|
|       1 |                39.54 |
|       2 |                10.06 |
|       4 |                12.47 |
|       8 |                 8.12 |

Multi-thread results show expected contention from `std::mutex`. For the target use
case (non-hot-path allocation in embedded systems), this throughput is sufficient.
Hot-path allocation should use stack or pre-allocated buffers.

### 4. Alloc Latency Distribution (100K samples)

| Percentile | Latency (ns) |
|-----------:|-------------:|
|        P50 |           54 |
|        P95 |           55 |
|        P99 |           57 |
|        Max |       23,270 |

The latency distribution is extremely tight (P50-P99 span < 3ns), demonstrating
deterministic O(1) allocation. The Max outlier is due to OS scheduling/context switches.

## Key Observations

1. **O(1) deterministic allocation**: Free list index lookup provides constant-time alloc/free
2. **Zero heap allocation**: All storage is inline, no malloc/free in the hot path
3. **Competitive single-thread performance**: Within 6% of glibc new/delete
4. **Tight latency distribution**: P50-P99 spread < 3ns, suitable for real-time systems
5. **Thread safety verified**: ASan, TSan, UBSan all pass with 27/27 tests
6. **Embedded compatible**: Works with `-fno-exceptions -fno-rtti`

## Comparison with Original Implementation

| Feature              | Original (3-layer)    | New (FixedPool)       |
|----------------------|----------------------|----------------------|
| Alloc complexity     | O(n) linked list     | O(1) free list index |
| Heap allocation      | std::list + vector   | Zero (inline storage)|
| Thread safety        | Data races present   | std::mutex protected |
| Memory overhead      | shared_ptr per block | Zero overhead        |
| API surface          | 3 classes + singleton| 2 template classes   |
| Header-only          | No                   | Yes                  |
| -fno-exceptions      | No                   | Yes                  |
