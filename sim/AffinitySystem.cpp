// Registers affinity for module composition (docs/index.md "Designer surface")
#include "affinity/sim/AffinitySystem.h"

#include "mealkit/core/Hash.h"
#include "mealkit/core/SystemRegistry.h"
#include "mealkit/core/TextFormat.h"

namespace affinity {

using mealkit::f32;
using mealkit::systems::Context;
using mealkit::systems::FileNames;
using mealkit::systems::kNoObject;
using mealkit::systems::SourceFile;

namespace {

inline constexpr mealkit::text::Format kFormat{"bond", 1};

enum Event : u32 { kTalked, kGiven, kLiked, kDisliked, kRankUp, kRefused };
enum Action : u32 { kTalk, kGive, kAdd, kNewDay };

// Words split at spaces and commas
std::vector<std::string> words(const std::string& text) {
    std::vector<std::string> out(1);
    for (const char c : text) {
        if (c == ' ' || c == ',') {
            if (!out.back().empty()) out.emplace_back();
        } else out.back() += c;
    }
    if (out.back().empty()) out.pop_back();
    return out;
}

bool number(const std::string& text, u32& out) {
    u64 value = 0;
    if (text.empty()) return false;
    for (const char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<u64>(c - '0');
        if (value > 1000000) return false;
    }
    out = static_cast<u32>(value);
    return true;
}

} // namespace

bool read(Files& out, const std::vector<SourceFile>& files, FileNames& names, std::vector<std::string>& errors) {
    const size_t before = errors.size();
    out = {};
    for (const SourceFile& f : files) {
        std::vector<mealkit::text::Block> blocks;
        mealkit::text::readBlocks(f.text, kFormat, f.asset, "bond", blocks, errors);
        for (const mealkit::text::Block& b : blocks) {
            const std::string where = f.asset + "(" + std::to_string(b.line) + "): ";
            if (out.find(b.name) != kNone) {
                errors.push_back(where + "another file has a bond '" + b.name + "' too");
                continue;
            }
            if (out.book.characters >= kMaxCharacters) {
                errors.push_back(where + "more than " + std::to_string(kMaxCharacters) + " characters");
                continue;
            }
            Character c;
            c.key = mealkit::fnv1a(b.name.c_str());
            std::string title = b.name;
            for (const auto& [key, value] : b.fields) {
                if (key == "title") title = value;
                else if (key == "ranks") {
                    c.ranks = 0;
                    for (const std::string& w : words(value)) {
                        u32 n = 0;
                        if (c.ranks >= kMaxRanks || !number(w, n) || (c.ranks && n <= c.at[c.ranks - 1])) {
                            errors.push_back(where + "ranks are up to " + std::to_string(kMaxRanks) + " rising numbers");
                            break;
                        }
                        c.at[c.ranks++] = n;
                    }
                } else if (key == "likes" || key == "dislikes") {
                    for (const std::string& w : words(value)) {
                        u32 g = out.gift(w);
                        if (g == kNone) {
                            if (out.gifts.size() >= kMaxGifts) {
                                errors.push_back(where + "more than " + std::to_string(kMaxGifts) + " gifts");
                                break;
                            }
                            g = static_cast<u32>(out.gifts.size());
                            out.gifts.push_back(w);
                        }
                        (key == "likes" ? c.likes : c.dislikes) |= 1u << g;
                    }
                } else errors.push_back(where + "can't read '" + key + " " + value + "'");
            }
            if (!c.ranks) errors.push_back(where + "'" + b.name + "' needs ranks");
            if (c.likes & c.dislikes) errors.push_back(where + "'" + b.name + "' both likes and dislikes a gift");
            out.book.character[out.book.characters++] = c;
            out.names.push_back(b.name);
            out.titles.push_back(title);
        }
    }
    if (errors.size() != before) out = {};
    mealkit::Hasher h;
    for (const std::string& n : out.names) h.bytes(n.data(), n.size() + 1);
    h.bytes("|", 1);
    for (const std::string& n : out.gifts) h.bytes(n.data(), n.size() + 1);
    out.numbering = static_cast<u32>(h.value ^ (h.value >> 32));
    // A flow row says who, or who.gift
    names.with = out.names;
    for (const std::string& who : out.names) {
        names.with.push_back(who + ".gift");
        for (const std::string& g : out.gifts) names.with.push_back(who + "." + g);
    }
    names.events = out.names;
    return errors.size() == before;
}

namespace {

void attach(Context& c, Affinity& a, u32) {
    a = {};
    a.files = c.dataAs<Files>().numbering;
    a.talksPerDay = c.tuningAs<Tuning>().talksPerDay;
}

// Context::name: the character (talk, add), or character.gift (give)
bool act(Context& c, Affinity& a, u32 slot, u32 action, f32 amount) {
    const Files& files = c.dataAs<Files>();
    const Tuning& t = c.tuningAs<Tuning>();
    if (a.files != files.numbering) attach(c, a, slot);
    a.talksPerDay = t.talksPerDay; // the composition can be edited mid-match
    if (action == kNewDay) return newDay(a.bonds);
    if (!c.name) return false;
    const std::string_view name = c.name;
    const size_t dot = name.find('.');
    const u32 who = files.find(name.substr(0, dot));
    if (who == kNone) return false;
    const auto tell = [&](u32 event, u32 value) { c.emit(event, slot, kNoObject, static_cast<f32>(value), files.names[who].c_str()); };
    const u32 before = rank(a.bonds, files.book, who);
    bool done = false;
    switch (action) {
    case kTalk:
        done = talk(a.bonds, files.book, t, who) == Result::Ok;
        tell(done ? kTalked : kRefused, 1);
        break;
    case kGive: {
        const u32 gift = dot == std::string_view::npos ? kNone : files.gift(name.substr(dot + 1));
        done = give(a.bonds, files.book, t, who, gift) == Result::Ok;
        const mealkit::i32 how = taste(files.book, who, gift);
        tell(!done ? kRefused : how > 0 ? kLiked : how < 0 ? kDisliked : kGiven, 1);
        break;
    }
    case kAdd: {
        if (!(amount > -1e6f && amount < 1e6f)) return false; // const-ok: above any rank, fits i32
        const u32 was = a.bonds.points[who];
        add(a.bonds, files.book, who, static_cast<mealkit::i32>(amount));
        done = a.bonds.points[who] != was;
        break;
    }
    default: break;
    }
    const u32 after = rank(a.bonds, files.book, who);
    for (u32 r = before + 1; r <= after; ++r) tell(kRankUp, r);
    return done;
}

} // namespace

MEALKIT_SYSTEM(affinity, "affinity") {
    system.component<Affinity>();
    system.tuningType<Tuning>();
    system.files<Files, &read>("bond", ".bond");
    system.events = {"talked", "given", "liked", "disliked", "rankup", "refused"};
    system.actions = {"talk", "give", "add", "newDay"};
    system.named = {"talk", "give", "add"};
    system.onInit<Affinity, &attach>();
    system.onAct<Affinity, &act>();
}

} // namespace affinity
