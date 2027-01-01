// See graphics_card.h.

#include "graphics_card.h"

#ifdef _WIN32

#include <windows.h>
#include <dxgi.h>

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>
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

void TakeAwayEarlierProgram() {
  std::vector<wchar_t> exe(32768);
  const DWORD length = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
  if (length == 0 || length >= exe.size()) return;
  const std::wstring_view path(exe.data(), length);
  // Only the game under its new name does this; a build for tests may have another.
  constexpr std::wstring_view kName = L"\\USF3-Online.exe";
  if (path.size() < kName.size() || CompareStringOrdinal(path.data() + path.size() - kName.size(), static_cast<int>(kName.size()), kName.data(),
                                                         static_cast<int>(kName.size()), TRUE) != CSTR_EQUAL)
    return;
  if (const auto earlier = EarlierProgramPath(path)) DeleteFileW(earlier->c_str());  // in use, or not there: nothing happens
}

void UseFastGraphicsCard() {
  if (GetEnvironmentVariableW(kRestarted, nullptr, 0) != 0) return;

  std::vector<wchar_t> exe(32768);
  const DWORD length = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
  if (length == 0 || length >= exe.size()) return;

  wchar_t saved[512] = L"";
  DWORD bytes = sizeof(saved);
  LSTATUS found = RegGetValueW(HKEY_CURRENT_USER, kKey, exe.data(), RRF_RT_REG_SZ, nullptr, saved, &bytes);
  if (found != ERROR_SUCCESS && found != ERROR_FILE_NOT_FOUND) return;

  // What was saved under the program's old file name moves to the new one, a player's own choice included. The old entry
  // goes once that file is gone, so that Windows' graphics settings don't list a program that isn't there.
  bool moved = false;
  if (const auto earlier = EarlierProgramPath(std::wstring_view(exe.data(), length))) {
    wchar_t before[512] = L"";
    DWORD size = sizeof(before);
    if (RegGetValueW(HKEY_CURRENT_USER, kKey, earlier->c_str(), RRF_RT_REG_SZ, nullptr, before, &size) == ERROR_SUCCESS) {
      if (found == ERROR_FILE_NOT_FOUND && before[0] &&
          RegSetKeyValueW(HKEY_CURRENT_USER, kKey, exe.data(), REG_SZ, before, size) == ERROR_SUCCESS) {
        std::copy(std::begin(before), std::end(before), saved);
        found = ERROR_SUCCESS;
        moved = true;
      }
      if (GetFileAttributesW(earlier->c_str()) == INVALID_FILE_ATTRIBUTES) RegDeleteKeyValueW(HKEY_CURRENT_USER, kKey, earlier->c_str());
    }
  }

  const auto text = FastCardPreference(found == ERROR_SUCCESS ? saved : L"");
  if (!text && !moved) return;
  if (text && RegSetKeyValueW(HKEY_CURRENT_USER, kKey, exe.data(), REG_SZ, text->c_str(),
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
    // Wait, so that run.py still sees the game's own exit code.
    CloseHandle(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    ExitProcess(code);
  }
}

namespace {
// Every real graphics card: its name and its own memory in MB
std::vector<std::pair<std::string, uint64_t>> Cards() {
  std::vector<std::pair<std::string, uint64_t>> cards;
  // Loaded by hand, so that the game doesn't have to be built with it.
  const HMODULE library = LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!library) return cards;
  using Create = HRESULT(WINAPI*)(REFIID, void**);
  const auto create = reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(library, "CreateDXGIFactory1")));
  IDXGIFactory1* factory = nullptr;
  if (create && SUCCEEDED(create(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory)))) {
    IDXGIAdapter1* card = nullptr;
    for (UINT i = 0; factory->EnumAdapters1(i, &card) == S_OK; ++i) {
      DXGI_ADAPTER_DESC1 about{};
      if (SUCCEEDED(card->GetDesc1(&about)) && !(about.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
        char name[400] = "";
        WideCharToMultiByte(CP_UTF8, 0, about.Description, -1, name, sizeof name - 1, nullptr, nullptr);
        cards.emplace_back(name, about.DedicatedVideoMemory >> 20);
      }
      card->Release();
    }
    factory->Release();
  }
  FreeLibrary(library);
  return cards;
}
}  // namespace

uint64_t GraphicsMemory() {
  uint64_t most = 0;
  for (const auto& [name, memory] : Cards()) most = std::max(most, memory);
  return most;
}

std::string GraphicsCards() {
  std::string text;
  for (const auto& [name, memory] : Cards()) text += (text.empty() ? "" : ", ") + name + " " + std::to_string(memory) + " MB";
  return text;
}

}  // namespace sf3tsoereborn

#else

namespace sf3tsoereborn {
void TakeAwayEarlierProgram() {}
void UseFastGraphicsCard() {}
uint64_t GraphicsMemory() { return 0; }
std::string GraphicsCards() { return {}; }
}  // namespace sf3tsoereborn

#endif
