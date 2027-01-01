// Two PCs play each other over a bad line, and after each step both screens are compared with what the two players made.
//
// Each PC is a process with a data folder of its own. The hooks, the link and what it sends are the program's own code; the game around them is a
// model (pc.cpp). Between the PCs is a line that delays, reorders, loses and repeats packets. No internet, no game files.
//
//   two_pcs_test [words]              only the scenes whose name has one of the words in it
//   SF3_PLAYER_COLOURS=<folder>       with the files of a real player as well (a copy of data/colours); they're only read
//   SF3_SEED=<number>                 another line; the number is printed
//   SF3_SELECTS=<number>              how many character selects the scene "wound back" plays with random buttons (24)
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <random>
#include <set>
#include <thread>
#include <tuple>

#include "colours/effects.h"
#include "colours/fighter_picture.h"
#include "colours/fighters.h"
#include "colours/pick_look.h"
#include "online/join_code.h"
#include "online/link.h"
#include "online/link_wire.h"
#include "online/live_socket.h"
#include "online/meeting.h"
#include "pc.h"
#if __has_include("online/version_note.h")
#include "online/version_note.h"
#define HAS_VERSION_NOTE
#endif

using namespace two_pcs;
using namespace sf3tsoereborn;
using namespace sf3tsoereborn::colours;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using What = Order::What;
using State = online::LinkStatus::State;
using Type = online::Packet::Type;

namespace {

constexpr uint32_t kThisPc = 0x7F000001;
unsigned g_seed = 1;

// ---- what's wrong, by scene ----

std::string g_scene, g_when;  // g_when: the match of the scene
std::vector<std::string> g_words;
struct Wrong { std::string scene, what, first; std::vector<std::string> when; int times = 0; };
std::vector<Wrong> g_wrong;  // each kind of mistake once for each scene
int g_checked = 0;
bool Check(bool right, const std::string& what, const std::string& more = {})
{
    ++g_checked;
    if (right) return true;
    auto found = std::ranges::find_if(g_wrong, [&](const Wrong& each) { return each.scene == g_scene && each.what == what; });
    if (found == g_wrong.end()) g_wrong.push_back({g_scene, what, more, {}, 0}), found = g_wrong.end() - 1;
    ++found->times;
    if (!g_when.empty() && std::ranges::find(found->when, g_when) == found->when.end()) found->when.push_back(g_when);
    return false;
}
void Say(const std::string& what) { std::printf("       %s\n", what.c_str()), std::fflush(stdout); }

// ---- the line ----

struct Weather { int lose = 12, repeat = 12, least = 4, most = 45; };  // percent, and milliseconds one way
class Line {
public:
    explicit Line(online::NetAddress host)
        : host_(host), near_(*online::OpenSocket({kThisPc, 0})), far_(*online::OpenSocket({kThisPc, 0})), random_(++g_seed), thread_([this] { Run(); }) {}
    ~Line()
    {
        stop_ = true;
        thread_.join();
        online::ShutSocket(near_), online::ShutSocket(far_);
    }
    online::NetAddress Address() const { return {kThisPc, online::SocketPort(near_)}; }
    // Nothing of this kind gets through, to the host or away from him
    std::atomic<int> held_to_host{0}, held_to_joiner{0};
    // As if the other PC had sent it
    void Inject(bool to_host, std::vector<uint8_t> bytes)
    {
        const std::lock_guard lock(mutex_);
        queue_.push({Clock::now(), number_++, to_host, std::move(bytes)});
    }

private:
    struct Flying {
        Clock::time_point at;
        uint64_t number;
        bool to_host;
        std::vector<uint8_t> bytes;
        bool operator<(const Flying& other) const { return at != other.at ? at > other.at : number > other.number; }
    };
    void Take(std::span<const uint8_t> bytes, bool to_host)
    {
        const int held = to_host ? held_to_host : held_to_joiner;
        if (held && bytes.size() > 4 && bytes[4] == held) return;
        const std::lock_guard lock(mutex_);
        const auto percent = [&] { return int(random_() % 100); };
        if (percent() < weather_.lose) return;
        for (int i = percent() < weather_.repeat ? 2 : 1; i > 0; --i)
            queue_.push({Clock::now() + std::chrono::milliseconds(weather_.least + int(random_()) % (weather_.most - weather_.least)), number_++, to_host, {bytes.begin(), bytes.end()}});
    }
    void Run()
    {
        std::array<uint8_t, 2048> buffer;
        while (!stop_) {
            online::WaitForPacket(std::array{near_, far_}, 2ms);
            while (const auto got = online::ReceiveNow(near_, buffer)) joiner_ = got->from, Take(std::span<const uint8_t>(buffer).first(got->size), true);
            while (const auto got = online::ReceiveNow(far_, buffer)) Take(std::span<const uint8_t>(buffer).first(got->size), false);
            const std::lock_guard lock(mutex_);
            while (!queue_.empty() && queue_.top().at <= Clock::now()) {
                const Flying& one = queue_.top();
                if (one.to_host) online::SendPacket(far_, one.bytes, host_);
                else if (joiner_.Known()) online::SendPacket(near_, one.bytes, joiner_);
                queue_.pop();
            }
        }
    }
    const online::NetAddress host_;
    online::NativeSocket near_, far_;
    online::NetAddress joiner_;
    Weather weather_;
    std::minstd_rand random_;
    std::mutex mutex_;
    std::priority_queue<Flying> queue_;
    uint64_t number_ = 0;
    std::atomic<bool> stop_ = false;
    std::thread thread_;
};

// Answers "what is my address?" for everybody
class AddressServer {
public:
    void Open() { socket_ = *online::OpenSocket({kThisPc, 0}); }
    uint16_t Port() const { return online::SocketPort(socket_); }
    void Start() { thread_ = std::thread([this] { Run(); }); }
    void Stop() { stop_ = true, thread_.join(); }

private:
    void Run()
    {
        while (!stop_) {
            online::WaitForPacket(std::array{socket_}, 20ms);
            std::array<uint8_t, 64> request;
            const auto received = online::ReceiveNow(socket_, request);
            if (!received || received->size != 20) continue;
            std::vector<uint8_t> answer = {1, 1, 0, 12};
            answer.insert(answer.end(), request.begin() + 4, request.begin() + 20);
            const uint32_t ip = received->from.ip ^ 0x2112A442, port = received->from.port ^ 0x2112;
            for (const uint32_t byte : {0u, 0x20u, 0u, 8u, 0u, 1u, port >> 8, port, ip >> 24, ip >> 16, ip >> 8, ip}) answer.push_back(uint8_t(byte));
            online::SendPacket(socket_, answer, received->from);
        }
    }
    online::NativeSocket socket_ = 0;
    std::atomic<bool> stop_ = false;
    std::thread thread_;
};

// ---- the PCs ----

struct Status { State state; std::string message, code, reply; };
struct Pc {
    const char* name;
    int place;
    std::filesystem::path folder;
    int packs;
    int pipe = -1;
    pid_t process = 0;

    void Start(uint16_t server, uint16_t game_port, const std::vector<int>& others)
    {
        int ends[2];
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, ends)) std::perror("socketpair"), std::exit(2);
        std::fflush(nullptr);
        process = fork();
        if (!process) {
            close(ends[0]);
            for (const int other : others) close(other);
            RunPc(ends[1], place, folder, packs, server, game_port);
        }
        close(ends[1]);
        pipe = ends[0];
    }
    Answer Do(Order order, const std::string& text = {}, std::string* says = nullptr)
    {
        Answer answer;
        uint32_t size = 0;
        std::string back;
        const bool there = SendText(pipe, order, text) && ReadExactly(pipe, &answer, sizeof(answer)) && ReadExactly(pipe, &size, sizeof(size)) &&
                           (back.resize(size), ReadExactly(pipe, back.data(), size));
        if (!there) {
            int how = 0;
            waitpid(process, &how, 0);
            std::printf("FAIL %s: PC %s is gone (%s %d)\n", g_scene.c_str(), name, WIFSIGNALED(how) ? "signal" : "exit", WIFSIGNALED(how) ? WTERMSIG(how) : WEXITSTATUS(how));
            std::exit(1);
        }
        if (says) *says = std::move(back);
        return answer;
    }
    std::string Ask(Order order, const std::string& text = {})
    {
        std::string says;
        Do(order, text, &says);
        return says;
    }
    Status Now(bool alone = false)
    {
        std::string says;
        const Answer answer = Do({alone ? What::kStateAs : What::kState}, {}, &says);
        const size_t one = says.find('\n'), two = says.find('\n', one + 1);
        return {State(answer.state), says.substr(0, one), says.substr(one + 1, two - one - 1), says.substr(two + 1)};
    }
    std::filesystem::path Colours() const { return folder / "data" / "colours"; }
    // The player's files, as the menu leaves them
    void Clear() const
    {
        std::filesystem::remove_all(Colours());
        std::filesystem::create_directories(Colours() / "projectiles");
    }
    static void Write(const std::filesystem::path& path, const std::string& text) { std::ofstream(path, std::ios::binary) << text; }
    static std::string Number(int fighter) { return (fighter < 10 ? "0" : "") + std::to_string(fighter) + ".txt"; }
    void Save(int fighter, const Changes& changes) const { Write(Colours() / (fighter == kHitSparks ? "hit-sparks.txt" : fighter == kLifeBars ? "life-bars.txt" : Number(fighter)), ToText(changes)); }
    void Save(int fighter, const ButtonSwaps& swaps) const { Write(Colours() / "projectiles" / Number(fighter), SwapsToText(swaps)); }
    void Hide(bool hide) const
    {
        if (hide) Write(Colours() / "hide-other-player.txt", "hidden\n");
        else std::filesystem::remove(Colours() / "hide-other-player.txt");
    }
    bool Hides() const { return std::filesystem::exists(Colours() / "hide-other-player.txt"); }
    std::string Files() const  // all of it, to see that nothing that arrives is ever written there
    {
        std::set<std::string> all;
        for (const auto& each : std::filesystem::recursive_directory_iterator(Colours()))
            if (each.is_regular_file()) all.insert(each.path().string() + "\n" + ReadText(each.path()));
        std::string text;
        for (const auto& each : all) text += each;
        return text;
    }
};

