#pragma once
// The player's imported DuckStation .cht file and the cheats ticked in it, parsed by src/cheats.c.
#include "bindings.hpp"
#include "cheats.h"
#include <new>

namespace launcher {
struct CheatEntry {
    std::string name, description;
    std::string unsupported;  // why the game cannot apply it; empty when it can
    bool enabled = false;
    size_t begin = 0, end = 0;  // the section's bytes in Cheats::text
};
struct Cheats {
    std::string text;  // the imported file; empty when none is imported
    std::vector<CheatEntry> entries;
};
// The runtime reads the enabled sections from here, relative to the game's working directory (the workspace).
inline constexpr const char* activeCheatsPath = "build-release/cheats_active.cht";
inline constexpr size_t cheatFileMaxBytes = 1u << 20;  // the runtime's limit
namespace cheat_detail {
inline fs::path imported(const fs::path& workspace) { return workspace / "build-release/cheats.cht"; }
inline fs::path enabled(const fs::path& workspace) { return workspace / "build-release/cheats_enabled.txt"; }
inline fs::path active(const fs::path& workspace) { return workspace / activeCheatsPath; }
// The whole file, or empty when it does not exist.
inline std::string read(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        if (fs::exists(file)) throw std::runtime_error("Cannot read " + file.filename().u8string());
        return {};
    }
    std::string text;
    char buffer[65536];
    while (in.read(buffer, sizeof buffer) || in.gcount() > 0) {
        text.append(buffer, static_cast<size_t>(in.gcount()));
        if (text.size() > cheatFileMaxBytes)
            throw std::runtime_error(file.filename().u8string() + " is larger than 1 MiB and is not a cheat file.");
    }
    if (in.bad()) throw std::runtime_error("Cannot read " + file.filename().u8string());
    return text;
}
inline void removeFile(const fs::path& file) {
    std::error_code error;
    fs::remove(file, error);
    if (error) throw std::runtime_error("Cannot remove " + file.filename().u8string() + ": " + error.message());
}
}
inline Cheats parseCheats(std::string text) {
    Cheats result;
    result.text = std::move(text);
    ShadowTowerCheatList list{};
    const int parsed = shadowtower_cheats_parse(result.text.data(), result.text.size(), &list);
    try {
        if (!parsed) throw std::bad_alloc();
        for (size_t i = 0; i < list.count; ++i) {
            const ShadowTowerCheat& cheat = list.items[i];
            result.entries.push_back({cheat.name, cheat.description, cheat.unsupported ? cheat.unsupported : "",
                                      false, cheat.begin, cheat.end});
        }
    } catch (...) {
        shadowtower_cheats_free(&list);
        throw;
    }
    shadowtower_cheats_free(&list);
    return result;
}
// Read a file the player chose. Nothing is saved until saveCheats.
inline Cheats importCheats(const fs::path& file) {
    Cheats result = parseCheats(cheat_detail::read(file));
    if (result.text.empty() && !fs::exists(file)) throw std::runtime_error("Cannot find " + file.filename().u8string());
    if (result.entries.empty()) throw std::runtime_error("No cheats found in " + file.filename().u8string() + ".");
    return result;
}
inline Cheats loadCheats(const fs::path& workspace) {
    Cheats result = parseCheats(cheat_detail::read(cheat_detail::imported(workspace)));
    for (auto name : binding_detail::lines(cheat_detail::enabled(workspace))) {
        if (!name.empty() && name.back() == '\r') name.pop_back();
        for (auto& entry : result.entries)
            if (entry.unsupported.empty() && entry.name == name) entry.enabled = true;
    }
    return result;
}
inline bool anyCheatEnabled(const Cheats& cheats) {
    for (const auto& entry : cheats.entries)
        if (entry.enabled && entry.unsupported.empty()) return true;
    return false;
}
// Saves the imported file, the ticked names, and the ticked sections for the runtime.
inline void saveCheats(const fs::path& workspace, const Cheats& cheats) {
    using namespace cheat_detail;
    if (cheats.text.empty()) {
        removeFile(imported(workspace));
        removeFile(enabled(workspace));
        removeFile(active(workspace));
        return;
    }
    std::vector<std::string> names;
    std::string sections;
    for (const auto& entry : cheats.entries) {
        if (!entry.enabled || !entry.unsupported.empty()) continue;
        names.push_back(entry.name);
        sections.append(cheats.text, entry.begin, entry.end - entry.begin);
        if (!sections.empty() && sections.back() != '\n') sections += '\n';
    }
    binding_detail::writeText(imported(workspace), cheats.text);
    binding_detail::writeLines(enabled(workspace), names);
    if (sections.empty()) removeFile(active(workspace));
    else binding_detail::writeText(active(workspace), sections);
}
}
