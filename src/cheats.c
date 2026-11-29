/* Shadow Tower USA: DuckStation-format .cht parsing and GameShark code evaluation. */
#include "cheats.h"

#include <stdlib.h>
#include <string.h>

#define RAM_BYTES 0x200000u
#define KSEG0 0x80000000u
/* The BIOS kernel and the boot executable, below the game's own code. Writes
 * to game code are fine: the runtime interprets a function whose code changed. */
#define KERNEL_END 0x80010800u

static const char *const UNSUPPORTED_TYPE = "Assembly and other non-GameShark codes are not supported.";
static const char *const UNSUPPORTED_ACTIVATION = "Codes that need manual activation are not supported.";
static const char *const UNSUPPORTED_CHOICE = "Has a value to choose but no Option or OptionRange.";
static const char *const UNSUPPORTED_OPCODE =
    "Uses a code type that is not supported; only 30, 50, 80, D0-D3 and E0-E3 are.";
static const char *const UNSUPPORTED_LINE = "Has a line that is not a GameShark code.";
static const char *const UNSUPPORTED_ADDRESS = "Uses an address outside main RAM.";
static const char *const UNSUPPORTED_ALIGNMENT = "Uses a 16-bit code at an odd address.";
static const char *const UNSUPPORTED_KERNEL = "Changes the BIOS kernel, which cannot be changed safely.";
static const char *const UNSUPPORTED_REPEAT = "Has a 50 code that is not followed by a 30 or 80 code.";
static const char *const UNSUPPORTED_DANGLING = "Ends with a condition that has no code after it.";
static const char *const UNSUPPORTED_LENGTH = "Has too many lines.";
static const char *const UNSUPPORTED_OPTIONS = "Has too many options.";
static const char *const UNSUPPORTED_EMPTY = "Has no codes.";

