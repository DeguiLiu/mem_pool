#include "mp/mem_pool.hpp"

#include <cstdio>

// Basic usage example for FixedPool and ObjectPool

struct SensorData {
  uint32_t id;
  float temperature;
  float humidity;

  SensorData() : id(0), temperature(0.0f), humidity(0.0f) {}
  SensorData(uint32_t i, float t, float h) : id(i), temperature(t), humidity(h) {}
};

int main() {
  std::printf("=== FixedPool Example ===\n");
  {
    mp::FixedPool<64, 8> pool;
    pool.DumpState("initial");

    // Allocate 3 blocks
    void* p1 = pool.Allocate();
    void* p2 = pool.Allocate();
    void* p3 = pool.Allocate();
    pool.DumpState("after 3 allocs");

    // Verify ownership
    std::printf("p1 owned: %s\n", pool.OwnsPointer(p1) ? "yes" : "no");

    int stack_var = 0;
    std::printf("stack_var owned: %s\n", pool.OwnsPointer(&stack_var) ? "yes" : "no");

    // Free
    pool.Free(p1);
    pool.Free(p2);
    pool.Free(p3);
    pool.DumpState("after free all");
  }

  std::printf("\n=== ObjectPool Example ===\n");
  {
    mp::ObjectPool<SensorData, 16> pool;

    // Create sensor data objects
    SensorData* s1 = pool.Create(1, 25.5f, 60.0f);
    SensorData* s2 = pool.Create(2, 30.1f, 45.0f);
    SensorData* s3 = pool.Create(3, 22.3f, 70.5f);

    std::printf("Sensor %u: temp=%.1f humidity=%.1f\n", s1->id, s1->temperature, s1->humidity);
    std::printf("Sensor %u: temp=%.1f humidity=%.1f\n", s2->id, s2->temperature, s2->humidity);
    std::printf("Sensor %u: temp=%.1f humidity=%.1f\n", s3->id, s3->temperature, s3->humidity);

    pool.DumpState("after 3 creates");

    // Destroy and reuse
    pool.Destroy(s2);
    SensorData* s4 = pool.Create(4, 28.0f, 55.0f);
    std::printf("Sensor %u (reused memory): temp=%.1f humidity=%.1f\n", s4->id, s4->temperature, s4->humidity);

    pool.Destroy(s1);
    pool.Destroy(s3);
    pool.Destroy(s4);
    pool.DumpState("after destroy all");
  }

  std::printf("\n=== Pool Exhaustion ===\n");
  {
    mp::ObjectPool<SensorData, 3> pool;
    SensorData* objs[3];
    for (int i = 0; i < 3; ++i) {
      objs[i] = pool.Create(static_cast<uint32_t>(i), 20.0f + i, 50.0f);
    }
    SensorData* overflow = pool.Create(99, 0.0f, 0.0f);
    std::printf("Pool full, Create returned: %s\n", overflow ? "valid ptr" : "nullptr");

    for (int i = 0; i < 3; ++i) {
      pool.Destroy(objs[i]);
    }
  }

  std::printf("\nAll examples completed successfully.\n");
  return 0;
}
