// What the screen says when two players have different versions.
#include "online/version_note.h"

#include "check.h"

using namespace sf3tsoereborn::online;

int main()
{
    LinkStatus link;
    MeetingView friends;
    const auto add = [&](const char* label, Friend::Now now, Friend::Kind kind = Friend::Kind::kFriend) {
        Friend one;
        one.kind = kind, one.now = now, one.id = int(friends.friends.size()) + 1, one.label = label;
        friends.friends.push_back(one);
    };
    add("Same#0001", Friend::Now::kOpen);
    add("Asks#0002", Friend::Now::kOtherVersion, Friend::Kind::kAsks);  // not a friend yet
    CHECK(VersionProblem(link, friends).empty());
    add("Dujean#0123", Friend::Now::kOtherVersion);
    CHECK(VersionProblem(link, friends) == "You and Dujean have different versions, so you can't play together. Both run Setup.bat.");
    add("Second#0004", Friend::Now::kOtherVersion);
    CHECK(VersionProblem(link, friends).starts_with("You and Dujean, Second have"));
    // With a code: both the host, who goes on waiting, and the one who joined
    for (const auto state : {LinkStatus::State::kHosting, LinkStatus::State::kFailed}) {
        link.state = state, link.message = kOtherVersion;
        CHECK(VersionProblem(link, friends) == kOtherVersion && VersionProblem(link, {}) == kOtherVersion);
    }
    link.state = LinkStatus::State::kConnected, link.message = "Connected.";
    CHECK(VersionProblem(link, friends).empty());
    if (!g_failed) std::puts("version note OK");
    return g_failed != 0;
}
