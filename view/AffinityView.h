#pragma once

#include "affinity/sim/AffinitySystem.h"

#include <string>

// Bond screen values for a view model (assets/ui/bond_list.ui). Fill it every frame with fill(); when a row is pressed, ask the
// simulation to talk with character `index`.
namespace affinity {

MEALKIT_STRUCT(RowVm) {
    MEALKIT_FIELD(std::string, title, {}, "Character");
    MEALKIT_FIELD(std::string, rank, {}, "\"2 / 4\"");
    MEALKIT_FIELD(std::string, points, {}, "\"120 / 250\" (the next rank)");
    MEALKIT_FIELD(mealkit::f32, progress, 0.0f, "0..1 toward the next rank");
    MEALKIT_FIELD(u32, index, 0, "Character number");
    MEALKIT_FIELD(bool, blocked, false, "No more talking today (shown dimmed)");
};

MEALKIT_VIEWMODEL(BondsVm) {
    MEALKIT_FIELD(bool, open, false, "The screen is shown");
    MEALKIT_LIST(RowVm, rows, kMaxCharacters, "Characters");
};

// The strings file line of a key when there is one, otherwise the text itself. `strings` has has(key) and get(key).
template <class Strings>
inline std::string textOf(const Strings& strings, const std::string& key) {
    if (strings.has(key)) return std::string(strings.get(key));
    return key;
}

template <class Strings>
inline void fill(BondsVm& vm, const Bonds& bonds, const Files& files, const Tuning& tuning, const Strings& strings) {
    vm.rowsCount = 0;
    for (u32 i = 0; i < files.book.characters; ++i) {
        const Character& c = files.book.character[i];
        const u32 r = rank(bonds, files.book, i), p = bonds.points[i];
        const u32 from = r ? c.at[r - 1] : 0, to = r < c.ranks ? c.at[r] : most(c);
        RowVm& row = vm.rows[vm.rowsCount++];
        row.title = textOf(strings, files.titles[i]);
        row.rank = std::to_string(r) + " / " + std::to_string(c.ranks);
        row.points = std::to_string(p) + " / " + std::to_string(to);
        row.progress = to > from ? static_cast<mealkit::f32>(p - from) / static_cast<mealkit::f32>(to - from) : 1.0f;
        row.index = i;
        row.blocked = canTalk(bonds, files.book, tuning, i) != Result::Ok;
    }
}

// For the registered system: view code can't read the settings of a system on a Pawn or Player, so the state carries the one
// the screen needs
template <class Strings>
inline void fill(BondsVm& vm, const Affinity& state, const Files& files, const Strings& strings) {
    Tuning tuning;
    tuning.talksPerDay = state.talksPerDay;
    fill(vm, state.bonds, files, tuning, strings);
}

} // namespace affinity
