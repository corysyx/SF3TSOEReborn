// See graphics_card.h.

#include "graphics_card.h"

#ifdef _WIN32

#include <windows.h>

#include <vector>

// NVIDIA and AMD drivers look for these in the .exe itself. The toolkit has them too, but in a .dll, where they do nothing.
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace sf3tsoereborn {

namespace {
constexpr wchar_t kKey[] = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";
constexpr wchar_t kRestarted[] = L"SF3TSOEREBORN_RESTARTED";  // stops a restart loop
}  // namespace

void UseFastGraphicsCard() {
  if (GetEnvironmentVariableW(kRestarted, nullptr, 0) != 0) return;

  std::vector<wchar_t> exe(32768);
  const DWORD length = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
  if (length == 0 || length >= exe.size()) return;

  wchar_t saved[512] = L"";
  DWORD bytes = sizeof(saved);
  const LSTATUS found = RegGetValueW(HKEY_CURRENT_USER, kKey, exe.data(), RRF_RT_REG_SZ, nullptr, saved, &bytes);
  if (found != ERROR_SUCCESS && found != ERROR_FILE_NOT_FOUND) return;

  const auto text = FastCardPreference(found == ERROR_SUCCESS ? saved : L"");
  if (!text) return;
  if (RegSetKeyValueW(HKEY_CURRENT_USER, kKey, exe.data(), REG_SZ, text->c_str(),
                      static_cast<DWORD>((text->size() + 1) * sizeof(wchar_t))) != ERROR_SUCCESS) {
    return;
  }

  // If the restart fails, carry on: the choice still counts from the next start.
  if (!SetEnvironmentVariableW(kRestarted, L"1")) return;
  std::wstring command = GetCommandLineW();
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  if (CreateProcessW(exe.data(), command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &startup, &process)) {
    // Wait, so that Play.bat and run.py still see the game's own exit code.
    CloseHandle(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    ExitProcess(code);
  }
}

}  // namespace sf3tsoereborn

#else

namespace sf3tsoereborn {
void UseFastGraphicsCard() {}
}  // namespace sf3tsoereborn

#endif
