#ifndef POKEPLATINUM_PORT_ROM_LANGUAGE_H
#define POKEPLATINUM_PORT_ROM_LANGUAGE_H

// The port's code is the US game's; texts and graphics come from the player's ROM. The
// German game (CPUD) differs from the US one in a few places of its code as well: which
// language it is, centimetres instead of inches, the keyboard's umlauts, the alphabetical
// word lists, the staff roll and some positions. gGameLanguage (GAME_LANGUAGE) is set from
// the ROM's header at startup, and the lists are read from the ROM's own code files.

#include <nitro/types.h>

#include "constants/versions.h"
#include "global/pm_version.h"

#ifdef __cplusplus
extern "C" {
#endif

// Once at startup, in the game's directory
void RomLanguage_Init(void);

static inline BOOL RomLanguage_IsGerman(void)
{
    return gGameLanguage == LANGUAGE_GERMAN;
}

// The ROM is the US game's, which the tables and instructions of rom_patches.h are for
BOOL RomLanguage_IsUS(void);

typedef struct RomWordList {
    const u16 *words;
    u32 length;
} RomWordList;

// Easy chat words in the ROM's alphabetical order. FALSE: use the built-in list
BOOL RomLanguage_WordGroup(int group, RomWordList *out);
const u16 *RomLanguage_WordsByLetter(int letter); // ends with 0xFFFF; NULL: use the built-in list

// The staff roll: rows of message, y, centered. NULL: use the built-in list
const u16 (*RomLanguage_Credits(int *count))[3];

#ifdef __cplusplus
}
#endif

#endif // POKEPLATINUM_PORT_ROM_LANGUAGE_H