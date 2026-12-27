#pragma once
#include <cstdio>
inline int g_failed = 0;
#define CHECK(...)                                                          \
  do {                                                                      \
    if (!(__VA_ARGS__)) {                                                   \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__);    \
      ++g_failed;                                                           \
    }                                                                       \
  } while (0)
