#include "meeting_place.h"

#include <algorithm>
#include <random>
#include <utility>

namespace sf3tsoereborn::online {

namespace {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
constexpr auto kStep = 50ms;
constexpr auto kPingEvery = 40s, kDeadAfter = 100s;
constexpr auto kFirstWait = 2000ms, kLongestWait = 60000ms;
}  // namespace

MeetingPlace::MeetingPlace(MeetingOptions options) : shared_(std::make_shared<Shared>(std::move(options))) {
  shared_->meeting.Connecting();
  std::thread([shared = shared_] { shared->Talk(); }).detach();
  work_ = std::thread([shared = shared_] { shared->Work(); });
}

MeetingPlace::~MeetingPlace() {
  {
    const std::lock_guard lock(shared_->mutex);
    shared_->stop = true;
  }
  shared_->changed.notify_all();
  work_.join();  // it only ever waits for us, or a moment for a message to go out
  std::unique_lock lock(shared_->mutex);
  const auto talked = [&] { return shared_->talked; };
  if (shared_->socket) shared_->socket->Goodbye();
  if (shared_->changed.wait_for(lock, 500ms, talked)) return;
  if (shared_->socket) shared_->socket->Abort();
  shared_->changed.wait_for(lock, 500ms, talked);
}

MeetingView MeetingPlace::View() const {
  const std::lock_guard lock(shared_->mutex);
  return shared_->meeting.View();
}
void MeetingPlace::Add(std::string_view name) {
  const std::lock_guard lock(shared_->mutex);
  shared_->meeting.Add(name);
}
void MeetingPlace::AddOpponent() {
  const std::lock_guard lock(shared_->mutex);
  shared_->meeting.AddOpponent();
}
void MeetingPlace::Pick(int id) {
  const std::lock_guard lock(shared_->mutex);
  shared_->meeting.Pick(id, Clock::now());
}
bool MeetingPlace::Reaching() const {
  const std::lock_guard lock(shared_->mutex);
  return shared_->meeting.Reaching();
}
void MeetingPlace::Accept(int id) {
  const std::lock_guard lock(shared_->mutex);
  shared_->meeting.Accept(id);
}
void MeetingPlace::Remove(int id) {
  const std::lock_guard lock(shared_->mutex);
  shared_->meeting.Remove(id);
}

void MeetingPlace::InviteFriend(int id) {
  const std::lock_guard lock(shared_->mutex);
  const auto time = std::chrono::system_clock::now().time_since_epoch();
  shared_->meeting.InviteFriend(id, uint32_t(std::chrono::duration_cast<std::chrono::seconds>(time).count()));
}
void MeetingPlace::CloseInvite() {
  const std::lock_guard lock(shared_->mutex);
  shared_->meeting.CloseInvite();
}

void MeetingPlace::Shared::Log(const std::string& text) const {
  if (options.log && !stop) options.log(text);  // not after the destructor
}

bool MeetingPlace::Shared::Sleep(std::chrono::milliseconds time) {
  std::unique_lock lock(mutex);
  return !changed.wait_for(lock, time, [&] { return stop; });
}

void MeetingPlace::Shared::Talk() {
  std::minstd_rand random(std::random_device{}());
  std::chrono::milliseconds wait = kFirstWait;
  bool said = false;
  for (;;) {
    const auto ours = std::make_shared<MeetingSocket>();
    {
      const std::lock_guard lock(mutex);
      if (stop) break;
      socket = ours;
    }
    const auto started = Clock::now();
    if (ours->Connect(options.address)) {
      {
        const std::lock_guard lock(mutex);
        meeting.Connected(options.key, options.name, options.version);
        heard = Clock::now();
      }
      while (const auto text = ours->Receive()) {
        const std::lock_guard lock(mutex);
        heard = Clock::now();
        if (*text == "pong") continue;
        const auto before = meeting.View().state;
        meeting.Received(*text);
        if (before != meeting.View().state) Log("at the meeting place");
      }
    } else if (!said) {
      said = true;
      const std::lock_guard lock(mutex);
      Log("the meeting place can't be reached; trying again now and then");
    }
    {
      const std::lock_guard lock(mutex);
      socket.reset();
      if (meeting.View().state == MeetingView::State::kOnline) Log("lost the meeting place");
      meeting.Lost();
    }
    // One that held for a while was a good one. The bit of chance keeps many games from coming back at the same moment.
    if (Clock::now() - started > 60s) wait = kFirstWait;
    if (!Sleep(wait + std::chrono::milliseconds(random() % 1000))) break;
    wait = std::min<std::chrono::milliseconds>(wait * 2, kLongestWait);
  }
  {
    const std::lock_guard lock(mutex);
    talked = true;
  }
  changed.notify_all();
}

void MeetingPlace::Shared::Work() {
  auto pinged = Clock::now();
  while (Sleep(kStep)) {
    const auto now = Clock::now();
    const MeetingOptions::Now what = options.look();  // not under our lock: it takes others
    Meeting::Wish wish;
    std::vector<std::string> outgoing;
    std::shared_ptr<MeetingSocket> now_open;
    {
      const std::lock_guard lock(mutex);
      wish = meeting.Step(now, what.link, what.mine);
      now_open = socket;
      const bool online = meeting.View().state == MeetingView::State::kOnline;
      if (now_open) outgoing = meeting.TakeOutgoing();
      if (online && now - pinged > kPingEvery) {
        pinged = now;
        outgoing.push_back("ping");
      }
      // A connection can die without a word, for example when a laptop has slept.
      if (now_open && online && now - heard > kDeadAfter) now_open->Abort();
    }
    for (const std::string& text : outgoing) {
      if (!now_open->Send(text)) now_open->Abort();
    }
    if (wish.kind != Meeting::Wish::Kind::kNothing) options.act(wish);
  }
}

}  // namespace sf3tsoereborn::online
