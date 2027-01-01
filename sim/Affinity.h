#pragma once

#include "mealkit/core/Reflect.h"

// Character bonds (docs/index.md): affinity points with characters, from talking and gifts, and the ranks they reach. The
// characters are the Book (from the .bond files, not state). The state (Bonds) is integers only, so it hashes, snapshots and
// rolls back like any other field: one per player. What a rank unlocks is the game's job: it reads the events.
namespace affinity {

using mealkit::u32;
using mealkit::u64;
using mealkit::u8;

inline constexpr u32 kMaxCharacters = 16;
inline constexpr u32 kMaxGifts = 32;
inline constexpr u32 kMaxRanks = 8;
inline constexpr u32 kNone = 0xFFFFFFFFu;

struct Character {
    u64 key = 0;               // of the name
    u32 at[kMaxRanks] = {};    // points each rank starts at, rising; at[0] is rank 1
    u32 ranks = 0;
    u32 likes = 0, dislikes = 0; // bits of gift numbers
};

struct Book {
    Character character[kMaxCharacters];
    u32 characters = 0;
};

MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(u32, talkPoints, 5, "Points for a talk|range=0..10000");
    MEALKIT_FIELD(u32, giftPoints, 10, "Points for a gift|range=0..10000");
    MEALKIT_FIELD(u32, likedPoints, 30, "Points for a liked gift|range=0..10000");
    MEALKIT_FIELD(u32, dislikedPoints, 10, "Points lost for a disliked gift|range=0..10000");
    MEALKIT_FIELD(u32, talksPerDay, 1, "Talks per day that count (0: any number)|range=0..100");
    MEALKIT_FIELD(u32, giftsPerDay, 1, "Gifts per day (0: any number)|range=0..100");
};

MEALKIT_STRUCT(Bonds) {
    MEALKIT_ARRAY(u32, kMaxCharacters, points, "Points per character");
    MEALKIT_ARRAY(u32, kMaxCharacters, talks, "Talks today");
    MEALKIT_ARRAY(u32, kMaxCharacters, gifts, "Gifts today");
};

MEALKIT_ENUM(Result, u8, Ok, Enough, Unknown)

// Points never pass the last rank's start
inline u32 most(const Character& c) { return c.ranks ? c.at[c.ranks - 1] : 0; }

// 0: no rank yet
inline u32 rank(const Bonds& b, const Book& book, u32 who) {
    if (who >= book.characters) return 0;
    const Character& c = book.character[who];
    u32 r = 0;
    while (r < c.ranks && b.points[who] >= c.at[r]) ++r;
    return r;
}

// Adds or takes points. Returns how many ranks were gained.
inline u32 add(Bonds& b, const Book& book, u32 who, mealkit::i32 points) {
    if (who >= book.characters) return 0;
    const u32 before = rank(b, book, who), top = most(book.character[who]);
    u32& p = b.points[who];
    if (points < 0) {
        const u32 lost = static_cast<u32>(-static_cast<mealkit::i64>(points));
        p = p > lost ? p - lost : 0;
    } else {
        const u64 next = static_cast<u64>(p) + static_cast<u32>(points);
        p = next > top ? top : static_cast<u32>(next);
    }
    const u32 after = rank(b, book, who);
    return after > before ? after - before : 0;
}

inline Result canTalk(const Bonds& b, const Book& book, const Tuning& t, u32 who) {
    if (who >= book.characters) return Result::Unknown;
    return t.talksPerDay && b.talks[who] >= t.talksPerDay ? Result::Enough : Result::Ok;
}

inline Result talk(Bonds& b, const Book& book, const Tuning& t, u32 who) {
    const Result r = canTalk(b, book, t, who);
    if (r != Result::Ok) return r;
    ++b.talks[who];
    add(b, book, who, static_cast<mealkit::i32>(t.talkPoints));
    return r;
}

// 1: liked, -1: disliked, 0: neither
inline mealkit::i32 taste(const Book& book, u32 who, u32 gift) {
    if (who >= book.characters || gift >= kMaxGifts) return 0;
    const Character& c = book.character[who];
    return (c.likes >> gift) & 1u ? 1 : (c.dislikes >> gift) & 1u ? -1 : 0;
}

inline Result canGive(const Bonds& b, const Book& book, const Tuning& t, u32 who) {
    if (who >= book.characters) return Result::Unknown;
    return t.giftsPerDay && b.gifts[who] >= t.giftsPerDay ? Result::Enough : Result::Ok;
}

// A gift (kNone: one nobody has feelings about)
inline Result give(Bonds& b, const Book& book, const Tuning& t, u32 who, u32 gift) {
    const Result r = canGive(b, book, t, who);
    if (r != Result::Ok) return r;
    ++b.gifts[who];
    const mealkit::i32 how = taste(book, who, gift);
    const u32 points = how > 0 ? t.likedPoints : how < 0 ? t.dislikedPoints : t.giftPoints;
    add(b, book, who, how < 0 ? -static_cast<mealkit::i32>(points) : static_cast<mealkit::i32>(points));
    return r;
}

inline bool newDay(Bonds& b) {
    bool changed = false;
    for (u32 i = 0; i < kMaxCharacters; ++i) {
        changed = changed || b.talks[i] || b.gifts[i];
        b.talks[i] = 0;
        b.gifts[i] = 0;
    }
    return changed;
}

// ---------------------------------------------------------------- Keeping bonds between matches

MEALKIT_STRUCT(Saved) {
    MEALKIT_ARRAY(u64, kMaxCharacters, who, "Characters (0: unused)");
    MEALKIT_ARRAY(u32, kMaxCharacters, points, "Their points");
};

inline Saved save(const Bonds& b, const Book& book) {
    Saved out;
    for (u32 i = 0; i < book.characters; ++i) {
        out.who[i] = book.character[i].key;
        out.points[i] = b.points[i];
    }
    return out;
}

// Replaces the bonds. Characters are found by name. Today's talks and gifts are not kept.
inline void load(Bonds& b, const Book& book, const Saved& saved) {
    b = {};
    for (u32 s = 0; s < kMaxCharacters; ++s)
        for (u32 i = 0; saved.who[s] && i < book.characters; ++i)
            if (book.character[i].key == saved.who[s]) b.points[i] = saved.points[s] < most(book.character[i]) ? saved.points[s] : most(book.character[i]);
}

} // namespace affinity
