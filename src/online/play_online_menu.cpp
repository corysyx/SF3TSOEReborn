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
  ImGui::SetNextItemWidth(18.0f * ImGui::GetFontSize());
  ImGui::InputText("##code", text.data(), text.size(), ImGuiInputTextFlags_ReadOnly);
  ImGui::SameLine();
  if (ImGui::Button("Copy")) ImGui::SetClipboardText(code.c_str());
  ImGui::PopID();
}

// A box for a code from the friend. True when the button is pressed.
bool AskCode(const char* id, const char* button, std::array<char, 128>& text) {
  ImGui::PushID(id);
  ImGui::SetNextItemWidth(18.0f * ImGui::GetFontSize());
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

const char* What(const Friend& one) {
  if (one.kind == Friend::Kind::kAsked) return "Asked. Waiting for their yes.";
  if (one.kind == Friend::Kind::kAsks) return "Wants to be your friend";
  switch (one.now) {
    case Friend::Now::kAway: return "Away";
    case Friend::Now::kHere: return "Online";
    case Friend::Now::kOpen: return "Has a match open";
    case Friend::Now::kPlaying: return "Playing";
    case Friend::Now::kOtherVersion: return "Other version: both run Setup.bat";
  }
  return "";
}

void DrawFriend(const Friend& one) {
  ImGui::PushID(one.id);
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(one.label.c_str());
  ImGui::TableNextColumn();
  ImGui::AlignTextToFramePadding();
  const bool there = one.kind == Friend::Kind::kFriend && one.now != Friend::Now::kAway && one.now != Friend::Now::kOtherVersion;
  if (there) {
    Coloured(kGood, What(one));
  } else {
    ImGui::TextUnformatted(What(one));
  }
  ImGui::TableNextColumn();
  if (one.kind == Friend::Kind::kAsks) {
    if (ImGui::Button("Accept")) AcceptFriend(one.id);
    ImGui::SameLine();
    if (ImGui::Button("No")) RemoveFriend(one.id);
  } else {
    if (ImGui::Button("Remove")) ImGui::OpenPopup("remove");
    if (ImGui::BeginPopup("remove")) {
      ImGui::Text("Remove %s?", one.label.c_str());
      if (ImGui::Button("Yes, remove")) {
        RemoveFriend(one.id);
        ImGui::CloseCurrentPopup();
      }
      ImGui::SameLine();
      if (ImGui::Button("Keep")) ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
  }
  ImGui::PopID();
}

void DrawFriends() {
  static std::array<char, 32> name{};
  const MeetingView view = Friends();
  const float size = ImGui::GetFontSize();
  if (view.state != MeetingView::State::kOnline) {
    ImGui::TextUnformatted(view.state == MeetingView::State::kOff ? "Not online." : "Going online...");
    if (!view.problem.empty()) Coloured(kBad, view.problem.c_str());
    return;
  }
  ImGui::AlignTextToFramePadding();
  Coloured(kGood, ("Online as " + view.label).c_str());
  ImGui::SameLine();
  if (ImGui::Button("Copy##me")) ImGui::SetClipboardText(view.label.c_str());

  if (view.friends.empty()) {
    ImGui::TextUnformatted("Tell your friend your name with its number, or add theirs here. You only do this once.");
  } else if (ImGui::BeginTable("friends", 3, ImGuiTableFlags_RowBg)) {
    ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthFixed, 11.0f * size);
    ImGui::TableSetupColumn("what");
    ImGui::TableSetupColumn("buttons", ImGuiTableColumnFlags_WidthFixed);
    for (const Friend& one : view.friends) DrawFriend(one);
    ImGui::EndTable();
  }

  ImGui::SetNextItemWidth(14.0f * size);
  const bool enter = ImGui::InputTextWithHint("##friend", "Name#0123", name.data(), name.size(), ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SameLine();
  if (ImGui::Button("Paste##friend")) {
    const char* clipboard = ImGui::GetClipboardText();
    std::snprintf(name.data(), name.size(), "%s", clipboard ? clipboard : "");
  }
  ImGui::SameLine();
  if ((ImGui::Button("Add friend") || enter) && name[0]) AddFriend(name.data());
  if (!view.problem.empty()) Coloured(kBad, view.problem.c_str());
  ImGui::TextDisabled("To play: one creates a Player Match, the other searches. Friends' games see your internet address.");
}

void DrawCodes() {
  static std::array<char, 128> join_text{}, reply_text{};
  static std::string problem;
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
}

}  // namespace

void DrawPlayOnline() {
  ImGui::SeparatorText("Friends");
  if (!Enabled()) {
    ImGui::TextDisabled("To play a friend online, start the game with Online.bat.");
    return;
  }
  ImGui::PushTextWrapPos(0.0f);
  if (!FriendsPossible()) {
    DrawCodes();
  } else {
    const LinkStatus status = OnlineStatus();
    if (status.state == State::kConnected) {
      Coloured(kGood, status.ping_ms >= 0 ? ("Connected to your friend. Ping: " + std::to_string(status.ping_ms) + " ms").c_str()
                                          : "Connected to your friend.");
    }
    DrawFriends();
    if (ImGui::CollapsingHeader("Play with a code instead")) DrawCodes();
  }
  ImGui::PopTextWrapPos();
}

}  // namespace sf3tsoereborn::online
