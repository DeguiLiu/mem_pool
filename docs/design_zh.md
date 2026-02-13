# mem_pool 设计文档

## 1. 概述

mem_pool 是一个 C++14 header-only 内存池库，提供编译期确定大小的固定块内存池。
适用于 ARM-Linux 嵌入式环境，支持 `-fno-exceptions -fno-rtti`。

## 2. 设计目标

- O(1) 分配和释放
- 零堆分配（所有存储内联）
- 线程安全
- 编译期大小确定，无运行时增长
- 指针合法性校验
- 兼容 MISRA C++14 规范

## 3. 核心数据结构

### 3.1 嵌入式空闲链表

FixedPool 使用嵌入式空闲链表（embedded free list）管理空闲块。每个空闲块的前
`sizeof(uint32_t)` 字节存储下一个空闲块的索引，实现 O(1) 分配和释放。

```
Storage layout (BlockSize=64, MaxBlocks=4):

Block 0:  [next=1][...padding...]   <- free_head_ points here
Block 1:  [next=2][...padding...]
Block 2:  [next=3][...padding...]
Block 3:  [next=INVALID][...pad...]

After Allocate() returns Block 0:
Block 0:  [user data............]   <- allocated, returned to user
Block 1:  [next=2][...padding...]   <- free_head_ points here
Block 2:  [next=3][...padding...]
Block 3:  [next=INVALID][...pad...]

After Free(Block 0):
Block 0:  [next=1][...padding...]   <- free_head_ points here (LIFO)
Block 1:  [next=2][...padding...]
Block 2:  [next=3][...padding...]
Block 3:  [next=INVALID][...pad...]
```

### 3.2 内存对齐

所有块按 `alignof(std::max_align_t)` 对齐（通常 16 字节）。实际块大小为：

```cpp
kAlignedBlockSize = (BlockSize + alignof(max_align_t) - 1) & ~(alignof(max_align_t) - 1)
```

存储区域使用 `alignas(std::max_align_t)` 确保基地址对齐。

## 4. 类设计

### 4.1 FixedPool<BlockSize, MaxBlocks>

```
+---------------------------+
| FixedPool<64, 1024>       |
+---------------------------+
| - storage_[64*1024]       |  alignas(max_align_t)
| - mutex_                  |  std::mutex
| - free_head_              |  uint32_t (index)
| - used_count_             |  uint32_t
+---------------------------+
| + Allocate() -> void*     |  O(1), mutex locked
| + Free(void*)             |  O(1), mutex locked
| + OwnsPointer(void*) bool |  O(1), no lock needed
| + FreeCount() uint32_t    |  mutex locked
| + UsedCount() uint32_t    |  mutex locked
| + Capacity() uint32_t     |  constexpr
| + DumpState(label)        |  debug output
+---------------------------+
```

### 4.2 ObjectPool<T, MaxObjects>

```
+---------------------------+
| ObjectPool<Sensor, 128>   |
+---------------------------+
| - pool_: FixedPool<...>   |  kBlockSize = max(sizeof(T), 4)
+---------------------------+
| + Create(args...) -> T*   |  placement new
| + Destroy(T*)             |  ~T() + Free()
| + OwnsPointer(T*) bool    |  delegate to FixedPool
+---------------------------+
```

## 5. 线程安全策略

- `Allocate()` 和 `Free()` 使用 `std::lock_guard<std::mutex>` 保护
- `OwnsPointer()` 是纯地址计算，不需要锁
- `FreeCount()`/`UsedCount()`/`DumpState()` 使用锁读取一致性状态
- 通过 TSan 验证无数据竞争

## 6. 资源预算

| 参数                  | 公式                                    | 示例 (64B x 1024) |
|----------------------|----------------------------------------|-------------------|
| 存储空间              | kAlignedBlockSize * MaxBlocks          | 64 KB             |
| 管理开销              | sizeof(mutex) + 2 * sizeof(uint32_t)   | ~48 B             |
| 每块开销              | 0 (空闲链表嵌入块内)                    | 0 B               |
| 总内存                | storage + management                   | ~64 KB            |

## 7. 与原有架构对比

| 特性          | 原架构 (3层)                    | 新架构 (FixedPool)          |
|--------------|--------------------------------|----------------------------|
| 分配复杂度    | O(n) 链表遍历                   | O(1) 空闲链表索引           |
| 堆分配       | std::list + std::vector        | 零堆分配                    |
| 线程安全     | 存在数据竞争                    | std::mutex 保护             |
| 内存管理开销  | shared_ptr 引用计数             | 零开销                      |
| API          | 3 个类 + 全局单例               | 2 个模板类                  |
| 头文件       | .h + .cpp 分离                  | header-only                |
| 异常安全     | 依赖异常                       | -fno-exceptions 兼容        |
