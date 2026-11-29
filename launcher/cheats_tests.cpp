#include "cheats.hpp"
#include <chrono>
#include <fstream>
#include <iterator>
#include <stdexcept>

static void require(bool condition, const char* what) {
    if (!condition) throw std::runtime_error(std::string("Launcher cheats check failed: ") + what);
}

static std::string read(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), {});
}

static void write(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << text;
}

static const char* const bundled =
    "; bundled\n"
    "[Health and magic\\Infinite HP]\nType = Gameshark\nActivation = EndFrame\n80198F2A 2AED\n\n"
    "[Equipped item slots\\Right Hand]\nDescription = Pick an entry.\nOptionRange = 0:4095\nValue = 9\n80198F66 0???\n\n"
    "[Weapon]\nOption = Dagger:16\nOption = Long Sword:32\n80198F68 0???\n";

static const char* const imported =
    "[Infinite Duration All Equipped Items]\r\nType = Gameshark\r\nActivation = EndFrame\r\n8003D262 2400\r\n\r\n"
    "[Manual only]\r\nActivation = Manual\r\n80198F28 2AED\r\n\r\n"
    "[Max HP]\r\nType = Gameshark\r\nActivation = EndFrame\r\n80198F28 2AED";

int main() {
    namespace fs = std::filesystem;
    auto dir = fs::temp_directory_path() / ("launcher-cheats-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir / "build-release");
    try {
        require(launcher::loadCheats(dir).entries.empty(), "no bundled or imported file loads no cheats");

        // The bundled file is the default list, nothing ticked.
        write(dir / launcher::bundledCheatsPath, bundled);
        auto cheats = launcher::loadCheats(dir);
        require(!cheats.imported && cheats.entries.size() == 3 && !launcher::anyCheatEnabled(cheats), "bundled list");
        auto& slot = cheats.entries[1];
        require(slot.choiceKind == SHADOWTOWER_CHEAT_CHOICE_RANGE && slot.rangeMax == 4095 && slot.choice == 9,
                "range choice, starting from the file's Value line");
        require(cheats.entries[2].options.size() == 2 && cheats.entries[2].options[1].name == "Long Sword" &&
                cheats.entries[2].choice == 16, "list choice defaults to the first option");
        require(launcher::validChoice(slot, 4095) && !launcher::validChoice(slot, 4096), "range bounds");

        // Ticked cheats and chosen values reach the runtime and survive a reload; the bundled file is not copied.
        cheats.entries[0].enabled = true;
        slot.enabled = true;
        slot.choice = 300;
        launcher::saveCheats(dir, cheats);
        require(!fs::exists(dir / "build-release/cheats.cht"), "the bundled file stays where it is");
        require(read(dir / launcher::activeCheatsPath) ==
                    "[Health and magic\\Infinite HP]\nType = Gameshark\nActivation = EndFrame\n80198F2A 2AED\n\n"
                    "[Equipped item slots\\Right Hand]\nValue = 300\nDescription = Pick an entry.\n"
                    "OptionRange = 0:4095\n80198F66 0???\n\n",
                "ticked sections with the chosen value replacing the file's");
        auto reloaded = launcher::loadCheats(dir);
        require(reloaded.entries[0].enabled && reloaded.entries[1].enabled && reloaded.entries[1].choice == 300 &&
                !reloaded.entries[2].enabled, "ticks and values reload");

        // An out-of-range saved value falls back to the default.
        write(dir / "build-release/cheats_enabled.txt", "Equipped item slots\\Right Hand\t5000\n");
        reloaded = launcher::loadCheats(dir);
        require(reloaded.entries[1].enabled && reloaded.entries[1].choice == 9, "invalid saved value ignored");

        // An imported file replaces the list and is copied byte for byte.
        const auto source = dir / "mine.cht";
        write(source, imported);
        cheats = launcher::importCheats(source);
        require(cheats.imported && cheats.entries.size() == 3, "imported list");
        require(cheats.entries[0].unsupported.empty(), "code-patching cheats are supported");
        require(!cheats.entries[1].unsupported.empty(), "manual cheats are listed but unsupported");
        cheats.entries[0].enabled = cheats.entries[1].enabled = true;
        launcher::saveCheats(dir, cheats);
        require(read(dir / "build-release/cheats.cht") == imported, "imported file kept byte for byte");
        require(read(dir / launcher::activeCheatsPath) ==
                    "[Infinite Duration All Equipped Items]\r\nType = Gameshark\r\nActivation = EndFrame\r\n"
                    "8003D262 2400\r\n\r\n",
                "only ticked supported sections are active");
        reloaded = launcher::loadCheats(dir);
        require(reloaded.imported && reloaded.entries.size() == 3 && reloaded.entries[0].enabled &&
                !reloaded.entries[1].enabled, "imported list reloads");

        // Going back to the bundled list removes the import; no ticks, no active file.
        launcher::saveCheats(dir, launcher::bundledCheats(dir));
        require(!fs::exists(dir / "build-release/cheats.cht") && !fs::exists(dir / "build-release/cheats_enabled.txt") &&
                    !fs::exists(dir / launcher::activeCheatsPath), "back to the bundled list");
        require(!launcher::loadCheats(dir).imported, "bundled list after reverting");

        write(source, "; nothing here\n");
        bool rejected = false;
        try { launcher::importCheats(source); } catch (const std::runtime_error&) { rejected = true; }
        require(rejected, "a file without cheats is refused");
        rejected = false;
        try { launcher::importCheats(dir / "missing.cht"); } catch (const std::runtime_error&) { rejected = true; }
        require(rejected, "a missing file is refused");
        write(source, std::string(launcher::cheatFileMaxBytes + 1, ' '));
        rejected = false;
        try { launcher::importCheats(source); } catch (const std::runtime_error&) { rejected = true; }
        require(rejected, "an oversized file is refused");
    } catch (...) { fs::remove_all(dir); throw; }
    fs::remove_all(dir);
}
