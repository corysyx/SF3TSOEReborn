#include "play_online_menu.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>
#include <string>

#include <imgui.h>

#include "live_intercept.h"
#include "play_online.h"
#include "version_note.h"

namespace sf3tsoereborn::online {

namespace {

using State = LinkStatus::State;
double g_accepted = -100;  // when the player last said yes to an invite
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

// The number only where two would look the same.
std::string Shown(const std::string& label, const std::vector<Friend>& all) {
  const auto same = [&](const Friend& one) { return NameOnly(one.label) == NameOnly(label); };
  return std::ranges::count_if(all, same) > 1 ? label : std::string(NameOnly(label));
}

void DrawFriend(const Friend& one, const std::string& name, bool open) {
  ImGui::PushID(one.id);
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(name.c_str());
  ImGui::TableNextColumn();
  ImGui::AlignTextToFramePadding();
  const bool there = one.kind == Friend::Kind::kFriend && one.now != Friend::Now::kAway && one.now != Friend::Now::kOtherVersion;
  if (there) {
    Coloured(kGood, one.invited ? "Invited" : What(one));
  } else {
    ImGui::TextUnformatted(What(one));
  }
  ImGui::TableNextColumn();
  if (one.kind == Friend::Kind::kAsks) {
    if (ImGui::Button("Accept")) AcceptFriend(one.id);
    ImGui::SameLine();
    if (ImGui::Button("No")) RemoveFriend(one.id);
  } else {
    if (there && open && one.now != Friend::Now::kPlaying) {
      if (ImGui::Button(one.invited ? "Invite again" : "Invite")) InviteFriend(one.id);
      ImGui::SameLine();
    }
    if (ImGui::Button("Remove")) ImGui::OpenPopup("remove");
    if (ImGui::BeginPopup("remove")) {
      ImGui::Text("Remove %s?", name.c_str());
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
  if (view.invite) {
    Coloured(kGood, (std::string(NameOnly(view.invite->label)) + " invites you to a match.").c_str());
    if (ImGui::Button("Join")) AcceptInvite(), g_accepted = ImGui::GetTime();
    ImGui::SameLine();
    if (ImGui::Button("Not now")) DeclineInvite();
    ImGui::Spacing();
  } else if (ImGui::GetTime() - g_accepted < 30) {
    Coloured(kGood, "Close this menu, and the game goes to the match. If it doesn't: Player Match, then join a match.");
  }
  Coloured(kGood, ("Online as " + std::string(NameOnly(view.label))).c_str());
  if (view.matches.empty()) {
    ImGui::TextUnformatted("No open matches right now. Create a Player Match and others can join you.");
    ImGui::TextUnformatted("Only players with the same version see each other's matches. If your friend's isn't there, both run Setup.bat.");
  } else {
    std::string who;
    for (size_t i = 0; i < view.matches.size() && i < 6; ++i) who += (i ? ", " : "") + std::string(NameOnly(view.matches[i].label));
    if (view.matches.size() > 6) who += " and more";
    ImGui::TextUnformatted(("Open matches: " + who + ". Search in Player Match or Ranked Match to join.").c_str());
  }
  ImGui::TextDisabled("Whoever you play can see your internet address, because the two PCs connect straight to each other.");

  ImGui::SeparatorText("Friends");
  if (const auto other = CurrentOpponent(); other && other->friendship == Opponent::Friendship::kNone) {
    if (ImGui::Button(("Add " + std::string(NameOnly(other->label)) + ", who you're playing").c_str())) AddOpponent();
  }
  if (!view.friends.empty() && ImGui::BeginTable("friends", 3, ImGuiTableFlags_RowBg)) {
    ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthFixed, 11.0f * size);
    ImGui::TableSetupColumn("what");
    ImGui::TableSetupColumn("buttons", ImGuiTableColumnFlags_WidthFixed);
    for (const Friend& one : view.friends) DrawFriend(one, Shown(one.label, view.friends), view.open);
    ImGui::EndTable();
    if (!view.open) ImGui::TextDisabled("To invite a friend, create a Player Match first. In its lobby, Invite Player brings you here.");
  }

  ImGui::SetNextItemWidth(14.0f * size);
  const bool enter = ImGui::InputTextWithHint("##friend", "their name", name.data(), name.size(), ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SameLine();
  if ((ImGui::Button("Add friend") || enter) && name[0]) AddFriend(name.data());
  if (!view.problem.empty()) Coloured(kBad, view.problem.c_str());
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
  ImGui::SeparatorText("Online play");
  if (!Enabled()) {
    ImGui::TextDisabled("Online play is switched off (the setting online_enabled).");
    return;
  }
  ImGui::PushTextWrapPos(0.0f);
  if (!FriendsPossible()) {
    DrawCodes();
  } else {
    const LinkStatus status = OnlineStatus();
    if (status.state == State::kConnected) {
      Coloured(kGood, status.ping_ms >= 0 ? ("Connected to the other player. Ping: " + std::to_string(status.ping_ms) + " ms").c_str()
                                          : "Connected to the other player.");
    }
    if (const std::string problem = VersionProblem(status, Friends()); !problem.empty()) Coloured(kBad, problem.c_str());
    DrawFriends();
    if (ImGui::CollapsingHeader("Play with a code instead")) DrawCodes();
  }
  ImGui::PopTextWrapPos();
}

}  // namespace sf3tsoereborn::online
