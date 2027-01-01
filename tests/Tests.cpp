// Affinity module tests: rules, loading and its problems, the registered system, the screen's values, the example.
#include "affinity/sim/AffinitySystem.h"
#include "affinity/view/AffinityView.h"

#include "mealkit/core/Composition.h"
#include "mealkit/core/Hash.h"
#include "mealkit/platform/Paths.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <type_traits>

static int g_failed = 0;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            std::printf("%s(%d): FAIL %s\n", __FILE__, __LINE__, #x);                                                  \
            ++g_failed;                                                                                                \
        }                                                                                                              \
    } while (0)

using namespace affinity;
namespace sys = mealkit::systems;

static_assert(std::is_trivially_copyable_v<Bonds> && !mealkit::reflect::hasStringField<Bonds>());

struct NoStrings {
    bool has(const std::string&) const { return false; }
    std::string get(const std::string&) const { return {}; }
};

static std::string slurp(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

static void all() {
    Files files;
    sys::FileNames names;
    std::vector<std::string> errors;
    const char* bad = "@format bond 1\nbond a\n  ranks 10 5\nbond b\n  likes x\n  dislikes x\n  ranks 1\nbond c\n";
    CHECK(!read(files, {{"bond/bad.bond", bad}}, names, errors) && files.book.characters == 0 && errors.size() == 3);
    errors.clear();
    CHECK(read(files, {{"bond/c.bond", slurp(std::string(AFFINITY_MODULE_DIR) + "/docs/examples/club.bond")}}, names, errors));
    CHECK(files.book.characters == 2 && files.gifts.size() == 4 && files.find("juno") == 1 && names.with.size() == 2 + 2 * 5);
    const Book& book = files.book;
    Bonds b;
    Tuning t;
    CHECK(talk(b, book, t, 0) == Result::Ok && talk(b, book, t, 0) == Result::Enough && b.points[0] == 5 && rank(b, book, 0) == 0);
    CHECK(give(b, book, t, 0, files.gift("cake")) == Result::Ok && b.points[0] == 35 && rank(b, book, 0) == 1 && give(b, book, t, 0, kNone) == Result::Enough);
    CHECK(newDay(b) && !newDay(b) && give(b, book, t, 0, files.gift("coffee")) == Result::Ok && b.points[0] == 25);
    CHECK(add(b, book, 0, 1000) == 3 && b.points[0] == 200 && rank(b, book, 0) == 4 && add(b, book, 0, -1000) == 0 && b.points[0] == 0);
    CHECK(talk(b, book, t, 9) == Result::Unknown);
    add(b, book, 1, 40);
    Bonds back;
    load(back, book, save(b, book));
    CHECK(back.points[1] == 40 && back.talks[0] == 0);
    BondsVm vm;
    fill(vm, b, files, t, NoStrings{});
    CHECK(vm.rowsCount == 2 && vm.rows[1].title == "Juno" && vm.rows[1].rank == "1 / 3" && vm.rows[1].points == "40 / 90" && !vm.rows[1].blocked);

    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "mealkit_affinity_tests";
    fs::remove_all(dir);
    fs::create_directories(dir / "assets/bond");
    std::ofstream(dir / "assets/bond/a.bond", std::ios::binary) << "@format bond 1\nbond mira\n  ranks 10 30\n  likes cake\n";
    const std::string before = mealkit::projectRoot();
    mealkit::setProjectRoot(dir.string());
    sys::Composition composition;
    errors.clear();
    CHECK(sys::parseComposition("@format compose 1\nkind Match\n  use affinity\norder\n  affinity\n", "game.compose", composition, errors));
    sys::Runner runner;
    sys::ComponentStore parts;
    CHECK(runner.setup(composition, {}, parts, errors));
    const auto act = [&](const char* action, float amount, const char* with) { return runner.actMatch(parts, "affinity", action, amount, 1, with); };
    runner.clearEvents();
    CHECK(act("give", 1, "mira.cake") && runner.events().size() == 3 && !act("give", 1, "mira.cake") && !act("talk", 1, "nobody"));
    CHECK(act("newDay", 1, nullptr) && act("give", 1, "mira.gift") && act("talk", 1, "mira") && act("add", -5, "mira"));
    const Affinity* a = affinityOf(parts);
    CHECK(a && a->bonds.points[0] == 25);
    CHECK(a && a->talksPerDay > 0); // the screen reads the setting from the state
    mealkit::setProjectRoot(before);
    fs::remove_all(dir);
}

int main() {
    all();
    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("affinity tests passed\n");
    return 0;
}
