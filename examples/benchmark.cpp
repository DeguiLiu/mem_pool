#include "mp/mem_pool.hpp"

#include <cstdio>
#include <cstring>

#include <algorithm>
#include <chrono>
#include <thread>
#include <vector>

// Prevent compiler from optimizing away pointers
static void DoNotOptimize(void* ptr) {
  asm volatile("" : : "r,m"(ptr) : "memory");
}

static constexpr uint32_t kBlockSize = 64;

// ---------------------------------------------------------------------------
// Test 1: Single-thread sequential alloc/free throughput
// ---------------------------------------------------------------------------
static void BenchSequentialAllocFree() {
  static mp::FixedPool<kBlockSize, 1024> pool;
  constexpr uint32_t kIter = 1000000;

  auto start = std::chrono::high_resolution_clock::now();
  for (uint32_t i = 0; i < kIter; ++i) {
    void* p = pool.Allocate();
    DoNotOptimize(p);
    pool.Free(p);
  }
  auto end = std::chrono::high_resolution_clock::now();
  auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  double ops_per_sec = static_cast<double>(kIter) * 2.0 / (static_cast<double>(ns) / 1e9);
  double ns_per_pair = static_cast<double>(ns) / kIter;
  std::printf("  FixedPool:    %8.2f M ops/sec  (%5.1f ns/alloc+free pair)\n", ops_per_sec / 1e6, ns_per_pair);
}

static void BenchNewDelete() {
  constexpr uint32_t kIter = 1000000;

  auto start = std::chrono::high_resolution_clock::now();
  for (uint32_t i = 0; i < kIter; ++i) {
    void* p = ::operator new(kBlockSize);
    DoNotOptimize(p);
    ::operator delete(p);
  }
  auto end = std::chrono::high_resolution_clock::now();
  auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  double ops_per_sec = static_cast<double>(kIter) * 2.0 / (static_cast<double>(ns) / 1e9);
  double ns_per_pair = static_cast<double>(ns) / kIter;
  std::printf("  new/delete:   %8.2f M ops/sec  (%5.1f ns/alloc+free pair)\n", ops_per_sec / 1e6, ns_per_pair);
}

// ---------------------------------------------------------------------------
// Test 2: Batch alloc then batch free
// ---------------------------------------------------------------------------
static void BenchBatchAllocFree() {
  constexpr uint32_t kPoolSize = 10000;
  constexpr uint32_t kRounds = 100;
  static mp::FixedPool<kBlockSize, kPoolSize> pool;

  void* ptrs[kPoolSize];

  auto start = std::chrono::high_resolution_clock::now();
  for (uint32_t r = 0; r < kRounds; ++r) {
    for (uint32_t i = 0; i < kPoolSize; ++i) {
      ptrs[i] = pool.Allocate();
    }
    for (uint32_t i = 0; i < kPoolSize; ++i) {
      pool.Free(ptrs[i]);
    }
  }
  auto end = std::chrono::high_resolution_clock::now();
  auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  uint64_t total_ops = static_cast<uint64_t>(kPoolSize) * kRounds * 2;
  double ops_per_sec = static_cast<double>(total_ops) / (static_cast<double>(ns) / 1e9);
  std::printf("  Batch(%u x %u): %8.2f M ops/sec\n", kPoolSize, kRounds, ops_per_sec / 1e6);
}

// ---------------------------------------------------------------------------
// Test 3: Multi-thread contention
// ---------------------------------------------------------------------------
static mp::FixedPool<kBlockSize, 1024> g_mt_pool;

static void BenchMultiThread(uint32_t num_threads) {
  constexpr uint32_t kOpsPerThread = 100000;

  auto start = std::chrono::high_resolution_clock::now();

  std::vector<std::thread> threads;
  threads.reserve(num_threads);
  for (uint32_t t = 0; t < num_threads; ++t) {
    threads.emplace_back([]() {
      for (uint32_t i = 0; i < kOpsPerThread; ++i) {
        void* p = g_mt_pool.Allocate();
        if (p) {
          DoNotOptimize(p);
          g_mt_pool.Free(p);
        }
      }
    });
  }
  for (auto& t : threads) {
    t.join();
  }

  auto end = std::chrono::high_resolution_clock::now();
  auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  uint64_t total_ops = static_cast<uint64_t>(kOpsPerThread) * num_threads * 2;
  double ops_per_sec = static_cast<double>(total_ops) / (static_cast<double>(ns) / 1e9);
  std::printf("  %u thread(s):  %8.2f M ops/sec\n", num_threads, ops_per_sec / 1e6);
}

// ---------------------------------------------------------------------------
// Test 4: Latency distribution (alloc only)
// ---------------------------------------------------------------------------
static mp::FixedPool<kBlockSize, 1024> g_lat_pool;

static void BenchLatencyDistribution() {
  constexpr uint32_t kSamples = 100000;

  std::vector<int64_t> latencies(kSamples);
  for (uint32_t i = 0; i < kSamples; ++i) {
    auto t0 = std::chrono::high_resolution_clock::now();
    void* p = g_lat_pool.Allocate();
    auto t1 = std::chrono::high_resolution_clock::now();
    DoNotOptimize(p);
    g_lat_pool.Free(p);
    latencies[i] = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
  }

  std::sort(latencies.begin(), latencies.end());

  auto percentile = [&](double pct) -> int64_t {
    size_t idx = static_cast<size_t>(pct / 100.0 * (kSamples - 1));
    return latencies[idx];
  };

  std::printf("  P50:  %5lld ns\n", static_cast<long long>(percentile(50)));
  std::printf("  P95:  %5lld ns\n", static_cast<long long>(percentile(95)));
  std::printf("  P99:  %5lld ns\n", static_cast<long long>(percentile(99)));
  std::printf("  Max:  %5lld ns\n", static_cast<long long>(latencies.back()));
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------
int main() {
  std::printf("========================================\n");
  std::printf("  mem_pool Benchmark Report\n");
  std::printf("  Block size: %u bytes\n", kBlockSize);
  std::printf("========================================\n\n");

  std::printf("[1] Single-thread sequential alloc/free (1M iterations)\n");
  BenchSequentialAllocFree();
  BenchNewDelete();
  std::printf("\n");

  std::printf("[2] Batch alloc then batch free\n");
  BenchBatchAllocFree();
  std::printf("\n");

  std::printf("[3] Multi-thread contention (100K ops/thread)\n");
  BenchMultiThread(1);
  BenchMultiThread(2);
  BenchMultiThread(4);
  BenchMultiThread(8);
  std::printf("\n");

  std::printf("[4] Alloc latency distribution (100K samples)\n");
  BenchLatencyDistribution();
  std::printf("\n");

  std::printf("========================================\n");
  return 0;
}
