#pragma once
/* Shadow Tower USA: DuckStation-format .cht cheat files, shared by the runtime and the launcher. */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SHADOWTOWER_CHEAT_NAME_MAX 128
#define SHADOWTOWER_CHEAT_DESCRIPTION_MAX 512
#define SHADOWTOWER_CHEAT_CODES_MAX 64
#define SHADOWTOWER_CHEAT_OPTIONS_MAX 64
#define SHADOWTOWER_CHEAT_OPTION_NAME_MAX 64

/* One GameShark code: an opcode (the top address byte), a RAM address and a
 * value. A 50 serial repeater folds into the write after it: repeat writes,
 * each step bytes and increment higher than the last. */
typedef struct ShadowTowerCheatCode {
    uint32_t address;
    uint16_t value;
    uint16_t increment;
    uint16_t choice_mask; /* value bits taken from the chosen value, from '?' digits */
    uint8_t choice_shift;
    uint8_t opcode;
    uint8_t repeat; /* 0 for a single write */
    uint8_t step;
} ShadowTowerCheatCode;

typedef struct ShadowTowerCheatOption {
    char name[SHADOWTOWER_CHEAT_OPTION_NAME_MAX];
    uint32_t value;
} ShadowTowerCheatOption;

typedef enum ShadowTowerCheatChoice {
    SHADOWTOWER_CHEAT_CHOICE_NONE,
    SHADOWTOWER_CHEAT_CHOICE_LIST,  /* Option = Name:Value lines */
    SHADOWTOWER_CHEAT_CHOICE_RANGE, /* OptionRange = min:max */
} ShadowTowerCheatChoice;

typedef struct ShadowTowerCheat {
    char name[SHADOWTOWER_CHEAT_NAME_MAX];
    char description[SHADOWTOWER_CHEAT_DESCRIPTION_MAX];
    /* Why the cheat cannot be applied, or NULL when it can. Static text. */
    const char *unsupported;
    /* The section's bytes in the parsed text, from its [name] line up to the next one. */
    size_t begin, end;
    size_t code_count;
    ShadowTowerCheatCode codes[SHADOWTOWER_CHEAT_CODES_MAX];
    ShadowTowerCheatChoice choice_kind;
    uint32_t range_min, range_max;
    size_t option_count;
    ShadowTowerCheatOption options[SHADOWTOWER_CHEAT_OPTIONS_MAX];
    /* The value the codes use: a "Value = N" line when it is one of the
     * choices, otherwise the first option or the range minimum. */
    uint32_t choice;
} ShadowTowerCheat;

typedef struct ShadowTowerCheatList {
    ShadowTowerCheat *items;
    size_t count, capacity;
} ShadowTowerCheatList;

/* Guest RAM access for shadowtower_cheat_apply. */
typedef struct ShadowTowerCheatMemory {
    uint8_t (*read_byte)(uint32_t address);
    uint16_t (*read_half)(uint32_t address);
    void (*write_byte)(uint32_t address, uint8_t value);
    void (*write_half)(uint32_t address, uint16_t value);
} ShadowTowerCheatMemory;

/* Parse .cht text into list, which must start empty. Every [name] section
 * becomes one cheat, except those marked "Ignore = true". Returns 0 when out
 * of memory; the list still holds what was parsed and must be freed. */
int shadowtower_cheats_parse(const char *text, size_t length, ShadowTowerCheatList *list);

void shadowtower_cheats_free(ShadowTowerCheatList *list);

/* Whether value is one the cheat offers: an option's value or within its range. */
int shadowtower_cheat_choice_valid(const ShadowTowerCheat *cheat, uint32_t value);

/* Apply one supported cheat's codes once, with its chosen value. Conditionals
 * (D0-D3, E0-E3) run the next code only when they hold. */
void shadowtower_cheat_apply(const ShadowTowerCheat *cheat, const ShadowTowerCheatMemory *memory);

#ifdef __cplusplus
}
#endif