bool Until(const std::function<bool()>& right, std::chrono::milliseconds longest = 5000ms)
{
    for (const auto end = Clock::now() + longest; !right();) {
        if (Clock::now() > end) return false;
        std::this_thread::sleep_for(5ms);
    }
    return true;
}

// ---- what a player made, and what it should look like ----

std::minstd_rand g_making(7);
std::map<int, Colour> SomeColours(int from, int to)
{
    std::map<int, Colour> out;
    for (int i = from; i <= to; ++i)
        if (g_making() % 4) out[i] = {uint8_t(g_making() % 32), uint8_t(g_making() % 32), uint8_t(g_making() % 32)};
    return out;
}
// Everything there is to change for a fighter: every look, all effects, and each of his projectiles as another one in each custom look
void MakeAll(const Pc& pc, int fighter)
{
    Changes changes;
    for (int look = 0; look < kLooks; ++look)
        if (fighter != kGill || (look < kGillLooks || IsCustom(look))) changes[RowOfLook(look)] = SomeColours(2, 41);
    if (fighter == 2) changes[RowOfLook(kLooks - 7)][kBelt] = {31, 0, 31}, changes[0][kBelt] = {0, 31, 0};
    if (fighter != kGill)
        for (const Effect& effect : EffectsOf(fighter))
            if (effect.row != kNoRow) changes[effect.row] = SomeColours(1, 63);
    pc.Save(fighter, changes);
    ButtonSwaps swaps;
    const auto thrown = AllThrown();
    for (int look = 0; look < kLooks; ++look)
        for (int t = 0, n = look; t < int(thrown.size()); ++t) {
            if (thrown[size_t(t)].fighter != fighter || look % 7 == 4) continue;  // one look in each row has them as they are
            const int which = n++ * 5 % int(ProjectileLooks().size()), row = SwapRow(t, which);
            swaps[size_t(look)].looks[t] = which;
            swaps[size_t(look)].sizes[row] = kSmallest + kSizeStep * int(g_making() % 13);
            swaps[size_t(look)].colours[row] = SomeColours(1, 28);
        }
    pc.Save(fighter, swaps);
}

struct Choice { int fighter = 2, look = 0; };
struct Wearing { const Pc* owner; Choice choice; };

bool Alike(Colour a, Colour b) { return std::abs(a.red - b.red) <= 1 && std::abs(a.green - b.green) <= 1 && std::abs(a.blue - b.blue) <= 1; }
std::string Which(const Palette& seen, const Palette& wanted)  // the numbers of the colours that are wrong
{
    std::string text;
    int n = 0;
    for (int i = 1; i < kColours; ++i)
        if (!Alike(seen[size_t(i)], wanted[size_t(i)]) && ++n <= 5) text += " " + std::to_string(i);
    return std::to_string(n) + " colours:" + text;
}
int Unlike(const Palette& seen, const Palette& wanted, int leave_out = -1)
{
    int n = 0;
    for (int i = 1; i < kColours; ++i) n += i != leave_out && !Alike(seen[size_t(i)], wanted[size_t(i)]);
    return n;
}
// Both sets of sparks, and the rows for blocks and rings
void MakeSparks(const Pc& pc) { pc.Save(kHitSparks, Changes{{0, SomeColours(1, 60)}, {1, SomeColours(1, 60)}, {32, SomeColours(1, 60)}}); }

void Change(Palette& palette, const Changes& changes, int row)
{
    if (const auto found = changes.find(row); found != changes.end())
        for (const auto& [number, colour] : found->second) palette[size_t(number)] = colour;
}

// Compares a screen with what the players' files say. `side`: whose place on it.
void Judge(const Seen& seen, const Pc& viewer, const std::array<Wearing, 2>& worn, const std::string& when)
{
    g_when = when;
    std::array<Changes, 2> effects;
    for (int side = 0; side < 2; ++side) {
        const auto& [owner, choice] = worn[size_t(side)];
        const bool other = owner != &viewer, hidden = other && viewer.Hides();
        const int fighter = choice.fighter, look = choice.look, column = OutfitOf(fighter, look), pack = look / kLooksEach;
        const std::string who = std::string(other ? hidden ? "the other player (hidden)" : "the other player" : "our own") + ": ";
        const Changes changes = ReadChanges(owner->folder, fighter);
        if (!Check(seen.fighter[size_t(side)] == fighter, who + "another fighter")) continue;
        // Another outfit number is only a hint for finding the cause; the colours are what counts
        const std::string outfit = seen.outfit[size_t(side)] == column ? "" : " [outfit " + std::to_string(seen.outfit[size_t(side)]) + ", not " + std::to_string(column) + "]";

        const std::string about = std::string(kRoster[size_t(fighter)].name) + ", " + LookName(fighter, look) + ", on PC " + viewer.name + ", ";
        Palette body{};
        for (int i = 1; i < kColours; ++i) body[size_t(i)] = pack == 0 || IsCustom(look) || hidden ? OfFile(fighter, column, i) : OfPack(fighter, pack, column, i);
        if (!hidden) Change(body, changes, RowOfLook(look));
        const bool belt = !hidden && changes.contains(RowOfLook(look)) && changes.at(RowOfLook(look)).contains(kBelt);
        if (fighter == 2 && !belt) body[kBelt] = body[kBlack];
        const size_t first = 16 * size_t(side);
        const int belts = fighter == 2 ? kBelt : -1;
        if (fighter == 2) Check(Alike(seen.body[size_t(side)][kBelt], body[kBelt]), who + "Ryu's belt has the wrong colour", about + (belt ? "a colour of its own" : "black"));
        Check(Unlike(seen.body[size_t(side)], body, belts) == 0, who + "the fighter has the wrong colours" + outfit, about + Which(seen.body[size_t(side)], body));
        Palette second = body;  // Gill's is him turned around, with the fire and the ice on the other side
        for (int i = 1; fighter == kGill && i < kColours; ++i) second[size_t(i)] = body[size_t(OnTurnedGill(i))];
        Check(Unlike(seen.rows[first], body, belts) == 0 && Unlike(seen.rows[first + 8], second, belts) == 0, who + "his shadows and what else has the outfit's 15-bit colours are wrong" + outfit, about + Which(seen.rows[first], body));

        if (fighter != kGill) {
            bool right = true;
            for (int i = 0; i < 6; ++i) {
                Palette row{};
                for (int n = 1; n < kColours; ++n) row[size_t(n)] = OfFile(fighter, 16 + i, n);
                if (!hidden) Change(row, changes, 16 + i);
                right &= Unlike(seen.rows[first + 1 + size_t(i)], row, belts) == 0 && Unlike(seen.rows[first + 9 + size_t(i)], row, belts) == 0;
            }
            Check(right, who + "the effects have the wrong colours");
            if (!hidden) effects[size_t(side)] = changes;
        }

        const Swaps swaps = hidden ? Swaps{} : ReadSwaps(owner->folder, fighter)[size_t(look)];
        const auto thrown = AllThrown();
        for (int t = 0, n = 0; t < int(thrown.size()); ++t) {
            if (thrown[size_t(t)].fighter != fighter) continue;
            const SeenProjectile& is = seen.thrown[size_t(side)][size_t(n++)];
            const auto swap = swaps.looks.find(t);
            const std::string name = who + "a projectile ";
            const int row = swap == swaps.looks.end() ? 0 : SwapRow(t, swap->second);
            if (swap == swaps.looks.end() || (swap->second == thrown[size_t(t)].looks && !swaps.colours.contains(row) && SizeOf(swaps.sizes, t, swap->second) == 100)) {
                Check(is.file == 0 && is.picture == 7 && is.size == -1, name + "looks like another one, but shouldn't");
                continue;
            }
            const ProjectileLook& as = ProjectileLooks()[size_t(swap->second)];
            if (!Check(is.file == as.file && is.lent && is.picture >= as.first && is.picture <= as.last, name + "isn't the one that was chosen")) continue;
            const int size = SizeOf(swaps.sizes, t, swap->second);
            Check(size == 100 ? is.size == -1 : is.size == std::max(64 * size / 100 - 1, 0), name + "has the wrong size");
            Palette wanted{};
            for (int i = 1; i < kColours; ++i) wanted[size_t(i)] = as.row >= kFirstShared ? OfShared(as.row, i) : OfFile(as.fighter, as.row, i);
            Change(wanted, swaps.colours, row);
            const int at = is.row + as.above - kFirstFree + (as.row >= kFirstShared ? 0 : as.row - 19);  // 19: the first of his rows for projectiles
            if (!Check(at >= 0 && at < kFreeRows, name + "is drawn with a row that isn't his")) continue;
            // The blue ones start from shades that are worked out from pictures: there only the player's own colours are compared
            Palette now = seen.free[size_t(at)];
            if (as.blue)
                for (int i = 1; i < kColours; ++i)
                    if (const auto own = swaps.colours.find(row); own == swaps.colours.end() || !own->second.contains(i)) now[size_t(i)] = wanted[size_t(i)];
            Check(Unlike(now, wanted) == 0, name + "has the wrong colours", about + thrown[size_t(t)].name + " as " + as.FullName() + ", " + Which(now, wanted));
        }

        // Each side has the sparks of whoever plays it; if he made none or is hidden, this PC's own for that side
        const Changes theirs = ReadChanges(owner->folder, kHitSparks);
        const bool his = !hidden && theirs.contains(side) && !theirs.at(side).empty();
        Palette sparks{};
        for (int i = 1; i < kColours; ++i) sparks[size_t(i)] = OfSparks(side, i);
        Change(sparks, his ? theirs : ReadChanges(viewer.folder, kHitSparks), side);
        Check(Unlike(seen.rows[first + 7], sparks) == 0 && Unlike(seen.rows[first + 15], sparks) == 0, who + (his ? "the hit sparks aren't his" : "he has no sparks to show, and this PC's own for that side aren't there"),
              about + Which(seen.rows[first + 7], sparks));
    }
    // What a fighter throws in the colours of a shared row. What's seen counts, not which row it's in: his own changes, never the other one's
    const Changes own = ReadChanges(viewer.folder, kHitSparks);
    for (size_t side = 0; side < 2; ++side)
        for (const SeenThing& is : seen.things[side]) {
            if (is.shared < 0) continue;
            const bool other = worn[side].owner != &viewer;
            Palette wanted{};
            for (int i = 1; i < kColours; ++i) wanted[size_t(i)] = OfShared(is.shared, i);
            Change(wanted, effects[side].contains(is.shared) ? effects[side] : own, is.shared);
            Check(Unlike(is.colours, wanted) == 0, std::string(other ? viewer.Hides() ? "the other player (hidden)" : "the other player" : "our own") + ": what he throws in a shared row (Urien's sphere, Oro's junk) has the wrong colours",
                  std::string(kRoster[size_t(worn[side].choice.fighter)].name) + ", on PC " + viewer.name + ", row " + std::to_string(is.shared) + " drawn with " + std::to_string(is.drawn) + ", " + Which(is.colours, wanted));
        }
    // The rows that neither fighter wants: this PC's own blocks and rings, the rest original. So nothing is left of whoever was there before
    bool right = true;
    for (int row = kFirstShared; row < kEndShared; ++row) {
        if (effects[0].contains(row) || effects[1].contains(row)) continue;
        Palette wanted{};
        for (int i = 1; i < kColours; ++i) wanted[size_t(i)] = OfShared(row, i);
        Change(wanted, own, row);
        right &= Unlike(seen.rows[size_t(row)], wanted) == 0;
    }
    Check(right, "a shared row that neither fighter changed isn't this PC's own");
}

