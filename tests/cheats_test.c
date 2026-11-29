#include "cheats.h"

#include <stdio.h>
#include <string.h>

#define T(x) do { if (!(x)) { fprintf(stderr, "FAIL: %s\n", #x); return 1; } } while (0)

static uint8_t ram[0x200000];

static uint8_t read_byte(uint32_t address) { return ram[address & 0x1FFFFFu]; }
static uint16_t read_half(uint32_t address) {
    return (uint16_t)(read_byte(address) | read_byte(address + 1) << 8);
}
static void write_byte(uint32_t address, uint8_t value) { ram[address & 0x1FFFFFu] = value; }
static void write_half(uint32_t address, uint16_t value) {
    write_byte(address, (uint8_t)value);
    write_byte(address + 1, (uint8_t)(value >> 8));
}

static const ShadowTowerCheatMemory memory = {read_byte, read_half, write_byte, write_half};

static ShadowTowerCheatList parse(const char *text) {
    ShadowTowerCheatList list = {0};
    if (!shadowtower_cheats_parse(text, strlen(text), &list)) list.count = 0;
    return list;
}

static const ShadowTowerCheat *find(const ShadowTowerCheatList *list, const char *name) {
    for (size_t i = 0; i < list->count; ++i)
        if (!strcmp(list->items[i].name, name)) return &list->items[i];
    return NULL;
}

/* The published USA file, as DuckStation's chtdb ships it. */
static const char *const SLUS_00863 =
    "; CHTDB: ; [ Shadow Tower (USA) (1999) (Agetec) {SLUS-00863} <shadwtwr> ]\r\n"
    "\r\n"
    "[Infinite Duration All Equipped Items]\r\nType = Gameshark\r\nActivation = EndFrame\r\n8003D262 2400\r\n\r\n"
    "[Status Always Normal]\r\nType = Gameshark\r\nActivation = EndFrame\r\n80198F54 0000\r\n\r\n"
    "[Max HP]\r\nType = Gameshark\r\nActivation = EndFrame\r\n80198F28 2AED\r\n\r\n"
    "[Infinite HP]\r\nType = Gameshark\r\nActivation = EndFrame\r\n80198F2A 2AED\r\n";

