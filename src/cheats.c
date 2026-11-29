/* Shadow Tower USA: DuckStation-format .cht parsing and GameShark code evaluation. */
#include "cheats.h"

#include <stdlib.h>
#include <string.h>

#define RAM_BYTES 0x200000u
#define KSEG0 0x80000000u

/* Guest code compiled ahead of time: the kernel, boot and gameplay executables
 * (up to the end of ST.EXE), and the overlays loaded at 0x801EB000. A write
 * there would not reach the compiled code. */
static const struct {
    uint32_t begin, end;
} code_ranges[] = {{0x80000000u, 0x80088800u}, {0x801EB000u, 0x801EFD60u}};

static const char *const UNSUPPORTED_TYPE = "Assembly and other non-GameShark codes are not supported.";
static const char *const UNSUPPORTED_ACTIVATION = "Codes that need manual activation are not supported.";
static const char *const UNSUPPORTED_CHOICE = "Codes with a value to choose are not supported.";
static const char *const UNSUPPORTED_OPCODE =
    "Uses a code type that is not supported; only 30, 80, D0-D3 and E0-E3 are.";
static const char *const UNSUPPORTED_LINE = "Has a line that is not a GameShark code.";
static const char *const UNSUPPORTED_ADDRESS = "Uses an address outside main RAM.";
static const char *const UNSUPPORTED_ALIGNMENT = "Uses a 16-bit code at an odd address.";
static const char *const UNSUPPORTED_GAME_CODE =
    "Changes the game's code, which is compiled ahead of time and cannot be changed reliably.";
static const char *const UNSUPPORTED_DANGLING = "Ends with a condition that has no code after it.";
static const char *const UNSUPPORTED_LENGTH = "Has too many lines.";
static const char *const UNSUPPORTED_EMPTY = "Has no codes.";

typedef struct Section {
    ShadowTowerCheat *cheat;
    const char *type, *activation, *choice, *line;
    int ignore;
} Section;

static int is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f'; }

