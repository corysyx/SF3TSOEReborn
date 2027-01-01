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
  // The graphics choice saved for the program's old file name: same folder, whatever the slashes; none for the old program itself.
  using sf3tsoereborn::EarlierProgramPath;
  CHECK(EarlierProgramPath(L"G:\\SF3-Online\\USF3-Online.exe") == L"G:\\SF3-Online\\sf3tsoereborn.exe");
  CHECK(EarlierProgramPath(L"C:/Spiele Köln/a b/USF3-Online.exe") == L"C:/Spiele Köln/a b/sf3tsoereborn.exe");
  CHECK(EarlierProgramPath(L"USF3-Online.exe") == L"sf3tsoereborn.exe");
  CHECK(!EarlierProgramPath(L"G:\\SF3-Online\\sf3tsoereborn.exe") && !EarlierProgramPath(L"G:\\x\\SF3TSOEReborn.EXE") && !EarlierProgramPath(L"G:\\x\\"));
  CHECK(EarlierProgramPath(L"G:\\sf3tsoereborn.exe\\USF3-Online.exe") == L"G:\\sf3tsoereborn.exe\\sf3tsoereborn.exe");
  using sf3tsoereborn::PictureRoom;
  CHECK(PictureRoom(0) == 1536 && PictureRoom(1024) == 768 && PictureRoom(8192) == 4096 && PictureRoom(12282) == 6141 && PictureRoom(24576) == 6144);
  static_assert(PictureRoom(uint64_t(1) << 40) == 6144);
  return g_failed ? 1 : 0;
}
