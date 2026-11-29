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

static const char* const sample =
    "; CHTDB: ; [ Shadow Tower (USA) (1999) (Agetec) {SLUS-00863} <shadwtwr> ]\r\n"
    "\r\n"
    "[Infinite Duration All Equipped Items]\r\nType = Gameshark\r\nActivation = EndFrame\r\n8003D262 2400\r\n\r\n"
    "[Max HP]\r\nType = Gameshark\r\nActivation = EndFrame\r\nDescription = Raises max HP.\r\n80198F28 2AED\r\n\r\n"
    "[Infinite HP]\r\nType = Gameshark\r\nActivation = EndFrame\r\n80198F2A 2AED";

int main() {
    namespace fs = std::filesystem;
    auto dir = fs::temp_directory_path() / ("launcher-cheats-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir / "build-release");
    try {
        require(launcher::loadCheats(dir).entries.empty(), "no imported file loads no cheats");

        const auto source = dir / "SLUS-00863.cht";
        {
            std::ofstream out(source, std::ios::binary);
            out << sample;
        }
        auto cheats = launcher::importCheats(source);
        require(cheats.entries.size() == 3, "every section is listed");
        require(!cheats.entries[0].unsupported.empty(), "game-code cheat is listed but unsupported");
        require(cheats.entries[1].name == "Max HP" && cheats.entries[1].description == "Raises max HP." &&
                cheats.entries[1].unsupported.empty(), "supported cheat with description");
        require(!launcher::anyCheatEnabled(cheats), "nothing is ticked after import");

        // Saving copies the file and keeps only the ticked sections for the runtime.
        cheats.entries[0].enabled = true;  // unsupported, so never applied
        cheats.entries[2].enabled = true;
        require(launcher::anyCheatEnabled(cheats), "a ticked supported cheat counts");
        launcher::saveCheats(dir, cheats);
        require(read(dir / "build-release/cheats.cht") == sample, "imported file kept byte for byte");
        const auto active = read(dir / launcher::activeCheatsPath);
        require(active == "[Infinite HP]\r\nType = Gameshark\r\nActivation = EndFrame\r\n80198F2A 2AED\n",
                "only the ticked supported section is active");
        const auto reloaded = launcher::loadCheats(dir);
        require(reloaded.entries.size() == 3 && !reloaded.entries[0].enabled && !reloaded.entries[1].enabled &&
                reloaded.entries[2].enabled, "ticked cheats reload");

        cheats.entries[2].enabled = false;
        launcher::saveCheats(dir, cheats);
        require(!fs::exists(dir / launcher::activeCheatsPath), "no ticked cheats, no active file");

        launcher::saveCheats(dir, launcher::Cheats{});
        require(!fs::exists(dir / "build-release/cheats.cht") && !fs::exists(dir / "build-release/cheats_enabled.txt"),
                "removing the file clears the import");

        {
            std::ofstream out(source, std::ios::binary);
            out << "; nothing here\n";
        }
        bool rejected = false;
        try { launcher::importCheats(source); } catch (const std::runtime_error&) { rejected = true; }
        require(rejected, "a file without cheats is refused");
        rejected = false;
        try { launcher::importCheats(dir / "missing.cht"); } catch (const std::runtime_error&) { rejected = true; }
        require(rejected, "a missing file is refused");
        {
            std::ofstream out(source, std::ios::binary);
            out << std::string(launcher::cheatFileMaxBytes + 1, ' ');
        }
        rejected = false;
        try { launcher::importCheats(source); } catch (const std::runtime_error&) { rejected = true; }
        require(rejected, "an oversized file is refused");
    } catch (...) { fs::remove_all(dir); throw; }
    fs::remove_all(dir);
}