// ---- playing ----

struct Play {
    Pc& host;
    Pc& guest;
    std::unique_ptr<Line> line;
    uint64_t token = 0;
    std::array<Pc*, 2> on;      // by the side
    std::array<Wearing, 2> worn{};
    std::array<Seen, 2> before{};  // host's and guest's screen
    static inline int g_matches = 0;

    Play(Pc& host, Pc& guest) : host(host), guest(guest), on{&host, &guest} {}

    bool Connect()
    {
        if (host.Now().state != State::kHosting) host.Do({What::kHost});
        Status status;
        if (!Check(Until([&] { return (status = host.Now()).state == State::kHosting && !status.code.empty(); }), "hosting didn't start")) return false;
        auto code = *online::ReadCode(status.code);
        token = code.token;
        line = std::make_unique<Line>(code.home);
        code.internet = code.home = line->Address();
        Check(guest.Ask({What::kJoin}, online::WriteCode(code)).empty(), "the code wasn't taken");
        return Check(Until([&] { return host.Now().state == State::kConnected && guest.Now().state == State::kConnected; }, 8000ms), "the two never connected");
    }
    // `settings`: the pack that each player has set in the game's own menu, as a place in the game's table
    void NewMatch(int settings = 0)
    {
        on = {&host, &guest};
        ++g_matches;
        host.Do({What::kMatch, 0, settings, g_matches & 0xFF}), guest.Do({What::kMatch, 1, settings, g_matches & 0xFF});
    }
    std::array<Answer, 2> Both(Order order) { return {host.Do(order), guest.Do(order)}; }
    int SideOf(const Pc& pc) const { return on[0] == &pc ? 0 : 1; }
    static std::string Place(const Answer& a)
    {
        std::string text;
        for (const auto* each : {&a.step, &a.kept, &a.outfit}) text += std::to_string((*each)[0]) + "/" + std::to_string((*each)[1]) + " ";
        return text;
    }
    // Presses a button for one side on both PCs, as the game does online
    std::array<Answer, 2> Press(int side, uint32_t button, int cursors)
    {
        const auto answers = Both({What::kPick, side == 0 ? int(button) : 0, side == 1 ? int(button) : 0, cursors});
        Both({What::kPick, 0, 0, cursors});
        Check(answers[0].step == answers[1].step && answers[0].kept == answers[1].kept && (answers[0].step[0] < 3 || answers[0].outfit[0] == answers[1].outfit[0]) &&
                  (answers[0].step[1] < 3 || answers[0].outfit[1] == answers[1].outfit[1]),
              "the two PCs aren't at the same place in the character select",
              "step, row, outfit: " + Place(answers[0]) + " and " + Place(answers[1]));
        return answers;
    }
    // Picks as both players do: the fighter, his file loads, then the look. A look that the other one has taken already is refused; then the next one.
    void Select(std::array<Choice, 2> wanted, bool load_first = true)
    {
        Both({What::kSelect});
        const int cursors = wanted[0].fighter | wanted[1].fighter << 8;
        for (int side = 0; side < 2; ++side) {
            Press(side, 0x100, cursors);  // light kick: outfit 3, so nearly every look is another one than the file loads for
            if (load_first) Both({What::kLoad, side});
        }
        for (int side = 0; side < 2; ++side) {
            Choice& choice = wanted[size_t(side)];
            for (int tries = 0; tries < 60; ++tries) {
                const auto answer = Both({What::kPick, 0, 0, cursors})[0];
                const auto kept = uint16_t(answer.kept[size_t(side)]);
                if (!IsPickingLook(kept)) break;
                const PickingLook now = KeptPicking(kept);
                const int pack = choice.look / kLooksEach, column = choice.look % kLooksEach;
                if (now.pack == pack && now.column == column) {
                    if (!IsPickingLook(uint16_t(Press(side, 0x10, cursors)[0].kept[size_t(side)]))) break;
                    choice.look = pack * kLooksEach + (column + 1) % (choice.fighter == kGill && pack == 0 ? kGillLooks : kLooksEach);  // taken
                    continue;
                }
                Press(side, now.pack != pack ? kPickDown : kPickRight, cursors);
                Check(tries < 50, "the look can't be reached in the menu");
            }
            worn[size_t(side)] = {on[size_t(side)], choice};
        }
        if (!load_first) Both({What::kLoad, 0}), Both({What::kLoad, 1});
    }
    // Until both have the other's newest look and set, for good. When something never arrives, that's for the checks after it to say.
    void Settle(std::chrono::milliseconds longest = 4000ms)
    {
        const auto has = [&](Pc& pc) {
            std::string packed;
            if (!pc.Do({What::kArrived}, {}, &packed).a) return false;
            const Wearing& theirs = worn[size_t(SideOf(pc) ^ 1)];
            const auto look = UnpackLook(packed);
            const int fighter = theirs.choice.fighter;
            const auto newest = UnpackLook(PackLook({fighter, fighter == kGill ? Changes{} : ReadChanges(theirs.owner->folder, fighter), ReadSwaps(theirs.owner->folder, fighter)[size_t(theirs.choice.look)], ReadChanges(theirs.owner->folder, kHitSparks)}));
            return look && newest && look->fighter == fighter && look->effects == newest->effects && look->swaps == newest->swaps && look->sparks == newest->sparks;
        };
        // An older one that comes in late takes the newer one's place until that's sent again, a quarter of a second later. The game takes seconds
        // from the last pick to the fight, so here it's waited until nothing older can be on its way.
        const auto both = [&] { return has(host) && has(guest); };
        Until([&] { return both() && (std::this_thread::sleep_for(60ms), both()); }, longest);
    }
    void FightAndLook(const std::string& when, bool like_before = false)
    {
        Both({What::kFight});
        See(when, like_before);
    }
    void See(const std::string& when, bool like_before = false)
    {
        int n = 0;
        for (Pc* pc : {&host, &guest}) {
            const Seen seen = pc->Do({What::kSee}).seen;
            Judge(seen, *pc, worn, when);
            // Whatever is right or wrong: nothing may change from one match to the next
            if (like_before) {
                const Seen& was = before[size_t(n)];
                for (int side = 0; side < 2; ++side) {
                    const std::string who = std::string(on[size_t(side)] == pc ? "our own" : pc->Hides() ? "the other player (hidden)" : "the other player") + ": ";
                    Check(Unlike(seen.body[size_t(side)], was.body[size_t(side)]) == 0, who + "CHANGED: the fighter's colours aren't those of the match before", Which(seen.body[size_t(side)], was.body[size_t(side)]));
                    bool same = true;
                    for (size_t row = 16 * size_t(side); row < 16 * size_t(side) + 16; ++row) same &= Unlike(seen.rows[row], was.rows[row]) == 0;
                    Check(same, who + "CHANGED: shadows, effects or sparks aren't those of the match before");
                    same = true;
                    for (size_t k = 0; k < size_t(kMostThings); ++k) same &= Unlike(seen.things[size_t(side)][k].colours, was.things[size_t(side)][k].colours) == 0;
                    Check(same, who + "CHANGED: what he throws in a shared row isn't as in the match before");
                }
            }
            before[size_t(n++)] = seen;
        }
    }
    void Rematch(const std::string& when, bool like_before = true)
    {
        Both({What::kLoad, 0}), Both({What::kLoad, 1});
        FightAndLook(when, like_before);
    }
    void SwapSides() { Both({What::kSwapSides}), std::swap(on[0], on[1]), std::swap(worn[0], worn[1]); }
    void Match(std::array<Choice, 2> choices, const std::string& name = "match 1", const std::string& rematch = "rematch")
    {
        Select(choices);
        Settle();
        FightAndLook(name);
        if (!rematch.empty()) Rematch(rematch);
    }
};

