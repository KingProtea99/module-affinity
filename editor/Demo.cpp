// Two characters: talk, bring gifts and watch the ranks.
#include "affinity/sim/Affinity.h"

#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::u32;
using namespace affinity;

constexpr const char* kNames[] = {"Mira", "Juno"};
constexpr const char* kGifts[] = {"cake", "coffee", "book"};
constexpr ImU32 kHair[] = {IM_COL32(236, 128, 168, 255), IM_COL32(104, 160, 232, 255)};

Book demoBook() {
    Book book;
    book.characters = 2;
    book.character[0] = {1, {20, 60, 120}, 3, 0b001, 0b010};
    book.character[1] = {2, {30, 90, 180}, 3, 0b110, 0b000};
    return book;
}

} // namespace

MEALKIT_MODULE_DEMO(affinity_demo, "affinity", "Talk, bring gifts and get closer") {
    static mealkit::editor::ModuleDemo demo;
    static Book book = demoBook();
    static Bonds bonds;
    static Tuning tuning;
    static int who = 0, day = 1;

    demo.begin(window, "Affinity with characters, from talks and gifts. The characters are text files; the points are game state.");
    if (demo.restarted()) {
        bonds = {};
        who = 0;
        day = 1;
    }
    const auto ranked = [&](u32 before) {
        if (rank(bonds, book, who) > before) demo.event("%s reached rank %u!", kNames[who], rank(bonds, book, who));
    };
    const auto offer = [&](u32 gift) {
        const u32 before = rank(bonds, book, who);
        if (give(bonds, book, tuning, who, gift) != Result::Ok) {
            demo.event("%s has had a gift today", kNames[who]);
            return;
        }
        const mealkit::i32 how = taste(book, who, gift);
        demo.event("%s %s the %s", kNames[who], how > 0 ? "loves" : how < 0 ? "dislikes" : "accepts", kGifts[gift]);
        ranked(before);
    };

    demo.beginMain();
    char words[96];
    std::snprintf(words, sizeof(words), "Day %d", day);
    demo.section(words);
    for (u32 i = 0; i < book.characters; ++i) {
        const Character& c = book.character[i];
        const auto face = demo.canvas(i ? "##b" : "##a", ImGui::GetFontSize() * 4.5f, ImGui::GetFontSize() * 4.5f);
        const float s = face.size.x;
        face.draw->AddCircleFilled(face(s * 0.5f, s * 0.46f), s * 0.38f, kHair[i]);
        face.draw->AddCircleFilled(face(s * 0.5f, s * 0.55f), s * 0.28f, IM_COL32(248, 218, 194, 255));
        face.draw->AddCircleFilled(face(s * 0.39f, s * 0.54f), s * 0.045f, IM_COL32(60, 44, 80, 255));
        face.draw->AddCircleFilled(face(s * 0.61f, s * 0.54f), s * 0.045f, IM_COL32(60, 44, 80, 255));
        if (static_cast<int>(i) == who) face.draw->AddRect(face(1, 1), face(s - 1, s - 1), ImGui::GetColorU32(mkkit::accent()), 6.0f, 0, 2.5f);
        const bool clicked = face.clicked;
        demo.endCanvas(face);
        if (clicked) who = static_cast<int>(i);
        ImGui::SameLine();
        ImGui::BeginGroup();
        const u32 r = rank(bonds, book, i), from = r ? c.at[r - 1] : 0, to = r < c.ranks ? c.at[r] : most(c);
        ImGui::Text("%s    rank %u / %u", kNames[i], r, c.ranks);
        std::snprintf(words, sizeof(words), "%u / %u", bonds.points[i], to);
        demo.bar(to > from ? static_cast<float>(bonds.points[i] - from) / static_cast<float>(to - from) : 1.0f, words);
        ImGui::EndGroup();
    }
    demo.endMain();

    demo.beginSide();
    demo.section("With");
    demo.choice("Mira", &who, 0);
    ImGui::SameLine();
    demo.choice("Juno", &who, 1);
    demo.section("Do something");
    if (demo.button("Talk", -FLT_MIN)) {
        const u32 before = rank(bonds, book, who);
        demo.event(talk(bonds, book, tuning, who) == Result::Ok ? "you chat with %s" : "%s has talked enough today", kNames[who]);
        ranked(before);
    }
    if (demo.button("Give cake", -FLT_MIN)) offer(0);
    if (demo.button("Give coffee", -FLT_MIN)) offer(1);
    if (demo.button("Give a book", -FLT_MIN)) offer(2);
    if (demo.button("Next day", -FLT_MIN)) {
        newDay(bonds);
        ++day;
        demo.event("day %d", day);
    }
    demo.endSide();

    demo.lookFor({{"Give Mira cake, then coffee another day", "A liked gift counts more; a disliked one takes points."}, {"Talk twice", "Only one talk a day counts."}});
    demo.events();
    demo.code("affinity::give(slot.bonds, book, tuning.affinity, command.character, command.gift);");
}
