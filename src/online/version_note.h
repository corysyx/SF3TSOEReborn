// Two players with different versions can't play each other. With a code the link says so, but only in the Esc menu, and without one the server
// just never lists the other's match. So this gives a line for the screen, whichever way they tried. Standard library only.
#pragma once

#include <string>
#include <string_view>

#include "link.h"
#include "meeting.h"

namespace sf3tsoereborn::online {

// Nothing while all is well, and while we're connected to somebody.
inline std::string VersionProblem(const LinkStatus& link, const MeetingView& friends) {
  if (link.state == LinkStatus::State::kConnected) return {};
  if (link.message == kOtherVersion) return link.message;
  std::string names;
  int count = 0;
  for (const Friend& one : friends.friends) {
    if (one.kind != Friend::Kind::kFriend || one.now != Friend::Now::kOtherVersion) continue;
    if (++count > 3) continue;
    names += (names.empty() ? "" : ", ") + std::string(NameOnly(one.label));
  }
  if (!count) return {};
  if (count > 3) names += " and more";
  return "You and " + names + " have different versions, so you can't play together. Both run Setup.bat.";
}

}  // namespace sf3tsoereborn::online
