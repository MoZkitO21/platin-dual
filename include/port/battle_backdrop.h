#ifndef POKEPLATINUM_PORT_BATTLE_BACKDROP_H
#define POKEPLATINUM_PORT_BATTLE_BACKDROP_H

#include <nitro/types.h>

// Painted battle backgrounds (from ROM hacks, see battle_backdrop_data.inc) in place of the
// game's, chosen by map, ground and time of day. The picture stands in for the background
// layer and uses its palettes, so the game's fades and flashes work on it; the bases the
// Pokemon stand on are part of it. They fill a wide screen.

// The battle's place (before its graphics are set up)
void BattleBackdrop_Choose(int mapHeaderID, int background, int terrain, int timeOfDay);
// There's a picture for this battle
BOOL BattleBackdrop_HasPicture(void);
// The battle's background layer is there / gone
void BattleBackdrop_Show(void);
void BattleBackdrop_Hide(void);
BOOL BattleBackdrop_IsShown(void);
// A palette was read from an archive: if it's the background's, the picture's goes in its place
void BattleBackdrop_ReplacePalette(int narcID, int member, u16 *palette, u32 size);
// An attack fills the base background layer (a wave, say): it's to fill a wide screen too
void BattleBackdrop_SetBaseLayerFull(BOOL full);
// The battle opens with an effect all over the screen (grass, water, sand...): on a wide screen
// it goes on beside the text box, the grass and the rocks down to the ground
void BattleBackdrop_SetOpening(BOOL opening, int terrain);
// Every frame: keeps the HP boxes at the edges of a wide screen
void BattleBackdrop_Update(void);

#endif // POKEPLATINUM_PORT_BATTLE_BACKDROP_H