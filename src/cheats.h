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

/* One GameShark line: an opcode (the top address byte), a RAM address and a value. */
typedef struct ShadowTowerCheatCode {
    uint32_t address;
    uint16_t value;
    uint8_t opcode;
} ShadowTowerCheatCode;

typedef struct ShadowTowerCheat {
    char name[SHADOWTOWER_CHEAT_NAME_MAX];
    char description[SHADOWTOWER_CHEAT_DESCRIPTION_MAX];
    /* Why the cheat cannot be applied, or NULL when it can. Static text. */
    const char *unsupported;
    /* The section's bytes in the parsed text, from its [name] line up to the next one. */
    size_t begin, end;
    size_t code_count;
    ShadowTowerCheatCode codes[SHADOWTOWER_CHEAT_CODES_MAX];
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

/* Apply one supported cheat's codes once. Conditionals (D0-D3, E0-E3) run the
 * next line only when they hold. */
void shadowtower_cheat_apply(const ShadowTowerCheat *cheat, const ShadowTowerCheatMemory *memory);

#ifdef __cplusplus
}
#endif