int main(void) {
    ShadowTowerCheatList list = parse(SLUS_00863);
    T(list.count == 4);
    const ShadowTowerCheat *equipment = find(&list, "Infinite Duration All Equipped Items");
    T(equipment && equipment->unsupported && strstr(equipment->unsupported, "game's code"));
    const ShadowTowerCheat *hp = find(&list, "Infinite HP");
    T(hp && !hp->unsupported && hp->code_count == 1);
    T(hp->codes[0].opcode == 0x80 && hp->codes[0].address == 0x80198F2Au && hp->codes[0].value == 0x2AED);
    /* Sections span from their name line to the next one, for the launcher to copy. */
    const ShadowTowerCheat *max_hp = find(&list, "Max HP");
    T(!strncmp(SLUS_00863 + max_hp->begin, "[Max HP]\r\n", 10));
    T(!strncmp(SLUS_00863 + max_hp->end, "[Infinite HP]", 13));
    T(hp->end == strlen(SLUS_00863));
    shadowtower_cheat_apply(hp, &memory);
    T(read_half(0x80198F2Au) == 0x2AED);
    shadowtower_cheats_free(&list);
    T(!list.items && !list.count);

    /* Writes, and conditionals that gate only the next line. */
    list = parse("[Conditions]\n"
                 "D0101000 0005\n80101100 1111\n"
                 "D1101000 0005\n80101102 2222\n"
                 "D2101000 0006\n30101104 0033\n"
                 "D3101000 0004\n30101105 0044\n"
                 "E0101000 0006\n30101106 0055\n"
                 "E1101000 0005\n30101107 0066\n"
                 "E2101000 0005\n30101108 0077\n"
                 "E3101000 0004\n30101109 0088\n"
                 "8010110A ABCD\n");
    T(list.count == 1 && !list.items[0].unsupported && list.items[0].code_count == 17);
    memset(ram, 0, sizeof ram);
    write_half(0x80101000u, 5);
    shadowtower_cheat_apply(&list.items[0], &memory);
    T(read_half(0x80101100u) == 0x1111);
    T(read_half(0x80101102u) == 0);
    T(read_byte(0x80101104u) == 0x33 && read_byte(0x80101105u) == 0x44);
    T(read_byte(0x80101106u) == 0 && read_byte(0x80101107u) == 0);
    T(read_byte(0x80101108u) == 0 && read_byte(0x80101109u) == 0x88);
    T(read_half(0x8010110Au) == 0xABCD);
    shadowtower_cheats_free(&list);

    /* What is listed but cannot be applied, and why. */
    list = parse("; leading comment\n"
                 "[Assembly]\nType = Assembly\n.org 0x80100000\nnop\n"
                 "[Manual]\nActivation = Manual\n80100000 0001\n"
                 "[Range]\nOptionRange = 1:100\n80100000 00??\n"
                 "[Choice]\n80100000 00??\n"
                 "[Opcode]\n90100000 00000001\n"
                 "[Garbage]\nnot a code\n"
                 "[Outside RAM]\n80300000 0001\n"
                 "[Odd]\n80100001 0001\n"
                 "[Overlay]\n301EB100 0001\n"
                 "[Kernel]\n80000100 0001\n"
                 "[Read code]\nD0040000 0001\n80100000 0001\n"
                 "[Dangling]\n80100000 0001\nD0100000 0001\n"
                 "[Empty]\nDescription = Nothing here\n"
                 "[Skipped]\nIgnore = true\n80100000 0001\n"
                 "[Byte too wide]\n30100000 0100\n"
                 "[Start]\nActivation = StartFrame\nDescription = Applied at VBlank too\n30100000 0001\n");
    T(list.count == 15 && !find(&list, "Skipped"));
    T(strstr(find(&list, "Assembly")->unsupported, "Assembly"));
    T(strstr(find(&list, "Manual")->unsupported, "manual"));
    T(strstr(find(&list, "Range")->unsupported, "choose"));
    T(strstr(find(&list, "Choice")->unsupported, "choose"));
    T(strstr(find(&list, "Opcode")->unsupported, "code type"));
    T(strstr(find(&list, "Garbage")->unsupported, "not a GameShark code"));
    T(strstr(find(&list, "Outside RAM")->unsupported, "outside main RAM"));
    T(strstr(find(&list, "Odd")->unsupported, "odd address"));
    T(strstr(find(&list, "Overlay")->unsupported, "game's code"));
    T(strstr(find(&list, "Kernel")->unsupported, "game's code"));
    T(!find(&list, "Read code")->unsupported);
    T(strstr(find(&list, "Dangling")->unsupported, "condition"));
    T(strstr(find(&list, "Empty")->unsupported, "no codes"));
    T(!strcmp(find(&list, "Empty")->description, "Nothing here"));
    T(strstr(find(&list, "Byte too wide")->unsupported, "not a GameShark code"));
    T(!find(&list, "Start")->unsupported && !strcmp(find(&list, "Start")->description, "Applied at VBlank too"));
    shadowtower_cheats_free(&list);

    /* A byte order mark does not hide the first section. */
    list = parse("\xEF\xBB\xBF[First]\n80100000 0001\n");
    T(list.count == 1 && !strcmp(list.items[0].name, "First") && !list.items[0].unsupported);
    T(list.items[0].begin == 3);
    shadowtower_cheats_free(&list);

    /* Long names are cut at a character boundary; extra codes make a cheat unsupported. */
    char text[8192];
    int used = snprintf(text, sizeof text, "[");
    for (int i = 0; i < 70; ++i) used += snprintf(text + used, sizeof text - (size_t)used, "\xC3\xA9");
    used += snprintf(text + used, sizeof text - (size_t)used, "]\n");
    for (int i = 0; i <= SHADOWTOWER_CHEAT_CODES_MAX; ++i)
        used += snprintf(text + used, sizeof text - (size_t)used, "80100000 0001\n");
    list = parse(text);
    T(list.count == 1 && strlen(list.items[0].name) == 126);
    T(strstr(list.items[0].unsupported, "too many"));
    shadowtower_cheats_free(&list);
    return 0;
}
