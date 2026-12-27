#include "graphics_card.h"

#include "check.h"

using sf3tsoereborn::FastCardPreference;

int main() {
  CHECK(FastCardPreference(L"") == L"GpuPreference=2;");
  // Other settings Windows keeps in the same place stay.
  CHECK(FastCardPreference(L"SwapEffectUpgradeEnable=1;") == L"SwapEffectUpgradeEnable=1;GpuPreference=2;");
  CHECK(FastCardPreference(L"AutoHDREnable=1") == L"AutoHDREnable=1;GpuPreference=2;");
  // A choice that is already there is never changed.
  CHECK(!FastCardPreference(L"GpuPreference=0;"));
  CHECK(!FastCardPreference(L"GpuPreference=1;"));
  CHECK(!FastCardPreference(L"SwapEffectUpgradeEnable=1;GpuPreference=2;"));
  return g_failed ? 1 : 0;
}
