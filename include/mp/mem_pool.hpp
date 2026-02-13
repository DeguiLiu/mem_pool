#ifndef MP_MEM_POOL_HPP_
#define MP_MEM_POOL_HPP_

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include <mutex>
#include <new>
#include <type_traits>
#include <utility>

namespace mp {

/// Sentinel value for end of embedded free list.
static constexpr uint32_t kInvalidIndex = UINT32_MAX;

// ---------------------------------------------------------------------------
// FixedPool<BlockSize, MaxBlocks>
//
// Compile-time sized memory pool using an embedded free list.
// Each free block stores the index of the next free block in its first
// sizeof(uint32_t) bytes, providing O(1) allocation and deallocation.
//
// Thread-safe via std::mutex. Zero heap allocation -- all storage is inline.
//
// @tparam BlockSize  Size of each block in bytes (>= sizeof(uint32_t))
// @tparam MaxBlocks  Maximum number of blocks in the pool
// ---------------------------------------------------------------------------
template <uint32_t BlockSize, uint32_t MaxBlocks>
class FixedPool {
  static_assert(BlockSize >= sizeof(uint32_t), "BlockSize must be >= sizeof(uint32_t)");
  static_assert(MaxBlocks > 0, "MaxBlocks must be > 0");
  static_assert(MaxBlocks < kInvalidIndex, "MaxBlocks must be < UINT32_MAX");

 public:
  FixedPool() : free_head_(0), used_count_(0) {
    // Build the embedded free list: block[i].next = i + 1
    for (uint32_t i = 0; i < MaxBlocks - 1; ++i) {
      StoreIndex(i, i + 1);
    }
    StoreIndex(MaxBlocks - 1, kInvalidIndex);
  }

  ~FixedPool() = default;

  FixedPool(const FixedPool&) = delete;
  FixedPool& operator=(const FixedPool&) = delete;
  FixedPool(FixedPool&&) = delete;
  FixedPool& operator=(FixedPool&&) = delete;

  /// Allocate a block from the pool.
  /// @return Pointer to the allocated block, or nullptr if the pool is full.
  void* Allocate() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (free_head_ == kInvalidIndex) {
      return nullptr;
    }
    uint32_t idx = free_head_;
    free_head_ = LoadIndex(idx);
    ++used_count_;
    return BlockPtr(idx);
  }

  /// Free a previously allocated block.
  /// The caller must ensure ptr was returned by Allocate() on this pool.
  void Free(void* ptr) {
    std::lock_guard<std::mutex> lock(mutex_);
    uint32_t idx = PtrToIndex(ptr);
    StoreIndex(idx, free_head_);
    free_head_ = idx;
    --used_count_;
  }

  /// Check if a pointer belongs to this pool's address range and is block-aligned.
  /// Returns true for both allocated and free blocks within the pool.
  bool OwnsPointer(const void* ptr) const {
    auto addr = reinterpret_cast<uintptr_t>(ptr);
    auto base = reinterpret_cast<uintptr_t>(storage_);
    if (addr < base || addr >= base + sizeof(storage_)) {
      return false;
    }
    return (addr - base) % kAlignedBlockSize == 0;
  }

  /// Number of free blocks available.
  uint32_t FreeCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return MaxBlocks - used_count_;
  }

  /// Number of currently allocated blocks.
  uint32_t UsedCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return used_count_;
  }

  /// Total pool capacity (compile-time constant).
  static constexpr uint32_t Capacity() { return MaxBlocks; }

  /// User-specified block size.
  static constexpr uint32_t BlockSizeValue() { return BlockSize; }

  /// Actual stride between blocks (aligned).
  static constexpr size_t AlignedBlockSize() { return kAlignedBlockSize; }

  /// Print pool state to stdout for debugging.
  void DumpState(const char* label = "FixedPool") const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::printf("[%s] capacity=%u used=%u free=%u block_size=%u aligned_size=%zu\n", label, MaxBlocks, used_count_,
                MaxBlocks - used_count_, BlockSize, kAlignedBlockSize);
  }

 private:
  // Round up BlockSize to the nearest multiple of alignof(max_align_t).
  static constexpr size_t kAlignedBlockSize =
      (BlockSize + alignof(std::max_align_t) - 1) & ~(alignof(std::max_align_t) - 1);

  // Inline storage -- zero heap allocation.
  alignas(std::max_align_t) uint8_t storage_[kAlignedBlockSize * MaxBlocks];

  mutable std::mutex mutex_;
  uint32_t free_head_;
  uint32_t used_count_;

  void* BlockPtr(uint32_t idx) { return &storage_[idx * kAlignedBlockSize]; }

  uint32_t PtrToIndex(const void* ptr) const {
    auto offset = static_cast<size_t>(static_cast<const uint8_t*>(ptr) - storage_);
    return static_cast<uint32_t>(offset / kAlignedBlockSize);
  }

  void StoreIndex(uint32_t block_idx, uint32_t next_idx) {
    std::memcpy(&storage_[block_idx * kAlignedBlockSize], &next_idx, sizeof(uint32_t));
  }

  uint32_t LoadIndex(uint32_t block_idx) const {
    uint32_t idx;
    std::memcpy(&idx, &storage_[block_idx * kAlignedBlockSize], sizeof(uint32_t));
    return idx;
  }
};

// ---------------------------------------------------------------------------
// ObjectPool<T, MaxObjects>
//
// Type-safe memory pool for objects of type T.
// Uses placement new for construction and explicit destructor calls.
// Safe with -fno-exceptions (placement new never throws).
//
// @tparam T           Object type to pool
// @tparam MaxObjects  Maximum number of objects
// ---------------------------------------------------------------------------
template <typename T, uint32_t MaxObjects>
class ObjectPool {
  static constexpr uint32_t kBlockSize =
      static_cast<uint32_t>(sizeof(T) > sizeof(uint32_t) ? sizeof(T) : sizeof(uint32_t));

 public:
  ObjectPool() = default;

  ObjectPool(const ObjectPool&) = delete;
  ObjectPool& operator=(const ObjectPool&) = delete;

  /// Construct an object in the pool using placement new.
  /// @return Pointer to the constructed object, or nullptr if pool is full.
  template <typename... Args>
  T* Create(Args&&... args) {
    void* mem = pool_.Allocate();
    if (!mem) {
      return nullptr;
    }
    return ::new (mem) T(std::forward<Args>(args)...);
  }

  /// Destroy an object: call destructor and return memory to pool.
  /// No-op if obj is nullptr.
  void Destroy(T* obj) {
    if (!obj)
      return;
    obj->~T();
    pool_.Free(obj);
  }

  /// Check if a pointer belongs to this pool.
  bool OwnsPointer(const T* obj) const { return pool_.OwnsPointer(obj); }

  uint32_t FreeCount() const { return pool_.FreeCount(); }
  uint32_t UsedCount() const { return pool_.UsedCount(); }
  static constexpr uint32_t Capacity() { return MaxObjects; }

  void DumpState(const char* label = "ObjectPool") const { pool_.DumpState(label); }

 private:
  FixedPool<kBlockSize, MaxObjects> pool_;
};

}  // namespace mp

#endif  // MP_MEM_POOL_HPP_