static int lower(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

static int equals_ignoring_case(const char *text, size_t length, const char *word) {
    size_t i = 0;
    for (; i < length && word[i]; ++i)
        if (lower(text[i]) != lower(word[i])) return 0;
    return i == length && !word[i];
}

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = (char)lower(c);
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* Copy text into a fixed buffer, cutting at a UTF-8 character boundary. */
static void copy_text(char *out, size_t capacity, const char *text, size_t length) {
    if (length >= capacity) {
        length = capacity - 1;
        while (length && ((unsigned char)text[length] & 0xC0u) == 0x80u) --length;
    }
    memcpy(out, text, length);
    out[length] = '\0';
}

static void note(const char **reason, const char *text) {
    if (!*reason) *reason = text;
}

static int overlaps_code(uint32_t address, uint32_t bytes) {
    for (size_t i = 0; i < sizeof code_ranges / sizeof code_ranges[0]; ++i)
        if (address < code_ranges[i].end && address + bytes > code_ranges[i].begin) return 1;
    return 0;
}

static int is_conditional(uint8_t opcode) { return (opcode >= 0xD0 && opcode <= 0xD3) || (opcode >= 0xE0 && opcode <= 0xE3); }

/* Parse a hex token of up to eight digits. Returns 0 if it is not one; sets
 * *choice when it holds the '?' placeholders of a value choice. */
static int parse_hex(const char *text, size_t length, uint32_t *value, int *choice) {
    if (!length || length > 8) return 0;
    *value = 0;
    for (size_t i = 0; i < length; ++i) {
        if (text[i] == '?') {
            *choice = 1;
            *value <<= 4;
            continue;
        }
        const int digit = hex_digit(text[i]);
        if (digit < 0) return 0;
        *value = (*value << 4) | (uint32_t)digit;
    }
    return 1;
}

static void parse_code(Section *section, const char *line, size_t length) {
    size_t split = 0;
    while (split < length && !is_space(line[split])) ++split;
    size_t value_start = split;
    while (value_start < length && is_space(line[value_start])) ++value_start;
    uint32_t word, value;
    int choice = 0;
    if (split != 8 || !parse_hex(line, split, &word, &choice) ||
        !parse_hex(line + value_start, length - value_start, &value, &choice) || choice) {
        note(&section->line, choice ? UNSUPPORTED_CHOICE : UNSUPPORTED_LINE);
        return;
    }
    const uint8_t opcode = (uint8_t)(word >> 24);
    const uint32_t offset = word & 0x00FFFFFFu;
    const int byte_sized = opcode == 0x30 || (opcode >= 0xE0 && opcode <= 0xE3);
    if (opcode != 0x30 && opcode != 0x80 && !is_conditional(opcode)) {
        note(&section->line, UNSUPPORTED_OPCODE);
        return;
    }
    if (value > (byte_sized ? 0xFFu : 0xFFFFu) || length - value_start > 4) {
        note(&section->line, UNSUPPORTED_LINE);
        return;
    }
    if (offset >= RAM_BYTES) {
        note(&section->line, UNSUPPORTED_ADDRESS);
        return;
    }
    if (!byte_sized && (offset & 1u)) {
        note(&section->line, UNSUPPORTED_ALIGNMENT);
        return;
    }
    const uint32_t address = KSEG0 | offset;
    if (!is_conditional(opcode) && overlaps_code(address, byte_sized ? 1u : 2u)) {
        note(&section->line, UNSUPPORTED_GAME_CODE);
        return;
    }
    ShadowTowerCheat *cheat = section->cheat;
    if (cheat->code_count == SHADOWTOWER_CHEAT_CODES_MAX) {
        note(&section->line, UNSUPPORTED_LENGTH);
        return;
    }
    cheat->codes[cheat->code_count++] = (ShadowTowerCheatCode){address, (uint16_t)value, opcode};
}

/* "Key = Value" metadata. Returns 0 when the line is not metadata. */
static int parse_metadata(Section *section, const char *line, size_t length) {
    const char *equals = memchr(line, '=', length);
    if (!equals) return 0;
    size_t key_length = (size_t)(equals - line);
    while (key_length && is_space(line[key_length - 1])) --key_length;
    if (!key_length) return 0;
    for (size_t i = 0; i < key_length; ++i) {
        const char c = line[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return 0;
    }
    const char *value = equals + 1;
    size_t value_length = length - (size_t)(value - line);
    while (value_length && is_space(*value)) {
        ++value;
        --value_length;
    }
    if (equals_ignoring_case(line, key_length, "Type")) {
        if (!equals_ignoring_case(value, value_length, "Gameshark")) note(&section->type, UNSUPPORTED_TYPE);
    } else if (equals_ignoring_case(line, key_length, "Activation")) {
        if (!equals_ignoring_case(value, value_length, "EndFrame") &&
            !equals_ignoring_case(value, value_length, "StartFrame"))
            note(&section->activation, UNSUPPORTED_ACTIVATION);
    } else if (equals_ignoring_case(line, key_length, "Description")) {
        copy_text(section->cheat->description, sizeof section->cheat->description, value, value_length);
    } else if (equals_ignoring_case(line, key_length, "Option") ||
               equals_ignoring_case(line, key_length, "OptionRange")) {
        note(&section->choice, UNSUPPORTED_CHOICE);
    } else if (equals_ignoring_case(line, key_length, "Ignore")) {
        section->ignore = equals_ignoring_case(value, value_length, "true");
    }
    return 1;
}

static void finish(Section *section, ShadowTowerCheatList *list, size_t end) {
    ShadowTowerCheat *cheat = section->cheat;
    if (!cheat) return;
    section->cheat = NULL;
    if (section->ignore) {
        --list->count;
        return;
    }
    cheat->end = end;
    const char *reason = section->type ? section->type : section->activation ? section->activation
                                                       : section->choice     ? section->choice
                                                                             : section->line;
    if (!reason && !cheat->code_count) reason = UNSUPPORTED_EMPTY;
    if (!reason && is_conditional(cheat->codes[cheat->code_count - 1].opcode)) reason = UNSUPPORTED_DANGLING;
    cheat->unsupported = reason;
}

static ShadowTowerCheat *add_cheat(ShadowTowerCheatList *list) {
    if (list->count == list->capacity) {
        const size_t capacity = list->capacity ? list->capacity * 2 : 16;
        ShadowTowerCheat *items = realloc(list->items, capacity * sizeof *items);
        if (!items) return NULL;
        list->items = items;
        list->capacity = capacity;
    }
    ShadowTowerCheat *cheat = &list->items[list->count++];
    memset(cheat, 0, sizeof *cheat);
    return cheat;
}

int shadowtower_cheats_parse(const char *text, size_t length, ShadowTowerCheatList *list) {
    Section section = {0};
    size_t start = 0;
    if (length >= 3 && !memcmp(text, "\xEF\xBB\xBF", 3)) start = 3; /* UTF-8 byte order mark */
    while (start < length) {
        size_t stop = start;
        while (stop < length && text[stop] != '\n') ++stop;
        const size_t next = stop < length ? stop + 1 : stop;
        const char *line = text + start;
        size_t line_length = stop - start;
        while (line_length && is_space(*line)) {
            ++line;
            --line_length;
        }
        while (line_length && is_space(line[line_length - 1])) --line_length;
        if (line_length >= 2 && line[0] == '[' && line[line_length - 1] == ']') {
            finish(&section, list, start);
            section = (Section){0};
            section.cheat = add_cheat(list);
            if (!section.cheat) return 0;
            section.cheat->begin = start;
            copy_text(section.cheat->name, sizeof section.cheat->name, line + 1, line_length - 2);
        } else if (section.cheat && line_length && line[0] != ';' && line[0] != '#' &&
                   !parse_metadata(&section, line, line_length)) {
            parse_code(&section, line, line_length);
        }
        start = next;
    }
    finish(&section, list, length);
    return 1;
}

void shadowtower_cheats_free(ShadowTowerCheatList *list) {
    free(list->items);
    *list = (ShadowTowerCheatList){0};
}

static int condition_holds(const ShadowTowerCheatCode *code, const ShadowTowerCheatMemory *memory) {
    const int byte_sized = code->opcode >= 0xE0;
    const uint16_t current = byte_sized ? memory->read_byte(code->address) : memory->read_half(code->address);
    switch (code->opcode & 0x0Fu) {
    case 0: return current == code->value;
    case 1: return current != code->value;
    case 2: return current < code->value;
    default: return current > code->value;
    }
}

void shadowtower_cheat_apply(const ShadowTowerCheat *cheat, const ShadowTowerCheatMemory *memory) {
    for (size_t i = 0; i < cheat->code_count; ++i) {
        const ShadowTowerCheatCode *code = &cheat->codes[i];
        if (code->opcode == 0x30)
            memory->write_byte(code->address, (uint8_t)code->value);
        else if (code->opcode == 0x80)
            memory->write_half(code->address, code->value);
        else if (!condition_holds(code, memory))
            ++i;
    }
}