int Custom(int number) { return kCustomPack * kLooksEach + number - 1; }
int Pack(int pack, int column) { return pack * kLooksEach + column; }

struct Trio { Pc &a, &b, &c; };
void Leave(Pc& pc) { pc.Do({What::kMatchOver}), pc.Do({What::kLeave}); }

// ---- the scenes ----

void Evening(Trio& pcs, bool swap_hosts)
{
    Pc &one = swap_hosts ? pcs.b : pcs.a, &two = swap_hosts ? pcs.a : pcs.b;
    for (Pc* pc : {&one, &two, &pcs.c}) {
        pc->Clear();
        for (const int fighter : {2, 14, 15}) MakeAll(*pc, fighter);
        if (pc != &pcs.c) MakeSparks(*pc);  // the third player has none: nothing of the friend's before him may stay
        pc->Save(kLifeBars, Changes{{0, SomeColours(1, 56)}});
    }
    const std::array files{one.Files(), two.Files()};
    {
        Play play(one, two);
        if (!play.Connect()) return;
        play.NewMatch(swap_hosts ? 0x0203 : 0);
        play.Match({{{14, Custom(1)}, {2, Pack(2, 1)}}});
        play.SwapSides();
        play.Rematch("rematch, sides swapped", false);
        play.SwapSides();
        play.Match({{{14, Pack(1, 2)}, {2, Custom(7)}}}, "character select, other looks");
        play.Match({{{15, Custom(4)}, {14, 5}}}, "another fighter");
        play.Match({{{2, Custom(1)}, {2, Custom(1)}}}, "same fighter, same look asked for");
        Check(play.worn[0].choice.look != play.worn[1].choice.look, "both got the same look");
        play.SwapSides();
        play.Rematch("same fighter, sides swapped", false);
        play.SwapSides();
        play.Match({{{14, 3}, {14, Pack(2, 3)}}}, "same fighter, same outfit number");
        // The friend goes away, somebody else comes, who has changed nothing for this fighter
        Leave(two);
        Check(Until([&] { return one.Now().state == State::kHosting; }), "the friend left, but the link goes on");
    }
    pcs.c.Save(14, Changes{});
    pcs.c.Save(14, ButtonSwaps{});
    {
        one.Do({What::kMatchOver});
        Play play(one, pcs.c);
        if (!play.Connect()) return;
        play.NewMatch();
        // The same fighter as the friend before had, and nothing has come from the new one yet: none of the old one's may be left
        play.line->held_to_host = int(Type::kColours);
        play.Select({{{14, Custom(2)}, {14, 0}}});
        play.Settle(900ms);
        play.FightAndLook("somebody else, before anything of him has come");
        play.line->held_to_host = 0;
        play.Match({{{14, Custom(2)}, {14, 0}}}, "somebody else, unchanged Akuma");
        play.Match({{{15, Pack(1, 3)}, {2, Custom(6)}}}, "somebody else, who hasn't got our colour pack");
        Leave(pcs.c);
        Check(Until([&] { return one.Now().state == State::kHosting; }), "the second friend left, but the link goes on");
    }
    // The first friend again. He has made his colours new in between
    MakeAll(two, 14);
    const std::string edited = two.Files();
    {
        one.Do({What::kMatchOver});
        Play play(one, two);
        if (!play.Connect()) return;
        play.NewMatch();
        play.Match({{{14, Custom(1)}, {14, Custom(3)}}}, "the first friend again, new colours");
        // Edited while the two are connected, between two matches
        MakeAll(one, 14);
        play.Match({{{14, Custom(1)}, {2, 0}}}, "edited while connected");
    }
    Check(two.Files() == edited && (swap_hosts || files[1] != edited), "a file in the player's folder changed while playing");
    Leave(two), Leave(one);
}

// Each kind of look, all of them on both sides
void Looks(Trio& pcs)
{
    pcs.a.Clear(), pcs.b.Clear();
    for (const int fighter : {0, 2, 9, 11, 12, 13, 14, 15, 19, 3}) MakeAll(pcs.a, fighter), MakeAll(pcs.b, fighter);
    Play play(pcs.a, pcs.b);
    if (!play.Connect()) return;
    play.NewMatch(0x0202);
    const std::array<int, 10> fighters{2, 14, 11, 15, 9, 12, 13, 19, 3, 0};
    int n = 0;
    for (int look = 0; look < kLooks; ++look) {
        const int f0 = fighters[size_t(n++) % 10], f1 = fighters[size_t(n + 3) % 10];
        const auto fit = [](int fighter, int which) { return fighter != kGill ? which : IsCustom(which) ? which : which % kGillLooks; };
        const std::string kind = look < 7 ? "original outfits" : IsCustom(look) ? "custom looks" : "pack " + std::to_string(look / 7);
        play.Match({{{f0, fit(f0, look)}, {f1, fit(f1, (look * 9 + 4) % kLooks)}}}, kind, kind + ", rematch");
    }
    Leave(pcs.b), Leave(pcs.a);
}

void Hidden(Trio& pcs)
{
    pcs.a.Clear(), pcs.b.Clear();
    for (const int fighter : {2, 14, 0}) MakeAll(pcs.a, fighter), MakeAll(pcs.b, fighter);
    for (const int fighter : {9, 13}) MakeAll(pcs.a, fighter), MakeAll(pcs.b, fighter);
    MakeSparks(pcs.a), MakeSparks(pcs.b);
    pcs.a.Hide(true);
    Play play(pcs.a, pcs.b);
    if (!play.Connect()) return;
    play.NewMatch();
    play.Match({{{14, Custom(1)}, {2, Pack(2, 1)}}});
    play.Match({{{14, Custom(1)}, {14, Custom(5)}}}, "same fighter");
    play.Match({{{13, Custom(1)}, {13, Custom(5)}}}, "two Uriens");
    play.Match({{{9, Custom(1)}, {13, Custom(5)}}}, "Oro and Urien");
    play.Match({{{2, 1}, {0, Custom(2)}}}, "Gill", "Gill, rematch");
    pcs.a.Hide(false);  // shown again in the menu, between two matches
    play.Match({{{14, Custom(1)}, {2, Custom(3)}}}, "shown again", "shown again, rematch");
    Leave(pcs.b), Leave(pcs.a);
}

void Unchanged(Trio& pcs)
{
    pcs.a.Clear(), pcs.b.Clear();
    for (const int fighter : {2, 14, 13, 9}) MakeAll(pcs.a, fighter);
    MakeSparks(pcs.a);
    Play play(pcs.a, pcs.b);
    if (!play.Connect()) return;
    play.NewMatch();
    play.Match({{{14, Custom(1)}, {14, Custom(1)}}});
    play.Match({{{2, 0}, {14, 0}}}, "second match");
    play.Match({{{3, 0}, {3, Custom(1)}}}, "third match, nobody changed anything");
    play.Match({{{13, Custom(1)}, {13, Custom(1)}}}, "two Uriens, one changed");
    play.SwapSides();
    play.Rematch("two Uriens, one changed, sides swapped", false);
    play.SwapSides();
    play.Match({{{13, 0}, {2, 0}}}, "one Urien");
    play.Match({{{9, 0}, {9, 0}}}, "two Oros, one changed");
    Leave(pcs.b), Leave(pcs.a);
}

// Two whose spheres are in the one set of rows that both players share: each has to have his own, on both PCs
void TwoUriens(Trio& pcs)
{
    pcs.a.Clear(), pcs.b.Clear();
    for (const int fighter : {13, 9, 12}) MakeAll(pcs.a, fighter), MakeAll(pcs.b, fighter);
    MakeSparks(pcs.b);
    Play play(pcs.a, pcs.b);
    if (!play.Connect()) return;
    play.NewMatch();
    play.Match({{{13, Custom(1)}, {13, Custom(2)}}});
    play.SwapSides();
    play.Rematch("sides swapped", false);
    play.SwapSides();
    play.Match({{{9, Custom(1)}, {9, Custom(2)}}}, "two Oros");
    play.Match({{{12, Custom(1)}, {12, Custom(2)}}}, "two Seans");
    play.Match({{{13, Custom(3)}, {9, Custom(2)}}}, "Urien and Oro");
    // The very same colours on both sides
    std::filesystem::copy(pcs.a.Colours(), pcs.b.Colours(), std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing);
    play.Match({{{13, Custom(1)}, {13, Custom(2)}}}, "two Uriens with the same sphere");
    Leave(pcs.b), Leave(pcs.a);
}

