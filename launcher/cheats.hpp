#pragma once
// The cheat list: the bundled file of published codes, or one the player imported, parsed by
// src/cheats.c, with the cheats the player ticked and the values they chose.
#include "bindings.hpp"
#include "cheats.h"
#include <cstdint>
#include <new>
#include <optional>
#include <sstream>

namespace launcher {
struct CheatOption {
    std::string name;
    uint32_t value = 0;
};
struct CheatEntry {
    std::string name, description;
    std::string unsupported;  // why the game cannot apply it; empty when it can
    bool enabled = false;
    size_t begin = 0, end = 0;  // the section's bytes in Cheats::text
    ShadowTowerCheatChoice choiceKind = SHADOWTOWER_CHEAT_CHOICE_NONE;
    uint32_t rangeMin = 0, rangeMax = 0;
    std::vector<CheatOption> options;
    uint32_t choice = 0;
};
struct Cheats {
    std::string text;       // the file's contents; empty when there is none
    bool imported = false;  // the player's own file rather than the bundled one
    std::vector<CheatEntry> entries;
};
// The runtime reads the enabled sections from here, relative to the game's working directory (the workspace).
inline constexpr const char* activeCheatsPath = "build-release/cheats_active.cht";
inline constexpr const char* bundledCheatsPath = "assets/cheats/SLUS-00863.cht";
inline constexpr size_t cheatFileMaxBytes = 1u << 20;  // the runtime's limit
inline bool validChoice(const CheatEntry& entry, uint32_t value) {
    if (entry.choiceKind == SHADOWTOWER_CHEAT_CHOICE_RANGE) return value >= entry.rangeMin && value <= entry.rangeMax;
    for (const auto& option : entry.options)
        if (option.value == value) return true;
    return false;
}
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
            CheatEntry entry;
            entry.name = cheat.name;
            entry.description = cheat.description;
            entry.unsupported = cheat.unsupported ? cheat.unsupported : "";
            entry.begin = cheat.begin;
            entry.end = cheat.end;
            entry.choiceKind = cheat.choice_kind;
            entry.rangeMin = cheat.range_min;
            entry.rangeMax = cheat.range_max;
            for (size_t o = 0; o < cheat.option_count; ++o)
                entry.options.push_back({cheat.options[o].name, cheat.options[o].value});
            entry.choice = cheat.choice;
            result.entries.push_back(std::move(entry));
        }
    } catch (...) {
        shadowtower_cheats_free(&list);
        throw;
    }
    shadowtower_cheats_free(&list);
    return result;
}
// The bundled published codes, nothing ticked; empty when the install has no bundled file.
inline Cheats bundledCheats(const fs::path& workspace) {
    return parseCheats(cheat_detail::read(workspace / bundledCheatsPath));
}
// Read a file the player chose. Nothing is saved until saveCheats.
inline Cheats importCheats(const fs::path& file) {
    if (!fs::exists(file)) throw std::runtime_error("Cannot find " + file.filename().u8string());
    Cheats result = parseCheats(cheat_detail::read(file));
    if (result.entries.empty()) throw std::runtime_error("No cheats found in " + file.filename().u8string() + ".");
    result.imported = true;
    return result;
}
// The imported file if there is one, otherwise the bundled one, with the saved ticks and values.
// cheats_enabled.txt holds one ticked cheat per line: its name, then a tab and the chosen value.
inline Cheats loadCheats(const fs::path& workspace) {
    std::string text = cheat_detail::read(cheat_detail::imported(workspace));
    const bool imported = !text.empty();
    Cheats result = imported ? parseCheats(std::move(text)) : bundledCheats(workspace);
    result.imported = imported;
    for (auto line : binding_detail::lines(cheat_detail::enabled(workspace))) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto tab = line.find('\t');
        const auto name = line.substr(0, tab);
        std::optional<uint32_t> value;
        if (tab != std::string::npos) {
            try {
                const unsigned long parsed = std::stoul(line.substr(tab + 1));
                if (parsed <= UINT32_MAX) value = static_cast<uint32_t>(parsed);
            } catch (const std::exception&) {}
        }
        for (auto& entry : result.entries) {
            if (!entry.unsupported.empty() || entry.name != name) continue;
            entry.enabled = true;
            if (value && validChoice(entry, *value)) entry.choice = *value;
        }
    }
    return result;
}
inline bool anyCheatEnabled(const Cheats& cheats) {
    for (const auto& entry : cheats.entries)
        if (entry.enabled && entry.unsupported.empty()) return true;
    return false;
}
// Saves the imported file, the ticks and values, and the ticked sections for the runtime,
// each with a "Value = N" line after its name when it takes a value.
inline void saveCheats(const fs::path& workspace, const Cheats& cheats) {
    using namespace cheat_detail;
    std::vector<std::string> lines;
    std::string sections;
    for (const auto& entry : cheats.entries) {
        if (!entry.enabled || !entry.unsupported.empty()) continue;
        const bool hasChoice = entry.choiceKind != SHADOWTOWER_CHEAT_CHOICE_NONE;
        lines.push_back(hasChoice ? entry.name + '\t' + std::to_string(entry.choice) : entry.name);
        const auto section = cheats.text.substr(entry.begin, entry.end - entry.begin);
        if (hasChoice) {
            // The chosen value replaces any Value line the file already has.
            std::istringstream in(section);
            std::string line;
            bool header = true;
            while (std::getline(in, line)) {
                const auto eq = line.find('=');
                if (!header && eq != std::string::npos &&
                    binding_detail::lower(binding_detail::trim(line.substr(0, eq))) == "value")
                    continue;
                sections += line + '\n';
                if (header) sections += "Value = " + std::to_string(entry.choice) + "\n";
                header = false;
            }
        } else {
            sections += section;
        }
        if (sections.back() != '\n') sections += '\n';
    }
    if (cheats.imported) binding_detail::writeText(imported(workspace), cheats.text);
    else removeFile(imported(workspace));
    if (lines.empty()) removeFile(enabled(workspace));
    else binding_detail::writeLines(enabled(workspace), lines);
    if (sections.empty()) removeFile(active(workspace));
    else binding_detail::writeText(active(workspace), sections);
}
}
