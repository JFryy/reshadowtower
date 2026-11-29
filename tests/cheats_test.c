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

/* Every cheat in the shipped file can be applied. */
static int check_default_file(const char *path) {
    static char text[1 << 20];
    FILE *file = fopen(path, "rb");
    T(file);
    const size_t length = fread(text, 1, sizeof text - 1, file);
    fclose(file);
    text[length] = '\0';
    ShadowTowerCheatList list = parse(text);
    T(list.count == 61);
    for (size_t i = 0; i < list.count; ++i) {
        if (list.items[i].unsupported) fprintf(stderr, "%s: %s\n", list.items[i].name, list.items[i].unsupported);
        T(!list.items[i].unsupported);
    }
    const ShadowTowerCheat *slot = find(&list, "Equipped item slots\\Right Hand");
    T(slot && slot->choice_kind == SHADOWTOWER_CHEAT_CHOICE_RANGE && slot->range_max == 4095);
    shadowtower_cheats_free(&list);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2 || check_default_file(argv[1])) return 1;
    ShadowTowerCheatList list = parse(SLUS_00863);
    T(list.count == 4);
    for (size_t i = 0; i < list.count; ++i) T(!list.items[i].unsupported);
    /* The durability cheat turns "sb v1, 0x140(v0)" at 0x8003D260 into a no-op. */
    const ShadowTowerCheat *equipment = find(&list, "Infinite Duration All Equipped Items");
    write_half(0x8003D260u, 0x0140);
    write_half(0x8003D262u, 0xA043);
    shadowtower_cheat_apply(equipment, &memory);
    T(read_half(0x8003D260u) == 0x0140 && read_half(0x8003D262u) == 0x2400);
    const ShadowTowerCheat *hp = find(&list, "Infinite HP");
    T(hp->code_count == 1 && hp->codes[0].opcode == 0x80 && hp->codes[0].address == 0x80198F2Au &&
      hp->codes[0].value == 0x2AED);
    /* Sections span from their name line to the next one, for the launcher to copy. */
    const ShadowTowerCheat *max_hp = find(&list, "Max HP");
    T(!strncmp(SLUS_00863 + max_hp->begin, "[Max HP]\r\n", 10));
    T(!strncmp(SLUS_00863 + max_hp->end, "[Infinite HP]", 13));
    T(hp->end == strlen(SLUS_00863));
    shadowtower_cheat_apply(hp, &memory);
    T(read_half(0x80198F2Au) == 0x2AED);
    shadowtower_cheats_free(&list);
    T(!list.items && !list.count);

    /* Writes, and conditionals that gate only the next code. */
    list = parse("[Conditions]\n"
                 "D0101000 0005\n80101100 1111\n"
                 "D1101000 0005\n80101102 2222\n"
                 "D2101000 0006\n30101104 0033\n"
                 "D3101000 0004\n30101105 0044\n"
                 "E0101000 0006\n30101106 0055\n"
                 "E1101000 0005\n30101107 0066\n"
                 "E2101000 0005\n30101108 0077\n"
                 "E3101000 0004\n30101109 0088\n"
                 "D1101000 0005\n5000030A 0001\n80101200 0010\n"
                 "8010110A ABCD\n");
    T(list.count == 1 && !list.items[0].unsupported && list.items[0].code_count == 19);
    memset(ram, 0, sizeof ram);
    write_half(0x80101000u, 5);
    shadowtower_cheat_apply(&list.items[0], &memory);
    T(read_half(0x80101100u) == 0x1111);
    T(read_half(0x80101102u) == 0);
    T(read_byte(0x80101104u) == 0x33 && read_byte(0x80101105u) == 0x44);
    T(read_byte(0x80101106u) == 0 && read_byte(0x80101107u) == 0);
    T(read_byte(0x80101108u) == 0 && read_byte(0x80101109u) == 0x88);
    T(read_half(0x80101200u) == 0 && read_half(0x8010120Au) == 0); /* the skipped condition covers the repeater */
    T(read_half(0x8010110Au) == 0xABCD);
    shadowtower_cheats_free(&list);

    /* Serial repeaters, as in "Have All Items": 255 halfwords, 2 bytes apart. */
    list = parse("[Have All Items]\n5000FF02 0000\n801C7590 0063\n"
                 "[Counting]\n50000404 0002\n30101300 0010\n");
    T(list.count == 2 && !list.items[0].unsupported && !list.items[1].unsupported);
    memset(ram, 0, sizeof ram);
    shadowtower_cheat_apply(&list.items[0], &memory);
    T(read_half(0x801C7590u) == 0x63 && read_half(0x801C7590u + 254u * 2u) == 0x63);
    T(read_half(0x801C7590u + 255u * 2u) == 0);
    shadowtower_cheat_apply(&list.items[1], &memory);
    T(read_byte(0x80101300u) == 0x10 && read_byte(0x80101304u) == 0x12 && read_byte(0x8010130Cu) == 0x16);
    T(read_byte(0x80101310u) == 0);
    shadowtower_cheats_free(&list);

    /* Value choices: '?' digits take the chosen value, from a list or a range. */
    list = parse("[Range]\nOptionRange = 1:100\n80100000 00??\n"
                 "[Picked]\nValue = 42\nOptionRange = 1:100\n80100002 00??\n"
                 "[Out of range]\nValue = 101\nOptionRange = 1:100\n80100004 00??\n"
                 "[List]\nOption = Dagger:0x10\nOption = Long Sword : 0b100000\nValue = 32\n80100006 0??0\n");
    T(list.count == 4);
    for (size_t i = 0; i < list.count; ++i) T(!list.items[i].unsupported);
    const ShadowTowerCheat *range = find(&list, "Range");
    T(range->choice_kind == SHADOWTOWER_CHEAT_CHOICE_RANGE && range->range_min == 1 && range->range_max == 100);
    T(range->choice == 1 && find(&list, "Picked")->choice == 42 && find(&list, "Out of range")->choice == 1);
    const ShadowTowerCheat *options = find(&list, "List");
    T(options->choice_kind == SHADOWTOWER_CHEAT_CHOICE_LIST && options->option_count == 2);
    T(!strcmp(options->options[1].name, "Long Sword") && options->options[1].value == 32 && options->choice == 32);
    T(shadowtower_cheat_choice_valid(options, 16) && !shadowtower_cheat_choice_valid(options, 17));
    memset(ram, 0, sizeof ram);
    for (size_t i = 0; i < list.count; ++i) shadowtower_cheat_apply(&list.items[i], &memory);
    T(read_half(0x80100000u) == 1 && read_half(0x80100002u) == 42 && read_half(0x80100004u) == 1);
    T(read_half(0x80100006u) == 0x200);
    shadowtower_cheats_free(&list);

    /* What is listed but cannot be applied, and why. */
    list = parse("; leading comment\n"
                 "[Assembly]\nType = Assembly\n.org 0x80100000\nnop\n"
                 "[Manual]\nActivation = Manual\n80100000 0001\n"
                 "[Choice]\n80100000 00??\n"
                 "[Opcode]\n90100000 00000001\n"
                 "[Garbage]\nnot a code\n"
                 "[Outside RAM]\n80300000 0001\n"
                 "[Repeat past RAM]\n50001002 0000\n801FFFF0 0001\n"
                 "[Odd]\n80100001 0001\n"
                 "[Odd step]\n50000203 0000\n80100000 0001\n"
                 "[Kernel]\n80000100 0001\n"
                 "[Boot]\n30010400 0001\n"
                 "[Game code]\n301EB100 0001\n"
                 "[Read kernel]\nD0000100 0001\n80100000 0001\n"
                 "[Lone repeater]\n5000FF02 0000\n"
                 "[Repeated condition]\n5000FF02 0000\nD0100000 0001\n80100000 0001\n"
                 "[Dangling]\n80100000 0001\nD0100000 0001\n"
                 "[Empty]\nDescription = Nothing here\n"
                 "[Skipped]\nIgnore = true\n80100000 0001\n"
                 "[Byte too wide]\n30100000 0100\n"
                 "[Start]\nActivation = StartFrame\nDescription = Applied at VBlank too\n30100000 0001\n");
    T(list.count == 19 && !find(&list, "Skipped"));
    T(strstr(find(&list, "Assembly")->unsupported, "Assembly"));
    T(strstr(find(&list, "Manual")->unsupported, "manual"));
    T(strstr(find(&list, "Choice")->unsupported, "no Option"));
    T(strstr(find(&list, "Opcode")->unsupported, "code type"));
    T(strstr(find(&list, "Garbage")->unsupported, "not a GameShark code"));
    T(strstr(find(&list, "Outside RAM")->unsupported, "outside main RAM"));
    T(strstr(find(&list, "Repeat past RAM")->unsupported, "outside main RAM"));
    T(strstr(find(&list, "Odd")->unsupported, "odd address"));
    T(strstr(find(&list, "Odd step")->unsupported, "odd address"));
    T(strstr(find(&list, "Kernel")->unsupported, "kernel"));
    T(strstr(find(&list, "Boot")->unsupported, "kernel"));
    T(!find(&list, "Game code")->unsupported);
    T(!find(&list, "Read kernel")->unsupported);
    T(strstr(find(&list, "Lone repeater")->unsupported, "50 code"));
    T(strstr(find(&list, "Repeated condition")->unsupported, "50 code"));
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