void Damaged(Trio& pcs)
{
    pcs.a.Clear(), pcs.b.Clear();
    MakeAll(pcs.a, 14), MakeAll(pcs.b, 14), MakeAll(pcs.b, 2), MakeSparks(pcs.a), MakeSparks(pcs.b);
    Play play(pcs.a, pcs.b);
    if (!play.Connect()) return;
    play.NewMatch();
    play.Select({{{14, Custom(1)}, {2, Custom(2)}}});
    play.Settle();
    const auto send = [&](std::string_view whole) {
        for (const auto& part : online::SplitColours(whole)) play.line->Inject(true, online::WritePacket(play.token, Type::kColours, part));
    };
    const std::string good = PackLook({2, ReadChanges(pcs.b.folder, 2), ReadSwaps(pcs.b.folder, 2)[size_t(Custom(2))], ReadChanges(pcs.b.folder, kHitSparks)});
    std::minstd_rand random(g_seed);
    // While these arrive the friend's own are held back, so that the damaged ones are what the PC has as the fight starts
    const auto start = [&](const std::string& what, bool normal, const std::string* sent = nullptr) {
        play.line->held_to_host = int(Type::kColours);
        std::this_thread::sleep_for(120ms);
        std::string has;
        pcs.a.Do({What::kArrived}, {}, &has);
        const auto kept = UnpackLook(has);
        if (sent) Check(kept || has == *sent, what + ": it never got there, so nothing was tested");
        for (const int side : {0, 1}) pcs.a.Do({What::kLoad, side});
        pcs.a.Do({What::kFight});
        const Seen seen = pcs.a.Do({What::kSee}).seen;
        if (kept || normal) return;
        // Refused: his effects and projectiles as normal, everything else as it should be
        bool right = true;
        for (int i = 0; i < 6; ++i) {
            Palette row{};
            for (int n = 1; n < kColours; ++n) row[size_t(n)] = OfFile(2, 16 + i, n);
            right &= Unlike(seen.rows[size_t(17 + i)], row, kBelt) == 0;
        }
        for (const SeenProjectile& each : seen.thrown[1]) right &= each.animation < 0 || each.file == 0;
        Palette sparks{};
        for (int i = 1; i < kColours; ++i) sparks[size_t(i)] = OfSparks(1, i);
        Change(sparks, ReadChanges(pcs.a.folder, kHitSparks), 1);
        right &= Unlike(seen.rows[23], sparks) == 0;
        Check(right, what + ": not refused");
        Palette own{};
        for (int i = 1; i < kColours; ++i) own[size_t(i)] = OfFile(14, 0, i);
        Change(own, ReadChanges(pcs.a.folder, 14), RowOfLook(Custom(1)));
        Check(Unlike(seen.body[0], own) == 0, what + ": our own fighter changed");
    };
    play.line->held_to_host = int(Type::kColours);
    std::vector<std::pair<std::string, std::string>> bad{
        {"cut short", good.substr(0, good.size() - 3)}, {"one byte", "\x83"}, {"another kind of message", "\x82" + good.substr(1)}, {"no such fighter", std::string("\x83\x14", 2)},
        {"fighter 255", std::string("\x83\xFF", 2)}, {"the outfit's own row", good.substr(0, 2) + std::string("\x03\x02\0\0\0\0\0\0\0\xFF\x7F", 11)},
        {"a projectile of another fighter", good.substr(0, 2) + char(0x80 + 13) + '\0' + char(100) + std::string(8, '\0')},
        {"no such projectile", good.substr(0, 2) + '\xFF' + '\0' + char(100) + std::string(8, '\0')}, {"no such look", good.substr(0, 2) + '\x80' + char(99) + char(100) + std::string(8, '\0')},
        {"size 255", good.substr(0, 2) + '\x80' + '\x01' + '\xFF' + std::string(8, '\0')}, {"size 0", good.substr(0, 2) + '\x80' + '\x01' + '\0' + std::string(8, '\0')},
        {"sparks of nobody", good.substr(0, 2) + '\x72' + char(2) + std::string(7, '\0') + "\xFF\x7F"}, {"empty sparks", good.substr(0, 2) + '\x70' + std::string(8, '\0')},
        {"sparks with see-through changed", good.substr(0, 2) + '\x71' + char(1) + std::string(7, '\0') + "\xFF\x7F"},
        {"sparks cut short", good.substr(0, 2) + '\x71' + char(6) + std::string(7, '\0') + "\xFF\x7F"},
        {"twice the same", good.substr(0, 2) + std::string("\x13\x02\0\0\0\0\0\0\0\xFF\x7F\x13\x02\0\0\0\0\0\0\0\xFF\x7F", 22)}, {"the longest there can be, all of it junk", std::string(online::kMostColours, '\x83')}};
    for (const auto& [name, whole] : bad) send(whole), start(name, false, &whole);
    // Longer than we'd ever send, in parts that say so
    const std::string long_one = good.substr(0, 2) + std::string(20000, 'x');
    const auto sum = online::SessionSum({reinterpret_cast<const uint8_t*>(long_one.data()), long_one.size()});
    for (int i = 0; i < 16; ++i) {
        std::vector<uint8_t> part(sum.begin(), sum.end());
        part.push_back(uint8_t(i)), part.push_back(16);
        part.insert(part.end(), long_one.begin() + 1300 * i, long_one.begin() + std::min(1300 * (i + 1), int(long_one.size())));
        play.line->Inject(true, online::WritePacket(play.token, Type::kColours, part));
    }
    start("20,000 bytes", true);
    for (int i = 0; i < 400; ++i) {  // parts, sums, counts and contents at random; then real ones with a few bytes changed
        std::vector<uint8_t> bytes(random() % 1400);
        for (auto& byte : bytes) byte = uint8_t(random());
        if (i % 2 && bytes.size() > 6) bytes[4] = uint8_t(random() % 5), bytes[5] = uint8_t(random() % 6);
        if (i % 4 == 0) {
            std::string whole = good;
            for (int k = 0; k < 3; ++k) whole[random() % whole.size()] = char(random());
            send(whole);
        }
        play.line->Inject(true, online::WritePacket(play.token, i % 8 == 7 ? Type::kSession : Type::kColours, bytes));
        if (i % 80 == 79) start("junk", false);
    }
    // And from somebody who isn't the friend: without the token nothing counts
    Status now = pcs.a.Now();
    Check(now.state == State::kConnected, "the junk ended the connection");
    play.line->held_to_host = 0;
    play.Settle();
    play.Rematch("after the junk", false);
    Leave(pcs.b), Leave(pcs.a);
}

// What the friend's PC sends only gets here once the match loads, or is on
void Late(Trio& pcs)
{
    pcs.a.Clear(), pcs.b.Clear();
    for (const int fighter : {2, 14}) MakeAll(pcs.a, fighter), MakeAll(pcs.b, fighter);
    MakeSparks(pcs.a), MakeSparks(pcs.b);
    Play play(pcs.a, pcs.b);
    if (!play.Connect()) return;
    play.NewMatch();
    const auto held = [&](int type) { play.line->held_to_host = play.line->held_to_joiner = type; };
    // In the match before he had another fighter's look, or the same fighter's
    play.Match({{{14, Custom(1)}, {2, Custom(1)}}}, "in time", "");
    held(int(Type::kColours));
    play.Select({{{14, Custom(2)}, {14, Custom(3)}}});
    std::this_thread::sleep_for(150ms);
    play.Both({What::kLoad, 0}), play.Both({What::kLoad, 1});  // the match loads without them
    held(0);
    play.Settle();
    play.FightAndLook("effects and projectiles arrive as it loads");
    play.Rematch("effects and projectiles arrive as it loads, rematch");
    held(int(Type::kGame));
    play.Select({{{2, Custom(2)}, {14, Custom(5)}}});
    std::this_thread::sleep_for(150ms);
    play.Both({What::kLoad, 0}), play.Both({What::kLoad, 1});
    held(0);
    play.Settle();
    play.FightAndLook("the full set arrives as it loads");
    play.Rematch("the full set arrives as it loads, rematch");
    // Later than that, in the fight. Nothing in the program looks again before the next match, so this is only told
    held(int(Type::kColours));
    play.Select({{{2, Custom(5)}, {14, Custom(6)}}});
    std::this_thread::sleep_for(150ms);
    const auto wrong = g_wrong;
    play.FightAndLook("late");
    held(0);
    play.Settle();
    g_wrong.clear();
    play.See("in the fight");
    const bool then = g_wrong.empty();
    g_wrong = wrong;
    Say(std::string("effects and projectiles that arrive during the fight (seconds late): shown ") + (then ? "in that fight" : "only from the next match on"));
    play.Rematch("arrived in the fight, rematch", false);
    Leave(pcs.b), Leave(pcs.a);
}

// With the files of a real player on one PC, all his fighters and all the looks that he changed
void RealFiles(Trio& pcs)
{
    const char* const folder = std::getenv("SF3_PLAYER_COLOURS");
    if (!folder) return Say("no SF3_PLAYER_COLOURS: left out");
    pcs.a.Clear(), pcs.b.Clear();
    for (const auto& each : std::filesystem::recursive_directory_iterator(folder))
        if (each.is_regular_file()) Pc::Write(pcs.a.Colours() / std::filesystem::relative(each.path(), folder), ReadText(each.path()));
    pcs.a.Hide(false);
    MakeAll(pcs.b, 2);
    const std::string files = pcs.a.Files();
    Play play(pcs.a, pcs.b);
    if (!play.Connect()) return;
    play.NewMatch();
    int looks = 0;
    for (int fighter = 0; fighter < kFighters; ++fighter) {
        const auto at = pcs.a.Colours() / Pc::Number(fighter), shot = pcs.a.Colours() / "projectiles" / Pc::Number(fighter);
        if (std::filesystem::exists(at)) Check(FromText(ReadText(at)).has_value(), "fighter " + std::to_string(fighter) + "'s file can't be read");
        if (std::filesystem::exists(shot)) Check(SwapsFromText(ReadText(shot), fighter).has_value(), "fighter " + std::to_string(fighter) + "'s projectiles can't be read");
        const Changes changes = ReadChanges(pcs.a.folder, fighter);
        const ButtonSwaps swaps = ReadSwaps(pcs.a.folder, fighter);
        for (int look = 0; look < kLooks; ++look) {
            if (!changes.contains(RowOfLook(look)) && swaps[size_t(look)] == Swaps{}) continue;
            ++looks;
            play.Match({{{fighter, look}, {2, (look + 1) % kLooks}}}, "the player's own files", "the player's own files, rematch");
        }
    }
    Say("looks of the real player: " + std::to_string(looks));
    Check(pcs.a.Files() == files, "the player's files changed");
    Leave(pcs.b), Leave(pcs.a);
}

// ---- versions ----

