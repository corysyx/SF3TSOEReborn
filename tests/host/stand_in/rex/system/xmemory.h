#pragma once
#include <cstdint>
namespace rex::memory {
template <class T> T GuestPtr(uint8_t* base, uint32_t at) { return reinterpret_cast<T>(base + at); }
}  // namespace rex::memory
