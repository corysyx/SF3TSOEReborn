#include "play_online_menu.h"

#include <array>
#include <cstdio>
#include <optional>
#include <string>

#include <imgui.h>

#include "live_intercept.h"
#include "play_online.h"

namespace sf3tsoereborn::online {

namespace {

using State = LinkStatus::State;
constexpr ImVec4 kGood{0.45f, 0.85f, 0.55f, 1.0f};
constexpr ImVec4 kBad{1.0f, 0.45f, 0.4f, 1.0f};

void Coloured(const ImVec4& colour, const char* text) {
  ImGui::PushStyleColor(ImGuiCol_Text, colour);
  ImGui::TextUnformatted(text);
  ImGui::PopStyleColor();
}

// A code to send: shown, with a button that copies it.
void ShowCode(const char* id, const std::string& code) {
  ImGui::PushID(id);
  std::array<char, 64> text{};
  std::snprintf(text.data(), text.size(), "%s", code.c_str());
  ImGui::SetNextItemWidth(310.0f);
  ImGui::InputText("##code", text.data(), text.size(), ImGuiInputTextFlags_ReadOnly);
  ImGui::SameLine();
  if (ImGui::Button("Copy")) ImGui::SetClipboardText(code.c_str());
  ImGui::PopID();
}

// A box for a code from the friend. True when the button is pressed.
bool AskCode(const char* id, const char* button, std::array<char, 128>& text) {
  ImGui::PushID(id);
  ImGui::SetNextItemWidth(310.0f);
  ImGui::InputTextWithHint("##code", "code from your friend", text.data(), text.size());
  ImGui::SameLine();
  if (ImGui::Button("Paste")) {
    const char* clipboard = ImGui::GetClipboardText();
    std::snprintf(text.data(), text.size(), "%s", clipboard ? clipboard : "");
  }
  ImGui::SameLine();
  const bool pressed = ImGui::Button(button);
  ImGui::PopID();
  return pressed;
}

}  // namespace

void DrawPlayOnline() {
  static std::array<char, 128> join_text{}, reply_text{};
  static std::string problem;

  if (!ImGui::CollapsingHeader("Play Online", ImGuiTreeNodeFlags_DefaultOpen)) return;
  if (!Enabled()) {
    ImGui::TextDisabled("To play a friend online, start the game with Online.bat.");
    return;
  }
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 440.0f);
  const LinkStatus status = OnlineStatus();
  const bool hosting = !status.code.empty();

  if (status.state == State::kOff || status.state == State::kFailed) {
    if (status.state == State::kFailed) Coloured(kBad, status.message.c_str());
    if (ImGui::Button("Host")) {
      problem.clear();
      HostOnline();
    }
    ImGui::SameLine();
    ImGui::TextUnformatted("Get a code to send to your friend.");
    ImGui::TextUnformatted("Or join with their code:");
    if (AskCode("join", "Join", join_text)) problem = JoinOnline(join_text.data()).value_or("");
  } else {
    if (status.state == State::kConnected) {
      if (status.ping_ms >= 0) {
        Coloured(kGood, ("Connected. Ping: " + std::to_string(status.ping_ms) + " ms").c_str());
      } else {
        Coloured(kGood, "Connected.");
      }
      ImGui::TextUnformatted("One of you: Player Match, then create a match. The other: Player Match, then search.");
    } else {
      ImGui::TextUnformatted(status.message.c_str());
    }
    if (hosting && status.state != State::kConnected) {
      ShowCode("host", status.code);
      ImGui::TextDisabled("This code contains your internet address. Only send it to friends.");
      ImGui::TextUnformatted("Did your friend get a reply code? Enter it here:");
      if (AskCode("reply", "OK", reply_text)) {
        problem = EnterOnlineReply(reply_text.data()).value_or("");
        if (problem.empty()) reply_text = {};
      }
    }
    if (!status.reply_code.empty()) {
      ShowCode("reply_code", status.reply_code);
      ImGui::TextDisabled("This code contains your internet address. Only send it to your friend.");
    }
    if (ImGui::Button("Stop")) {
      problem.clear();
      StopOnline();
    }
  }
  if (!problem.empty()) Coloured(kBad, problem.c_str());
  ImGui::PopTextWrapPos();
}

}  // namespace sf3tsoereborn::online
