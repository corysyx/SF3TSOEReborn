#pragma once
#include <cstdint>
namespace rex::system {
struct Memory {
  uint8_t* base = nullptr;
  uint32_t next = 0, end = 0;
  uint8_t* virtual_membase() { return base; }
  uint32_t SystemHeapAlloc(uint32_t size, uint32_t align) {
    const uint32_t at = (next + align - 1) / align * align;
    if (at + size > end) return 0;
    next = at + size;
    return at;
  }
};
struct KernelState {
  Memory all;
  Memory* memory() { return &all; }
};
KernelState* kernel_state();
}  // namespace rex::system