// What the server (server/src/index.js: showMatches, pick, tell) says to a player about a friend of another version who has a match open. The words are
// copied from there; the server itself isn't run here (tests/meeting does that).
online::MeetingView AtTheServer(uint32_t ours, uint32_t theirs, bool pick_anyway)
{
    online::Meeting meeting;
    meeting.Connecting();
    meeting.Connected(std::string(64, 'a'), "Ours", ours);
    const auto hello = meeting.TakeOutgoing();
    Check(hello.size() == 1 && hello[0].ends_with("\t" + std::to_string(ours)), "the server isn't told the version");
    meeting.Received("welcome\t1\tOurs#0001");
    meeting.Received(std::string("friends\n2\tDujean#0123\tfriend\t") + (ours == theirs ? "open" : "other"));
    meeting.Received(ours == theirs ? "matches\n2\tDujean#0123\tAAAA" : "matches");
    if (pick_anyway) {
        meeting.Pick(2, Clock::now());
        meeting.Received("gone\t2");
        Check(!meeting.Reaching(), "still trying to reach a match of another version");
    }
    return meeting.View();
}

void Versions(Trio& pcs)
{
    constexpr const char* kSays = "different versions";
    for (const auto& [first, second] : {std::pair{31, 32}, {32, 33}, {32, 31}, {33, 32}, {32, 32}}) {
        const bool same = first == second;
        const std::string which = "host " + std::to_string(first) + ", joins " + std::to_string(second);
        for (const char* const way : {"code", "reply code", "code, no address server"}) {
            const bool reply = std::string_view(way) == "reply code", server = std::string_view(way) != "code, no address server";
            const std::string name = std::string(way) + ", " + (same ? "same version" : "different versions");
            pcs.a.Do({What::kHostAs, first, server});
            Status host, joiner;
            if (!Check(Until([&] { return (host = pcs.a.Now(true)).state == State::kHosting && !host.code.empty(); }), "hosting didn't start")) continue;
            auto code = *online::ReadCode(host.code);
            Line line(code.home);
            code.internet = code.home = line.Address();
            // The host's router lets nothing in: the code leads nowhere, and the way back is the one that works
            const auto nobody = *online::OpenSocket({kThisPc, 0});
            if (reply) code.internet = code.home = {kThisPc, online::SocketPort(nobody)};
            pcs.b.Ask({What::kJoinAs, second, server}, online::WriteCode(code));
            if (reply) {
                Check(Until([&] { return !(joiner = pcs.b.Now(true)).reply.empty(); }), name + ": no reply code");
                Check(pcs.a.Ask({What::kReplyAs}, joiner.reply).empty(), name + ": the reply code wasn't taken");
            }
            Until([&] { return (joiner = pcs.b.Now(true)).state == (same ? State::kConnected : State::kFailed); }, 6000ms);
            std::this_thread::sleep_for(300ms);
            host = pcs.a.Now(true), joiner = pcs.b.Now(true);
            Say(which + ", by " + way + ":  host: \"" + host.message + "\"  joiner: \"" + joiner.message + "\"");
            if (same) {
                Check(host.state == State::kConnected && joiner.state == State::kConnected, name + ": not connected");
            } else {
                Check(host.state == State::kHosting && joiner.state == State::kFailed, name + ": they connected, or neither knows");
                Check(joiner.message.find(kSays) != std::string::npos, name + ": the one who joins isn't told why");
                Check(host.message.find(kSays) != std::string::npos, name + ": the host isn't told why");
            }
            pcs.b.Do({What::kLeave}), pcs.a.Do({What::kLeave});
            online::ShutSocket(nobody);
        }
        for (const auto& [ours, theirs] : {std::pair{first, second}, {second, first}}) {
            for (const bool pick : {false, true}) {
                const auto view = AtTheServer(uint32_t(ours), uint32_t(theirs), pick);
                const std::string name = std::string(pick ? "a match picked just as its host changed" : "the list of matches, and invites") + ", " + (same ? "same version" : "different versions");
                Check(view.matches.empty() == !same, name + ": the match is listed wrongly");
                Check((view.friends[0].now == online::Friend::Now::kOtherVersion) == !same, name + ": the friend's line in the Esc menu says nothing of the version");
                std::string shown;
#ifdef HAS_VERSION_NOTE
                shown = online::VersionProblem({}, view);
#endif
                Check(shown.empty() == same, name + ": " + (same ? "a warning without a reason" : "nothing on the screen; only the Esc menu has it, next to a friend's name"));
                if (!same && !pick) Say(which + ", by the server, for " + std::to_string(ours) + ": on the screen: \"" + shown + "\"");
            }
        }
    }
}

// ---- wound back ----
// The character select as online play runs it: each PC plays its own buttons at once and guesses the friend's (the same as last), and when they
// arrive and were another, it winds back to that frame and plays on from there again. Whatever the weather on the line, both PCs must end where
// a game without any delay ends, and show it.

struct Pressed {
    uint16_t buttons = 0;
    bool operator==(const Pressed&) const = default;
};
struct Script {
    std::array<int, 2> fighter{};
    std::array<std::vector<Pressed>, 2> pads;  // each side's controller, frame by frame
    int time_is_up = 0;                        // from this frame on
    int Frames() const { return int(pads[0].size()); }
};
struct Storm {
    int least = 0, most = 0;  // frames until the friend's buttons are here; more than the least when packets are lost
    int needless = 0;         // percent: winds back although the guess was right
    bool Calm() const { return most == 0 && !needless; }
};

constexpr int kQuietEnd = 16, kFurthestBack = 12;

Script MakeScript(std::minstd_rand& random)
{
    const auto upto = [&](int most) { return int(random() % unsigned(most + 1)); };
    Script script;
    constexpr std::array<int, 6> kSome{2, 14, 15, 9, 11, kGill};
    script.fighter[0] = kSome[size_t(upto(5))];
    script.fighter[1] = upto(9) < 5 ? script.fighter[0] : kSome[size_t(upto(5))];
    const int frames = 90 + upto(70);
    script.time_is_up = frames - 20 - upto(upto(3) ? 10 : 60);
    constexpr std::array<uint16_t, 6> kAttacks{0x10, 0x20, 0x40, 0x100, 0x200, 0x400};
    constexpr std::array<uint16_t, 4> kArrows{kPickUp, kPickDown, kPickLeft, kPickRight};
    for (auto& pad : script.pads) {
        pad.assign(size_t(frames + kQuietEnd), {});
        int at = upto(upto(2) ? 12 : 70);
        const auto hold = [&](uint16_t buttons, int for_frames) {
            for (int i = 0; i < for_frames && at < frames; ++i) pad[size_t(at++)].buttons |= buttons;
        };
        const bool picks = upto(9) != 0;  // or lets the time run out
        if (picks) hold(kAttacks[size_t(upto(5))], 1 + upto(6));
        const int hurry = upto(3);        // 0: presses on at once
        at += hurry ? upto(25) : upto(2);
        for (int moves = upto(14); moves > 0 && at < frames; --moves) {
            const int kind = upto(11);
            if (kind < 7) hold(kArrows[size_t(upto(3))], 1 + upto(upto(3) ? 2 : 12));
            else if (kind < 9) hold(uint16_t(kArrows[size_t(upto(3))] | kArrows[size_t(upto(3))]), 1 + upto(3));
            else if (kind == 9) hold(uint16_t(kArrows[size_t(upto(3))] | kAttacks[size_t(upto(5))]), 1 + upto(2));
            else hold(kAttacks[size_t(upto(5))], 1);
            at += hurry ? upto(upto(2) ? 3 : 14) : upto(1);
        }
        if (upto(5)) hold(upto(4) ? kAttacks[size_t(upto(5))] : uint16_t(kPickStart), 1 + upto(4));
        // And whatever a player does while he waits for the other one
        for (at += upto(10); at < frames; at += 1 + upto(12)) hold(upto(1) ? kAttacks[size_t(upto(5))] : kArrows[size_t(upto(3))], 1 + upto(3));
    }
    return script;
}

// Where the menu should end, worked out from the buttons alone: what pick_look_hook.cpp does with the pure steps of pick_look.h.
struct Ended {
    std::array<int, 2> look{-1, -1}, taken_at{-1, -1};
};
struct MenuSeen {  // of one PC, over a whole character select
    // While frames were played again: the menu's cursor changed; the menu was made anew; it was there though the look was taken
    int went_back = 0, starts_again = 0, shown_after = 0;
    int sounds = 0, sets_sent = 0, wound_back = 0, again = 0, furthest = 0;
    std::array<int, 2> came{};  // how often each player's menu came, for the screen
    std::string first;
};
struct Outcome {
    std::array<Answer, 2> end{};  // host's and guest's
    Ended ended;
    std::array<MenuSeen, 2> menus{};
};

