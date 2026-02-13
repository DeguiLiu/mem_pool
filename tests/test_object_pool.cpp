#include "mp/mem_pool.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>

// ---------------------------------------------------------------------------
// Helper types for testing
// ---------------------------------------------------------------------------

struct SimpleObj {
  int x;
  int y;
  SimpleObj() : x(0), y(0) {}
  SimpleObj(int a, int b) : x(a), y(b) {}
};

static int g_dtor_count = 0;

struct DtorTracker {
  int value;
  explicit DtorTracker(int v = 0) : value(v) {}
  ~DtorTracker() { ++g_dtor_count; }
};

// Tiny object smaller than uint32_t
struct TinyObj {
  uint8_t val;
  explicit TinyObj(uint8_t v = 0) : val(v) {}
};

// ---------------------------------------------------------------------------
// ObjectPool tests
// ---------------------------------------------------------------------------

TEST_CASE("ObjectPool create and destroy", "[object_pool]") {
  mp::ObjectPool<SimpleObj, 4> pool;
  SimpleObj* obj = pool.Create(10, 20);
  REQUIRE(obj != nullptr);
  REQUIRE(obj->x == 10);
  REQUIRE(obj->y == 20);
  REQUIRE(pool.UsedCount() == 1);
  pool.Destroy(obj);
  REQUIRE(pool.UsedCount() == 0);
}

TEST_CASE("ObjectPool constructor arguments", "[object_pool]") {
  mp::ObjectPool<SimpleObj, 4> pool;
  SimpleObj* a = pool.Create();        // default
  SimpleObj* b = pool.Create(42, 99);  // parameterized
  REQUIRE(a->x == 0);
  REQUIRE(a->y == 0);
  REQUIRE(b->x == 42);
  REQUIRE(b->y == 99);
  pool.Destroy(a);
  pool.Destroy(b);
}

TEST_CASE("ObjectPool destructor called on Destroy", "[object_pool]") {
  g_dtor_count = 0;
  {
    mp::ObjectPool<DtorTracker, 4> pool;
    DtorTracker* a = pool.Create(1);
    DtorTracker* b = pool.Create(2);
    pool.Destroy(a);
    REQUIRE(g_dtor_count == 1);
    pool.Destroy(b);
    REQUIRE(g_dtor_count == 2);
  }
}

TEST_CASE("ObjectPool full returns nullptr", "[object_pool]") {
  mp::ObjectPool<SimpleObj, 2> pool;
  SimpleObj* a = pool.Create(1, 2);
  SimpleObj* b = pool.Create(3, 4);
  REQUIRE(a != nullptr);
  REQUIRE(b != nullptr);
  REQUIRE(pool.Create() == nullptr);
  pool.Destroy(a);
  pool.Destroy(b);
}

TEST_CASE("ObjectPool small object", "[object_pool]") {
  // TinyObj is 1 byte, smaller than uint32_t (4 bytes)
  // ObjectPool should handle this correctly via kBlockSize
  mp::ObjectPool<TinyObj, 8> pool;
  TinyObj* obj = pool.Create(42);
  REQUIRE(obj != nullptr);
  REQUIRE(obj->val == 42);
  pool.Destroy(obj);
}

TEST_CASE("ObjectPool OwnsPointer", "[object_pool]") {
  mp::ObjectPool<SimpleObj, 4> pool;
  SimpleObj* obj = pool.Create(1, 2);
  REQUIRE(pool.OwnsPointer(obj));

  SimpleObj stack_obj(3, 4);
  REQUIRE_FALSE(pool.OwnsPointer(&stack_obj));

  pool.Destroy(obj);
}

TEST_CASE("ObjectPool reuse after destroy", "[object_pool]") {
  mp::ObjectPool<SimpleObj, 2> pool;
  SimpleObj* a = pool.Create(1, 2);
  pool.Destroy(a);

  SimpleObj* b = pool.Create(3, 4);
  REQUIRE(b != nullptr);
  // Should reuse the same memory (LIFO)
  REQUIRE(b == a);
  REQUIRE(b->x == 3);
  REQUIRE(b->y == 4);
  pool.Destroy(b);
}

TEST_CASE("ObjectPool destroy nullptr is safe", "[object_pool]") {
  mp::ObjectPool<SimpleObj, 4> pool;
  pool.Destroy(nullptr);  // should not crash
  REQUIRE(pool.UsedCount() == 0);
}

TEST_CASE("ObjectPool DumpState does not crash", "[object_pool]") {
  mp::ObjectPool<SimpleObj, 4> pool;
  pool.Create(1, 2);
  pool.DumpState("test_obj_pool");
  REQUIRE(pool.UsedCount() == 1);
}
