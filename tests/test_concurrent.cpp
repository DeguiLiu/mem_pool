#include "mp/mem_pool.hpp"

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <set>
#include <thread>
#include <vector>

// ---------------------------------------------------------------------------
// Global pools (avoid capture-of-static-variable warnings in lambdas)
// ---------------------------------------------------------------------------
static mp::FixedPool<64, 256> g_pool_alloc_free;
static mp::FixedPool<64, 512> g_pool_batch;
static mp::FixedPool<64, 256> g_pool_unique;

struct ConcurrentCounter {
  int value;
  explicit ConcurrentCounter(int v) : value(v) {}
};
static mp::ObjectPool<ConcurrentCounter, 256> g_obj_pool;

// ---------------------------------------------------------------------------
// Concurrent FixedPool tests
// ---------------------------------------------------------------------------

static void ConcurrentAllocFree(uint32_t num_threads, uint32_t ops_per_thread) {
  REQUIRE(g_pool_alloc_free.UsedCount() == 0);

  std::atomic<uint32_t> success_count{0};
  std::vector<std::thread> threads;
  threads.reserve(num_threads);

  for (uint32_t t = 0; t < num_threads; ++t) {
    threads.emplace_back([&success_count, ops_per_thread]() {
      for (uint32_t i = 0; i < ops_per_thread; ++i) {
        void* p = g_pool_alloc_free.Allocate();
        if (p) {
          std::memset(p, 0xAB, 64);
          g_pool_alloc_free.Free(p);
          success_count.fetch_add(1, std::memory_order_relaxed);
        }
      }
    });
  }

  for (auto& t : threads) {
    t.join();
  }

  REQUIRE(g_pool_alloc_free.UsedCount() == 0);
  REQUIRE(success_count.load() == num_threads * ops_per_thread);
}

TEST_CASE("FixedPool concurrent alloc/free 2 threads", "[concurrent]") {
  ConcurrentAllocFree(2, 10000);
}

TEST_CASE("FixedPool concurrent alloc/free 4 threads", "[concurrent]") {
  ConcurrentAllocFree(4, 10000);
}

TEST_CASE("FixedPool concurrent batch alloc then free", "[concurrent]") {
  REQUIRE(g_pool_batch.UsedCount() == 0);

  constexpr uint32_t kThreads = 4;
  constexpr uint32_t kBlocksPerThread = 100;

  std::atomic<bool> alloc_failed{false};
  std::vector<std::thread> threads;
  threads.reserve(kThreads);

  for (uint32_t t = 0; t < kThreads; ++t) {
    threads.emplace_back([&alloc_failed]() {
      void* ptrs[kBlocksPerThread];
      for (uint32_t i = 0; i < kBlocksPerThread; ++i) {
        ptrs[i] = g_pool_batch.Allocate();
        if (!ptrs[i]) {
          alloc_failed.store(true, std::memory_order_relaxed);
          // Free what we have so far
          for (uint32_t j = 0; j < i; ++j) {
            g_pool_batch.Free(ptrs[j]);
          }
          return;
        }
      }
      for (uint32_t i = 0; i < kBlocksPerThread; ++i) {
        g_pool_batch.Free(ptrs[i]);
      }
    });
  }

  for (auto& t : threads) {
    t.join();
  }

  REQUIRE_FALSE(alloc_failed.load());
  REQUIRE(g_pool_batch.UsedCount() == 0);
  REQUIRE(g_pool_batch.FreeCount() == 512);
}

TEST_CASE("FixedPool concurrent unique pointers", "[concurrent]") {
  REQUIRE(g_pool_unique.UsedCount() == 0);

  constexpr uint32_t kThreads = 4;
  constexpr uint32_t kOpsPerThread = 50;

  // Collect pointers from each thread separately (no REQUIRE inside threads)
  std::vector<std::vector<void*>> thread_ptrs(kThreads);

  std::vector<std::thread> threads;
  threads.reserve(kThreads);

  for (uint32_t t = 0; t < kThreads; ++t) {
    threads.emplace_back([t, &thread_ptrs]() {
      thread_ptrs[t].reserve(kOpsPerThread);
      for (uint32_t i = 0; i < kOpsPerThread; ++i) {
        void* p = g_pool_unique.Allocate();
        if (p) {
          thread_ptrs[t].push_back(p);
        }
      }
    });
  }

  for (auto& t : threads) {
    t.join();
  }

  // Verify all pointers are unique (in main thread where REQUIRE is safe)
  std::set<void*> all_ptrs;
  size_t total = 0;
  for (const auto& ptrs : thread_ptrs) {
    for (void* p : ptrs) {
      REQUIRE(g_pool_unique.OwnsPointer(p));
      auto result = all_ptrs.insert(p);
      REQUIRE(result.second);  // must be unique
      ++total;
    }
  }
  REQUIRE(total == kThreads * kOpsPerThread);

  // Free all
  for (const auto& ptrs : thread_ptrs) {
    for (void* p : ptrs) {
      g_pool_unique.Free(p);
    }
  }

  REQUIRE(g_pool_unique.UsedCount() == 0);
}

TEST_CASE("ObjectPool concurrent create/destroy", "[concurrent]") {
  REQUIRE(g_obj_pool.UsedCount() == 0);

  constexpr uint32_t kThreads = 4;
  constexpr uint32_t kOpsPerThread = 5000;

  std::atomic<uint32_t> total_created{0};
  std::atomic<bool> value_mismatch{false};
  std::vector<std::thread> threads;
  threads.reserve(kThreads);

  for (uint32_t t = 0; t < kThreads; ++t) {
    threads.emplace_back([&total_created, &value_mismatch, t]() {
      for (uint32_t i = 0; i < kOpsPerThread; ++i) {
        int expected = static_cast<int>(t * kOpsPerThread + i);
        ConcurrentCounter* obj = g_obj_pool.Create(expected);
        if (obj) {
          if (obj->value != expected) {
            value_mismatch.store(true, std::memory_order_relaxed);
          }
          g_obj_pool.Destroy(obj);
          total_created.fetch_add(1, std::memory_order_relaxed);
        }
      }
    });
  }

  for (auto& t : threads) {
    t.join();
  }

  REQUIRE_FALSE(value_mismatch.load());
  REQUIRE(g_obj_pool.UsedCount() == 0);
  REQUIRE(total_created.load() == kThreads * kOpsPerThread);
}
