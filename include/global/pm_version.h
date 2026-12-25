#ifndef POKEPLATINUM_PM_VERSION_H
#define POKEPLATINUM_PM_VERSION_H

#include "constants/versions.h"

extern const u8 gGameVersion;

// The language of the player's ROM, set at startup (src/port/rom_language.c). The build's
// GAME_LANGUAGE is only the default
extern u8 gGameLanguage;
#undef GAME_LANGUAGE
#define GAME_LANGUAGE gGameLanguage

#endif // POKEPLATINUM_PM_VERSION_H
