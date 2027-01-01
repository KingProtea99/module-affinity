#pragma once

#include "affinity/sim/Affinity.h"

#include "mealkit/core/Composition.h"

#include <string>
#include <string_view>
#include <vector>

// The registered system (sim/AffinitySystem.cpp, docs/index.md "Designer surface"): its characters are the project's
// assets/bond/*.bond files
namespace affinity {

// What the files hold. View code reads it with runner.fileData<affinity::Files>("affinity")
struct Files {
    Book book;
    u32 numbering = 0;               // changes when characters or gifts are numbered differently
    std::vector<std::string> names;
    std::vector<std::string> titles; // per character: a strings key or the text
    std::vector<std::string> gifts;  // every gift a character likes or dislikes, in the order first seen

    u32 find(std::string_view name) const {
        for (u32 i = 0; i < names.size(); ++i)
            if (names[i] == name) return i;
        return kNone;
    }
    u32 gift(std::string_view name) const {
        for (u32 i = 0; i < gifts.size(); ++i)
            if (gifts[i] == name) return i;
        return kNone;
    }
};

// Reads .bond texts. Also usable without composition.
bool read(Files& out, const std::vector<mealkit::systems::SourceFile>& files, mealkit::systems::FileNames& names, std::vector<std::string>& errors);

// State of the registered system
MEALKIT_STRUCT(Affinity) {
    MEALKIT_FIELD(Bonds, bonds, {}, "Bonds");
    MEALKIT_FIELD(u32, files, 0, "Which bond files the numbers belong to");
    MEALKIT_FIELD(u32, talksPerDay, 0, "The talksPerDay setting, for the screen");
};

inline const Affinity* affinityOf(const mealkit::systems::ComponentStore& parts, const char* kind = mealkit::systems::kMatchKind, u32 slot = 0) {
    return parts.find<Affinity>(kind, slot, "affinity");
}

} // namespace affinity