typedef struct Section {
    ShadowTowerCheat *cheat;
    const char *type, *activation, *line;
    int ignore, has_value, wants_choice, pending_repeat;
    uint32_t value;
    ShadowTowerCheatCode repeat;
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

static void trim(const char **text, size_t *length) {
    while (*length && is_space(**text)) {
        ++*text;
        --*length;
    }
    while (*length && is_space((*text)[*length - 1])) --*length;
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

/* A decimal, 0x hexadecimal or 0b binary number, as chtdb choices are written. */
static int parse_number(const char *text, size_t length, uint32_t *value) {
    trim(&text, &length);
    unsigned base = 10;
    if (length > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) base = 16;
    if (length > 2 && text[0] == '0' && (text[1] == 'b' || text[1] == 'B')) base = 2;
    if (base != 10) {
        text += 2;
        length -= 2;
    }
    if (!length) return 0;
    uint64_t result = 0;
    for (size_t i = 0; i < length; ++i) {
        const int digit = hex_digit(text[i]);
        if (digit < 0 || (unsigned)digit >= base) return 0;
        result = result * base + (unsigned)digit;
        if (result > UINT32_MAX) return 0;
    }
    *value = (uint32_t)result;
    return 1;
}

static int is_conditional(uint8_t opcode) { return (opcode >= 0xD0 && opcode <= 0xD3) || (opcode >= 0xE0 && opcode <= 0xE3); }

/* Parse a hex token of up to eight digits; '?' digits mark the chosen value. */
static int parse_hex(const char *text, size_t length, uint32_t *value, uint32_t *choice_mask) {
    if (!length || length > 8) return 0;
    *value = 0;
    *choice_mask = 0;
    for (size_t i = 0; i < length; ++i) {
        *value <<= 4;
        *choice_mask <<= 4;
        if (text[i] == '?') {
            *choice_mask |= 0xFu;
            continue;
        }
        const int digit = hex_digit(text[i]);
        if (digit < 0) return 0;
        *value |= (uint32_t)digit;
    }
    return 1;
}

static void add_code(Section *section, ShadowTowerCheatCode code) {
    ShadowTowerCheat *cheat = section->cheat;
    if (cheat->code_count == SHADOWTOWER_CHEAT_CODES_MAX) {
        note(&section->line, UNSUPPORTED_LENGTH);
        return;
    }
    cheat->codes[cheat->code_count++] = code;
}

static void parse_code(Section *section, const char *line, size_t length) {
    size_t split = 0;
    while (split < length && !is_space(line[split])) ++split;
    size_t value_start = split;
    while (value_start < length && is_space(line[value_start])) ++value_start;
    const size_t value_length = length - value_start;
    uint32_t word, value, address_choice, value_choice;
    if (split != 8 || !parse_hex(line, split, &word, &address_choice) || address_choice ||
        !parse_hex(line + value_start, value_length, &value, &value_choice)) {
        note(&section->line, UNSUPPORTED_LINE);
        return;
    }
    const uint8_t opcode = (uint8_t)(word >> 24);
    const uint32_t offset = word & 0x00FFFFFFu;
    if (opcode != 0x30 && opcode != 0x50 && opcode != 0x80 && !is_conditional(opcode)) {
        note(&section->line, UNSUPPORTED_OPCODE);
        return;
    }
    if (value_length > 4) {
        note(&section->line, UNSUPPORTED_LINE);
        return;
    }
    if (section->pending_repeat && opcode != 0x30 && opcode != 0x80) {
        note(&section->line, UNSUPPORTED_REPEAT);
        section->pending_repeat = 0;
        return;
    }
    if (opcode == 0x50) {
        /* 5000CCSS IIII: CC writes, SS bytes apart, each IIII higher. */
        if ((word & 0x00FF0000u) || !(word & 0x0000FF00u) || value_choice) {
            note(&section->line, UNSUPPORTED_LINE);
            return;
        }
        section->repeat = (ShadowTowerCheatCode){.increment = (uint16_t)value, .repeat = (uint8_t)(word >> 8),
                                                 .step = (uint8_t)word};
        section->pending_repeat = 1;
        return;
    }
    const int byte_sized = opcode == 0x30 || (opcode >= 0xE0 && opcode <= 0xE3);
    const uint32_t width = byte_sized ? 0xFFu : 0xFFFFu;
    if (value > width || (value_choice & ~width)) {
        note(&section->line, UNSUPPORTED_LINE);
        return;
    }
    ShadowTowerCheatCode code = {.address = KSEG0 | offset, .value = (uint16_t)value, .opcode = opcode};
    if (section->pending_repeat) {
        code.repeat = section->repeat.repeat;
        code.step = section->repeat.step;
        code.increment = section->repeat.increment;
        section->pending_repeat = 0;
    }
    if (value_choice) {
        code.choice_mask = (uint16_t)value_choice;
        while (!((value_choice >> code.choice_shift) & 1u)) ++code.choice_shift;
        section->wants_choice = 1;
    }
    const uint32_t bytes = byte_sized ? 1u : 2u;
    const uint32_t span = code.repeat ? (uint32_t)(code.repeat - 1) * code.step + bytes : bytes;
    if (offset + span > RAM_BYTES) {
        note(&section->line, UNSUPPORTED_ADDRESS);
        return;
    }
    if (!byte_sized && ((offset | (code.repeat > 1 ? code.step : 0u)) & 1u)) {
        note(&section->line, UNSUPPORTED_ALIGNMENT);
        return;
    }
    if (!is_conditional(opcode) && code.address < KERNEL_END) {
        note(&section->line, UNSUPPORTED_KERNEL);
        return;
    }
    add_code(section, code);
}

static void parse_option(Section *section, const char *value, size_t length) {
    ShadowTowerCheat *cheat = section->cheat;
    const char *colon = NULL;
    for (size_t i = 0; i < length; ++i)
        if (value[i] == ':') colon = value + i;
    uint32_t number;
    if (!colon || !parse_number(colon + 1, length - (size_t)(colon + 1 - value), &number)) {
        note(&section->line, UNSUPPORTED_LINE);
        return;
    }
    if (cheat->option_count == SHADOWTOWER_CHEAT_OPTIONS_MAX) {
        note(&section->line, UNSUPPORTED_OPTIONS);
        return;
    }
    ShadowTowerCheatOption *option = &cheat->options[cheat->option_count++];
    const char *name = value;
    size_t name_length = (size_t)(colon - value);
    trim(&name, &name_length);
    copy_text(option->name, sizeof option->name, name, name_length);
    option->value = number;
    cheat->choice_kind = SHADOWTOWER_CHEAT_CHOICE_LIST;
}

static void parse_range(Section *section, const char *value, size_t length) {
    ShadowTowerCheat *cheat = section->cheat;
    const char *colon = memchr(value, ':', length);
    uint32_t low, high;
    if (!colon || !parse_number(value, (size_t)(colon - value), &low) ||
        !parse_number(colon + 1, length - (size_t)(colon + 1 - value), &high) || low > high) {
        note(&section->line, UNSUPPORTED_LINE);
        return;
    }
    cheat->range_min = low;
    cheat->range_max = high;
    if (cheat->choice_kind == SHADOWTOWER_CHEAT_CHOICE_NONE) cheat->choice_kind = SHADOWTOWER_CHEAT_CHOICE_RANGE;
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
    trim(&value, &value_length);
    if (equals_ignoring_case(line, key_length, "Type")) {
        if (!equals_ignoring_case(value, value_length, "Gameshark")) note(&section->type, UNSUPPORTED_TYPE);
    } else if (equals_ignoring_case(line, key_length, "Activation")) {
        if (!equals_ignoring_case(value, value_length, "EndFrame") &&
            !equals_ignoring_case(value, value_length, "StartFrame"))
            note(&section->activation, UNSUPPORTED_ACTIVATION);
    } else if (equals_ignoring_case(line, key_length, "Description")) {
        copy_text(section->cheat->description, sizeof section->cheat->description, value, value_length);
    } else if (equals_ignoring_case(line, key_length, "Option")) {
        parse_option(section, value, value_length);
    } else if (equals_ignoring_case(line, key_length, "OptionRange")) {
        parse_range(section, value, value_length);
    } else if (equals_ignoring_case(line, key_length, "Value")) {
        /* Not a DuckStation key: the launcher records the player's choice with it. */
        section->has_value = parse_number(value, value_length, &section->value);
    } else if (equals_ignoring_case(line, key_length, "Ignore")) {
        section->ignore = equals_ignoring_case(value, value_length, "true");
    }
    return 1;
}

int shadowtower_cheat_choice_valid(const ShadowTowerCheat *cheat, uint32_t value) {
    if (cheat->choice_kind == SHADOWTOWER_CHEAT_CHOICE_LIST) {
        for (size_t i = 0; i < cheat->option_count; ++i)
            if (cheat->options[i].value == value) return 1;
        return 0;
    }
    if (cheat->choice_kind == SHADOWTOWER_CHEAT_CHOICE_RANGE)
        return value >= cheat->range_min && value <= cheat->range_max;
    return 0;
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
    if (section->pending_repeat) note(&section->line, UNSUPPORTED_REPEAT);
    if (section->wants_choice && cheat->choice_kind == SHADOWTOWER_CHEAT_CHOICE_NONE)
        note(&section->line, UNSUPPORTED_CHOICE);
    if (cheat->choice_kind == SHADOWTOWER_CHEAT_CHOICE_LIST) cheat->choice = cheat->options[0].value;
    if (cheat->choice_kind == SHADOWTOWER_CHEAT_CHOICE_RANGE) cheat->choice = cheat->range_min;
    if (section->has_value && shadowtower_cheat_choice_valid(cheat, section->value)) cheat->choice = section->value;
    const char *reason = section->type ? section->type : section->activation ? section->activation : section->line;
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
        trim(&line, &line_length);
        if (line_length >= 2 && line[0] == '[' && line[line_length - 1] == ']') {
            finish(&section, list, start);
            memset(&section, 0, sizeof section);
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
    memset(list, 0, sizeof *list);
}

static uint16_t code_value(const ShadowTowerCheatCode *code, uint32_t choice) {
    if (!code->choice_mask) return code->value;
    return (uint16_t)((code->value & ~code->choice_mask) | ((choice << code->choice_shift) & code->choice_mask));
}

static int condition_holds(const ShadowTowerCheatCode *code, uint16_t value, const ShadowTowerCheatMemory *memory) {
    const int byte_sized = code->opcode >= 0xE0;
    const uint16_t current = byte_sized ? memory->read_byte(code->address) : memory->read_half(code->address);
    switch (code->opcode & 0x0Fu) {
    case 0: return current == value;
    case 1: return current != value;
    case 2: return current < value;
    default: return current > value;
    }
}

void shadowtower_cheat_apply(const ShadowTowerCheat *cheat, const ShadowTowerCheatMemory *memory) {
    for (size_t i = 0; i < cheat->code_count; ++i) {
        const ShadowTowerCheatCode *code = &cheat->codes[i];
        const uint16_t value = code_value(code, cheat->choice);
        if (is_conditional(code->opcode)) {
            if (!condition_holds(code, value, memory)) ++i;
            continue;
        }
        const unsigned writes = code->repeat ? code->repeat : 1u;
        for (unsigned n = 0; n < writes; ++n) {
            const uint32_t address = code->address + n * code->step;
            const uint16_t written = (uint16_t)(value + n * code->increment);
            if (code->opcode == 0x30) memory->write_byte(address, (uint8_t)written);
            else memory->write_half(address, written);
        }
    }
}