Outcome RunSelect(Play& play, const Script& script, const Storm& storm, std::minstd_rand& random)
{
    Outcome out;
    const int frames = script.Frames(), cursors = script.fighter[0] | script.fighter[1] << 8;
    const auto began = play.Both({What::kSelect, 1});
    // When each frame's buttons of one side are known on the other PC. They come in order: a later frame never before an earlier one.
    std::array<std::vector<int>, 2> arrives;
    for (auto& each : arrives) {
        int last = 0;
        for (int f = 0; f < frames; ++f) {
            const int delay = storm.most <= storm.least ? storm.least : storm.least + int(random() % unsigned(storm.most - storm.least + 1));
            last = std::max(last, f + std::min(delay, kFurthestBack));
            each.push_back(std::min(last, f + kFurthestBack));
        }
    }
    struct View {
        Pc* pc;
        int side;                   // the one that's played here
        std::vector<Pressed> used;  // the friend's buttons that each frame was last played with
        int known = -1;             // the last frame of the friend's that's here
        Answer now{};
        std::array<bool, 2> loaded{};
    };
    std::array<View, 2> views{{{&play.host, 0, {}, -1, {}, {}}, {&play.guest, 1, {}, -1, {}, {}}}};
    const auto play_frame = [&](View& view, int f, bool again) {
        const int other = view.side ^ 1;
        const auto& their_pad = script.pads[size_t(other)];
        const Pressed theirs = f <= view.known ? their_pad[size_t(f)] : view.known >= 0 ? their_pad[size_t(view.known)] : Pressed{};
        if (size_t(f) >= view.used.size()) view.used.resize(size_t(f) + 1);
        view.used[size_t(f)] = theirs;
        std::array<int, 2> pads{};
        pads[size_t(view.side)] = script.pads[size_t(view.side)][size_t(f)].buttons, pads[size_t(other)] = theirs.buttons;
        view.pc->Do({What::kKeep, f % kKeptPlaces});
        const Answer before = view.now;
        view.now = view.pc->Do({What::kPick, pads[0], pads[1], cursors | (f >= script.time_is_up ? kTimeIsUp : 0) | (again ? kAgain : 0)});
        for (int side = 0; side < 2; ++side) {
            // The fighter's file loads as he's picked, each time that frame is played (0x8230DA48)
            if (before.step[size_t(side)] == 2 && view.now.step[size_t(side)] >= 3) view.pc->Do({What::kLoad, side});
        }
        return before;
    };
    Answer was{};  // the host's, a frame ago
    for (int n = 0; n < frames; ++n) {
        for (View& view : views) {
            MenuSeen& menu = out.menus[size_t(&view - views.data())];
            const int other = view.side ^ 1, before = view.known;
            while (view.known < n && arrives[size_t(other)][size_t(view.known + 1)] <= n) ++view.known;
            int from = -1;
            for (int f = before + 1; f <= view.known && f < n && from < 0; ++f)
                if (view.used[size_t(f)] != script.pads[size_t(other)][size_t(f)]) from = f;
            if (from < 0 && before + 1 < n && view.known > before && int(random() % 100) < storm.needless) from = before + 1;
            if (from >= 0) {
                ++menu.wound_back, menu.furthest = std::max(menu.furthest, n - from);
                view.pc->Do({What::kBack, from % kKeptPlaces});
                const Answer shown = view.now;  // what the screen had before the frames came back
                for (int f = from; f < n; ++f) {
                    play_frame(view, f, true);
                    ++menu.again;
                    // The screen is drawn by another thread, at any moment: what it can see must not go back in time meanwhile
                    const auto say = [&](int& count, const char* what, int side) {
                        if (count++) return;
                        menu.first = std::string(what) + ": player " + std::to_string(side + 1) + " on PC " + view.pc->name + ", frame " + std::to_string(f) + " played again at " +
                                     std::to_string(n);
                    };
                    for (size_t side = 0; side < 2; ++side) {
                        if (view.now.menu_starts[side] != shown.menu_starts[side]) say(menu.starts_again, "made anew", int(side));
                        if (view.now.menu_on[side] && !shown.menu_on[side]) say(menu.shown_after, "shown again", int(side));
                        if (view.now.menu_on[side] && shown.menu_on[side] && view.now.menu_look[side] != shown.menu_look[side])
                            say(menu.went_back, "the cursor went back", int(side));
                    }
                }
            }
            play_frame(view, n, false);
        }
        // The same by the buttons alone, on a line without any delay
        if (storm.Calm()) {
            const Answer& now = views[0].now;
            const Answer before = was;
            for (int side = 0; side < 2; ++side) {
                const auto kept = uint16_t(before.kept[size_t(side)]);
                if (!n || !IsPickingLook(kept)) continue;
                const int fighter = script.fighter[size_t(side)];
                const LooksThere there{LooksOf(fighter), fighter == kGill ? 0u : 6u};
                PickingLook at = KeptPicking(kept);
                const uint32_t pressed = script.pads[size_t(side)][size_t(n)].buttons & ~script.pads[size_t(side)][size_t(n - 1)].buttons;
                MovePick(at, pressed, there);
                const bool time_is_up = n >= script.time_is_up;
                const int taken = script.fighter[0] == script.fighter[1] ? out.ended.look[size_t(side ^ 1)] : -1;
                if (time_is_up) at = FreeLook(at, taken, there);
                const bool takes = (time_is_up || (pressed & (kPickAttack | kPickStart))) && at.Look() != taken;
                if (takes) out.ended.look[size_t(side)] = at.Look(), out.ended.taken_at[size_t(side)] = n;
                Check(takes == !IsPickingLook(uint16_t(now.kept[size_t(side)])), "no delay: the menu didn't close when a look was taken, or closed without");
                if (!takes) Check(uint16_t(now.kept[size_t(side)]) == KeepPicking(at), "no delay: the cursor isn't where the buttons put it");
            }
            was = now;
        }
    }
    for (size_t i = 0; i < 2; ++i) {
        out.end[i] = views[i].now;
        for (size_t side = 0; side < 2; ++side) out.menus[i].came[side] = views[i].now.menu_starts[side] - began[i].menu_starts[side];
    }
    return out;
}

void WoundBack(Trio& pcs, int rounds)
{
    pcs.a.Clear(), pcs.b.Clear();
    for (const int fighter : {2, 14, 15, 9, 11, kGill}) MakeAll(pcs.a, fighter), MakeAll(pcs.b, fighter);
    Play play(pcs.a, pcs.b);
    if (!play.Connect()) return;
    std::minstd_rand random(g_seed * 7919 + 11);
    MenuSeen all;
    int calm_sounds = 0, calm_sets = 0;
    const auto select = [&](const Script& script, const Storm& storm, const std::string& what) {
        const std::string name = what + " (fighters " + std::to_string(script.fighter[0]) + " and " + std::to_string(script.fighter[1]) + ", line " + std::to_string(storm.least) + " to " +
                                 std::to_string(storm.most) + " frames)";
        g_when = name;
        // Without delay first: where the buttons lead. Then another select, so that what's left behind is of other fighters and looks, and then
        // the same buttons on the bad line.
        const auto counted = [&] {
            const std::array now{play.host.Do({What::kState}), play.guest.Do({What::kState})};
            return std::array{now[0].sounds + now[1].sounds, now[0].sets_sent + now[1].sets_sent};
        };
        const auto before = counted();
        const Outcome calm = RunSelect(play, script, Storm{}, random);
        const auto between = counted();
        const auto place = [](const Answer& a) { return Play::Place(a); };
        Check(calm.end[0].step == calm.end[1].step && calm.end[0].kept == calm.end[1].kept && calm.end[0].outfit == calm.end[1].outfit, "no delay: the two PCs end at different places",
              place(calm.end[0]) + " and " + place(calm.end[1]));
        if (!Check(calm.ended.look[0] >= 0 && calm.ended.look[1] >= 0, "no delay: somebody never got a look")) return;
        for (int side = 0; side < 2; ++side) play.worn[size_t(side)] = {play.on[size_t(side)], {script.fighter[size_t(side)], calm.ended.look[size_t(side)]}};
        play.Settle(1500ms);
        play.FightAndLook(name + ", no delay");
        RunSelect(play, MakeScript(random), Storm{}, random);
        const auto then = counted();
        const Outcome stormy = RunSelect(play, script, storm, random);
        const auto after = counted();
        g_when = name + ", wound back";
        for (size_t i = 0; i < 2; ++i) {
            const std::string pc = std::string("PC ") + (i ? "B" : "A");
            Check(stormy.end[i].step == calm.end[i].step && stormy.end[i].kept == calm.end[i].kept && stormy.end[i].outfit == calm.end[i].outfit,
                  "wound back: " + pc + " ends at another place than without delay", "step, row, outfit: " + place(stormy.end[i]) + " and without delay " + place(calm.end[i]));
            Check(!stormy.end[i].menu_on[0] && !stormy.end[i].menu_on[1] && !calm.end[i].menu_on[0] && !calm.end[i].menu_on[1], "the menu is still on the screen at the end");
            const MenuSeen& menu = stormy.menus[i];
            // With the time run out a look is taken before its menu ever shows, and the friend's can be gone before it's known here. With the same
            // fighter twice a look can be taken on this PC and, once the friend's buttons are here, turn out to have been his a frame earlier:
            // the menu is back then, as it is on the friend's PC.
            const bool same_fighter = script.fighter[0] == script.fighter[1];
            for (size_t side = 0; side < 2; ++side) {
                const std::string who = pc + ", player " + std::to_string(side + 1) + ": " + std::to_string(menu.came[side]) + " times, without delay " + std::to_string(calm.menus[i].came[side]);
                Check(calm.menus[i].came[side] <= 1 && menu.came[side] <= (same_fighter ? 2 : 1), "a player's menu came more often than it can", who);
                if (side == i && !same_fighter) Check(menu.came[side] == calm.menus[i].came[side], "wound back: the player's own menu didn't come as without delay", who);
            }
            Check(!menu.went_back, "wound back: the menu's cursor went back to where it was some frames ago, for the screen to see", menu.first);
            Check(!menu.shown_after, "wound back: a menu that was gone came back, for the screen to see", menu.first);
            Check(!menu.starts_again, "wound back: the menu was made anew (its pictures are read from disk again)", menu.first);
            all.went_back += menu.went_back, all.shown_after += menu.shown_after, all.starts_again += menu.starts_again, all.wound_back += menu.wound_back, all.again += menu.again;
            all.furthest = std::max(all.furthest, menu.furthest);
        }
        all.sounds += after[0] - then[0], all.sets_sent += after[1] - then[1], calm_sounds += between[0] - before[0], calm_sets += between[1] - before[1];
        // Judged by the looks that the buttons lead to
        play.Settle(1500ms);
        play.FightAndLook(name + ", wound back");
    };
    // The same fighter for both, and the second one is picked just before the first one takes another look than his button's. The game gives the
    // second another outfit when the first has his already (0x822217C8), and asks the first player himself for it, who isn't among what's saved.
    play.NewMatch(0);
    for (const auto& [first, second, moves] : {std::tuple{0x10, 0x20, kPickRight}, {0x20, 0x20, kPickRight}, {0x100, 0x200, kPickRight}, {0x200, 0x200, kPickLeft}}) {
        Script script;
        script.fighter = {2, 2}, script.time_is_up = 70;
        for (auto& pad : script.pads) pad.assign(size_t(80 + kQuietEnd), {});
        script.pads[0][5].buttons = uint16_t(first);   // his menu comes 8 frames later
        script.pads[0][15].buttons = uint16_t(moves);
        script.pads[0][18].buttons = 0x40;
        script.pads[1][16].buttons = uint16_t(second);
        script.pads[1][40].buttons = 0x40;
        select(script, {5, 5, 0}, "picked while the other one takes");
    }
    for (int round = 0; round < rounds; ++round) {
        if (round % 4 == 0) play.NewMatch(round % 8 ? 0x0203 : 0);
        Storm storm{int(random() % 3), 2 + int(random() % 11), int(random() % 3) ? 0 : 30};
        if (round % 5 == 4) storm = {0, 1, 100};  // hardly any delay, but every frame comes back once
        select(MakeScript(random), storm, "select " + std::to_string(round + 1));
    }
    // Two players on one PC, on each of the two: nothing is wound back there, and both looks are that PC's own
    play.NewMatch(0);
    play.Both({What::kMatchOver});
    for (int round = 0; round < std::min(rounds, 12); ++round) {
        const Script script = MakeScript(random);
        g_when = "offline select " + std::to_string(round + 1) + " (fighters " + std::to_string(script.fighter[0]) + " and " + std::to_string(script.fighter[1]) + ")";
        const Outcome calm = RunSelect(play, script, Storm{}, random);
        Check(calm.end[0].step == calm.end[1].step && calm.end[0].kept == calm.end[1].kept && calm.end[0].outfit == calm.end[1].outfit, "offline: two PCs with the same buttons end at different places");
        if (!Check(calm.ended.look[0] >= 0 && calm.ended.look[1] >= 0, "offline: somebody never got a look")) continue;
        play.Both({What::kFight});
        for (Pc* pc : {&play.host, &play.guest})
            Judge(pc->Do({What::kSee}).seen, *pc, {{{pc, {script.fighter[0], calm.ended.look[0]}}, {pc, {script.fighter[1], calm.ended.look[1]}}}}, g_when);
    }
    Say("frames wound back " + std::to_string(all.wound_back) + " times, " + std::to_string(all.again) + " played again, " + std::to_string(all.furthest) + " at most; on the screen meanwhile: cursor back " +
        std::to_string(all.went_back) + ", menu back " + std::to_string(all.shown_after) + ", made anew " + std::to_string(all.starts_again));
    Say("sounds: " + std::to_string(all.sounds) + " wound back, " + std::to_string(calm_sounds) + " without delay; full sets sent: " + std::to_string(all.sets_sent) + " and " + std::to_string(calm_sets));
    Leave(pcs.b), Leave(pcs.a);
}

