#ifndef POKEPLATINUM_PORT_GEN5_HEALTHBOX_H
#define POKEPLATINUM_PORT_GEN5_HEALTHBOX_H

// The HP boxes of White 2 in battles, in the place of the game's own. A hit takes the HP at once:
// the number and the bar show what's left, and what was lost blinks red for a moment.
//
// The pictures are read from gen5-healthbox.bin in the app's folder, which is made from the
// player's own copy of White 2. Without it the game's boxes stay. The boxes of the Safari Zone
// and of the Pal Park always do.

#include <nitro/types.h>

#include "battle/healthbox.h"

#ifdef __cplusplus
extern "C" {
#endif

// The file was replaced or removed
void Gen5HealthBox_Reload(void);

// Whether this box is one of White 2's
BOOL Gen5HealthBox_Has(const HealthBox *healthbox);
// After the resources of the box have been loaded: its colors
void Gen5HealthBox_LoadPalette(const HealthBox *healthbox, int paletteResourceID);
// As HealthBox_DrawInfo
void Gen5HealthBox_DrawInfo(HealthBox *healthbox, u32 hp, u32 flags);
// One frame of the change that HealthBox_CalcHP and HealthBox_CalcExp have prepared. -1: done
s32 Gen5HealthBox_UpdateHP(HealthBox *healthbox);
s32 Gen5HealthBox_UpdateExp(HealthBox *healthbox);

#ifdef __cplusplus
}
#endif

#endif // POKEPLATINUM_PORT_GEN5_HEALTHBOX_H
