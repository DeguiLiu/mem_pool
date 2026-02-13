#include "mp/mem_pool.hpp"

#include <catch2/catch_test_macros.hpp>

// ---------------------------------------------------------------------------
// FixedPool basic tests
// ---------------------------------------------------------------------------

TEST_CASE("FixedPool default construct", "[fixed_pool]") {
  mp::FixedPool<64, 8> pool;
  REQUIRE(pool.Capacity() == 8);
  REQUIRE(pool.FreeCount() == 8);
  REQUIRE(pool.UsedCount() == 0);
}

TEST_CASE("FixedPool allocate one block", "[fixed_pool]") {
  mp::FixedPool<64, 4> pool;
  void* p = pool.Allocate();
  REQUIRE(p != nullptr);
  REQUIRE(pool.UsedCount() == 1);
  REQUIRE(pool.FreeCount() == 3);
  pool.Free(p);
}

TEST_CASE("FixedPool allocate and free", "[fixed_pool]") {
  mp::FixedPool<64, 4> pool;
  void* p1 = pool.Allocate();
  void* p2 = pool.Allocate();
  REQUIRE(p1 != nullptr);
  REQUIRE(p2 != nullptr);
  REQUIRE(p1 != p2);
  REQUIRE(pool.UsedCount() == 2);

  pool.Free(p1);
  REQUIRE(pool.UsedCount() == 1);
  pool.Free(p2);
  REQUIRE(pool.UsedCount() == 0);
  REQUIRE(pool.FreeCount() == 4);
}

TEST_CASE("FixedPool exhaustion returns nullptr", "[fixed_pool]") {
  mp::FixedPool<64, 4> pool;
  void* ptrs[4];
  for (int i = 0; i < 4; ++i) {
    ptrs[i] = pool.Allocate();
    REQUIRE(ptrs[i] != nullptr);
  }
  REQUIRE(pool.Allocate() == nullptr);
  REQUIRE(pool.UsedCount() == 4);
  REQUIRE(pool.FreeCount() == 0);

  for (int i = 0; i < 4; ++i) {
    pool.Free(ptrs[i]);
  }
}

TEST_CASE("FixedPool reuse after free", "[fixed_pool]") {
  mp::FixedPool<64, 2> pool;
  void* p1 = pool.Allocate();
  pool.Free(p1);
  void* p2 = pool.Allocate();
  // Freed block should be reused (LIFO)
  REQUIRE(p2 == p1);
  pool.Free(p2);
}

TEST_CASE("FixedPool free all then reallocate", "[fixed_pool]") {
  mp::FixedPool<64, 8> pool;
  void* ptrs[8];
  for (int i = 0; i < 8; ++i) {
    ptrs[i] = pool.Allocate();
    REQUIRE(ptrs[i] != nullptr);
  }
  REQUIRE(pool.Allocate() == nullptr);

  // Free all
  for (int i = 0; i < 8; ++i) {
    pool.Free(ptrs[i]);
  }
  REQUIRE(pool.FreeCount() == 8);

  // Reallocate all
  for (int i = 0; i < 8; ++i) {
    ptrs[i] = pool.Allocate();
    REQUIRE(ptrs[i] != nullptr);
  }
  REQUIRE(pool.Allocate() == nullptr);

  for (int i = 0; i < 8; ++i) {
    pool.Free(ptrs[i]);
  }
}

TEST_CASE("FixedPool OwnsPointer valid", "[fixed_pool]") {
  mp::FixedPool<64, 4> pool;
  void* p = pool.Allocate();
  REQUIRE(pool.OwnsPointer(p));
  pool.Free(p);
}

TEST_CASE("FixedPool OwnsPointer invalid external", "[fixed_pool]") {
  mp::FixedPool<64, 4> pool;
  int stack_var = 42;
  REQUIRE_FALSE(pool.OwnsPointer(&stack_var));
}

TEST_CASE("FixedPool OwnsPointer unaligned", "[fixed_pool]") {
  mp::FixedPool<64, 4> pool;
  void* p = pool.Allocate();
  // Offset by 1 byte -- should not be recognized as owned
  auto unaligned = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(p) + 1);
  REQUIRE_FALSE(pool.OwnsPointer(unaligned));
  pool.Free(p);
}

TEST_CASE("FixedPool FreeCount and UsedCount consistency", "[fixed_pool]") {
  mp::FixedPool<64, 16> pool;
  for (uint32_t i = 1; i <= 16; ++i) {
    pool.Allocate();
    REQUIRE(pool.UsedCount() == i);
    REQUIRE(pool.FreeCount() == 16 - i);
  }
}

TEST_CASE("FixedPool DumpState does not crash", "[fixed_pool]") {
  mp::FixedPool<64, 4> pool;
  pool.Allocate();
  pool.DumpState("test_pool");
  REQUIRE(pool.UsedCount() == 1);
}

TEST_CASE("FixedPool compile-time properties", "[fixed_pool]") {
  STATIC_REQUIRE(mp::FixedPool<64, 100>::Capacity() == 100);
  STATIC_REQUIRE(mp::FixedPool<64, 100>::BlockSizeValue() == 64);
  STATIC_REQUIRE(mp::FixedPool<64, 100>::AlignedBlockSize() >= 64);
}

TEST_CASE("FixedPool single block pool", "[fixed_pool]") {
  mp::FixedPool<32, 1> pool;
  REQUIRE(pool.FreeCount() == 1);
  void* p = pool.Allocate();
  REQUIRE(p != nullptr);
  REQUIRE(pool.Allocate() == nullptr);
  pool.Free(p);
  REQUIRE(pool.FreeCount() == 1);
}