// Training: player 2 is picked with player 1's controller, and nobody is signed in for him. The game keeps a pack's colours with the player
// who's signed in, so for him our menu has to: every kind of look has to come out in the fight as it does for player 1, at once and in the
// rematch, and player 1 keeps his own.
void NobodySignedIn(Trio& pcs)
{
    Play play(pcs.a, pcs.b);
    for (Pc* pc : {&pcs.a, &pcs.b}) pc->Clear(), MakeAll(*pc, 7), MakeAll(*pc, 13), MakeAll(*pc, 2), MakeAll(*pc, kGill);
    play.NewMatch(0);
    play.Both({What::kMatchOver});
    play.Both({What::kNobody, 1});
    const int pack = kLooksEach, custom = kCustomPack * kLooksEach;
    const std::vector<std::array<Choice, 2>> all{
        {{{13, 2 * pack + 1}, {7, pack + 4}}},      // his video: Urien in pack 2, Ibuki in pack 1, medium kick
        {{{13, 0}, {7, 2 * pack + 6}}},             // the other pack, the seventh
        {{{7, pack + 2}, {13, custom + 3}}},        // a custom look
        {{{2, custom + 1}, {2, pack + 5}}},         // the same fighter for both, Ryu with his belt
        {{{2, pack + 5}, {2, custom + 1}}},
        {{{7, pack + 4}, {7, 4}}},                  // the same button, with and without the pack
        {{{kGill, 1}, {kGill, custom + 2}}},        // Gill has no packs
        {{{13, custom}, {7, 3}}},                   // and an original one after all that: nothing of the pack before may stay
    };
    for (const auto& wanted : all) {
        const std::string about = "nobody signed in for player 2: fighters " + std::to_string(wanted[0].fighter) + " and " + std::to_string(wanted[1].fighter) + ", looks " +
                                  std::to_string(wanted[0].look) + " and " + std::to_string(wanted[1].look);
        g_when = about;
        play.Select(wanted);
        for (const char* when : {"", ", rematch"}) {
            play.Both({What::kFight});
            // Both looks are that PC's own: what the player made for a look shows on whoever wears it
            for (Pc* pc : {&play.host, &play.guest}) Judge(pc->Do({What::kSee}).seen, *pc, {{{pc, play.worn[0].choice}, {pc, play.worn[1].choice}}}, about + when);
            play.Both({What::kLoad, 0}), play.Both({What::kLoad, 1});
        }
    }
    play.Both({What::kNobody, 1, 1});
}

}  // namespace

int main(int count, char** words)
{
    signal(SIGPIPE, SIG_IGN);
    if (const char* seed = std::getenv("SF3_SEED")) g_seed = unsigned(std::atoi(seed));
    for (int i = 1; i < count; ++i) g_words.emplace_back(words[i]);
    std::printf("two PCs, line %u\n", g_seed);
    char folder[] = "/tmp/two-pcs-XXXXXX";
    if (!mkdtemp(folder)) return 2;
    const std::filesystem::path at = folder;
    // Made-up game files: what projectile_hook.cpp reads of other fighters
    for (const char* part : {"Colors", "Player", "Effect"}) std::filesystem::create_directories(at / "game" / part);
    const auto colours = [](int rows, const auto& colour) {
        std::string text;
        for (int row = 0; row < rows; ++row)
            for (int i = 0; i < kColours; ++i) text += char(ToGame(colour(row, i)) & 0xFF), text += char(ToGame(colour(row, i)) >> 8);
        return text;
    };
    for (int f = 0; f < kFighters; ++f) {
        char name[32];
        std::snprintf(name, sizeof(name), "Colors/pl%02dpl.bin", kRoster[size_t(f)].file);
        Pc::Write(at / "game" / name, colours(28, [f](int row, int i) { return OfFile(f, row, i); }));
        std::snprintf(name, sizeof(name), "Player/pl%02d.bin", kRoster[size_t(f)].file);
        Pc::Write(at / "game" / name, std::string(64, '\0'));
    }
    Pc::Write(at / "game/Effect/ef07_A.bin", std::string(64, '\0'));
    Pc::Write(at / "game/Colors/default.bin", colours(459, [](int row, int i) { return row < 420 ? OfShared(kFirstShared + row, i) : Colour{}; }));

    // Without an own port for each run, two at once would take each other's
    const uint16_t game_port = uint16_t(22000 + getpid() % 3000);
    Pc a{"A", 1, at / "A", 6}, b{"B", 2, at / "B", 6}, c{"C", 3, at / "C", 0};  // two with both colour packs, one without
    AddressServer server;
    server.Open();
    std::vector<int> pipes;
    for (Pc* pc : {&a, &b, &c}) pc->Clear(), pc->Start(server.Port(), game_port, pipes), pipes.push_back(pc->pipe);  // before there are any threads
    server.Start();
    Trio pcs{a, b, c};

    const auto scene = [&](const std::string& name, const std::function<void()>& run) {
        if (!g_words.empty() && std::ranges::none_of(g_words, [&](const auto& word) { return name.find(word) != name.npos; })) return;
        g_scene = name, g_when.clear();
        const size_t before = g_wrong.size();
        const int checked = g_checked;
        const auto start = Clock::now();
        run();
        std::printf("%s %s (%d checks, %.1f s)\n", g_wrong.size() == before ? "right" : "WRONG", name.c_str(), g_checked - checked, std::chrono::duration<double>(Clock::now() - start).count());
        std::fflush(stdout);
    };
    scene("evening", [&] { Evening(pcs, false); });
    scene("evening, the other one hosts", [&] { Evening(pcs, true); });
    scene("all looks", [&] { Looks(pcs); });
    scene("hidden", [&] { Hidden(pcs); });
    scene("one has changed nothing", [&] { Unchanged(pcs); });
    scene("two Uriens", [&] { TwoUriens(pcs); });
    scene("damaged", [&] { Damaged(pcs); });
    scene("late", [&] { Late(pcs); });
    scene("nobody signed in", [&] { NobodySignedIn(pcs); });
    scene("real files", [&] { RealFiles(pcs); });
    scene("versions", [&] { Versions(pcs); });
    const char* const rounds = std::getenv("SF3_SELECTS");
    scene("wound back", [&] { WoundBack(pcs, rounds ? std::atoi(rounds) : 24); });

    for (Pc* pc : {&a, &b, &c}) {
        SendText(pc->pipe, {What::kQuit}, "");
        waitpid(pc->process, nullptr, 0);
    }
    server.Stop();
    std::filesystem::remove_all(at);
    for (const Wrong& each : g_wrong) {
        std::printf("FAIL %s: %s\n     %d times", each.scene.c_str(), each.what.c_str(), each.times);
        for (size_t i = 0; i < each.when.size(); ++i) std::printf("%s%s", i ? "; " : ", in: ", each.when[i].c_str());
        std::printf("%s%s\n", each.first.empty() ? "" : "\n     first: ", each.first.c_str());
    }
    if (g_wrong.empty()) std::printf("two PCs OK, %d checks\n", g_checked);
    return g_wrong.empty() ? 0 : 1;
}
