/* Shadow Tower USA: applies the cheats in SHADOWTOWER_CHEATS_FILE each VBlank during gameplay. */
#include "cheats.h"
#include "function_overrides.h"
#include "gameplay_image.h"

#include "mod_plugins.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILE_MAX_BYTES (1u << 20)

void shadowtower_cheats_vblank(void);

static ShadowTowerCheatList cheats;
static const ShadowTowerCodeWord gameplay[] = {SHADOWTOWER_GAMEPLAY_WORDS};

/* Compiled guest code: ST.EXE and the overlays loaded at 0x801EB000. */
static int is_code(uint32_t address) {
    return (address >= 0x80010000u && address < 0x80088800u) || (address >= 0x801EB000u && address < 0x801EFD60u);
}

/* A cheat that changes code goes through the code-word path, so the runtime
 * stops running the compiled function and interprets the patched one. */
static void write_code(uint32_t address, uint32_t value, uint32_t mask) {
    const uint32_t word_address = address & ~3u;
    const uint32_t shift = (address & 3u) * 8u;
    const uint32_t word = psx_mod_read_word(word_address);
    psx_mod_write_code_word(word_address, (word & ~(mask << shift)) | ((value & mask) << shift));
}

/* Writes only what differs: rewriting a held value every VBlank would make the
 * runtime recheck a patched function's code each time. */
static void write_byte(uint32_t address, uint8_t value) {
    if (psx_mod_read_byte(address) == value) return;
    if (is_code(address)) write_code(address, value, 0xFFu);
    else psx_mod_write_byte(address, value);
}

static void write_half(uint32_t address, uint16_t value) {
    if (psx_mod_read_half(address) == value) return;
    if (is_code(address)) write_code(address, value, 0xFFFFu);
    else psx_mod_write_half(address, value);
}

static const ShadowTowerCheatMemory memory = {psx_mod_read_byte, psx_mod_read_half, write_byte, write_half};

static char *read_file(const char *path, size_t *length) {
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    char *text = malloc(FILE_MAX_BYTES + 1);
    *length = text ? fread(text, 1, FILE_MAX_BYTES + 1, file) : 0;
    const int complete = text && !ferror(file) && *length <= FILE_MAX_BYTES;
    fclose(file);
    if (!complete) {
        free(text);
        return NULL;
    }
    return text;
}

/* Codes write the gameplay executable's data, which the title screen and other
 * executables reuse for their own, so they only run while ST.EXE is resident. */
static int gameplay_resident(void) {
    for (size_t i = 0; i < sizeof gameplay / sizeof gameplay[0]; ++i)
        if (psx_mod_read_word(gameplay[i].address) != gameplay[i].value) return 0;
    return 1;
}

void shadowtower_cheats_vblank(void) {
    if (!cheats.count || !gameplay_resident()) return;
    for (size_t i = 0; i < cheats.count; ++i) shadowtower_cheat_apply(&cheats.items[i], &memory);
}

PSX_MOD_CONSTRUCTOR(register_cheats) {
    const char *path = getenv("SHADOWTOWER_CHEATS_FILE");
    if (!path || !*path) return;
    size_t length = 0;
    char *text = read_file(path, &length);
    if (!text) {
        fprintf(stderr, "Shadow Tower: could not read SHADOWTOWER_CHEATS_FILE \"%s\" (at most 1 MiB). "
                "Cheats are off.\n", path);
        return;
    }
    const int parsed = shadowtower_cheats_parse(text, length, &cheats);
    free(text);
    if (!parsed) {
        fprintf(stderr, "Shadow Tower: out of memory reading cheats. Cheats are off.\n");
        shadowtower_cheats_free(&cheats);
        return;
    }
    size_t kept = 0;
    for (size_t i = 0; i < cheats.count; ++i) {
        const ShadowTowerCheat *cheat = &cheats.items[i];
        if (cheat->unsupported) {
            fprintf(stderr, "Shadow Tower: skipping cheat \"%s\": %s\n", cheat->name, cheat->unsupported);
            continue;
        }
        fprintf(stderr, "Shadow Tower: cheat \"%s\" is on.\n", cheat->name);
        if (kept != i) memcpy(&cheats.items[kept], cheat, sizeof *cheat);
        ++kept;
    }
    cheats.count = kept;
}
