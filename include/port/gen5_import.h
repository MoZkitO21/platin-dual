#ifndef POKEPLATINUM_PORT_GEN5_IMPORT_H
#define POKEPLATINUM_PORT_GEN5_IMPORT_H

// The optional Gen 5 look, from the player's own copy of a Gen 5 game:
//   Black, White:     the moving sprites (port/gen5_sprites.h)
//   Black 2, White 2: the moving sprites and the HP boxes (port/gen5_healthbox.h)
// The two files the game reads are made from the ROM on the device. Nothing of it is part of
// the app.

#include <nitro/types.h>

#ifdef __cplusplus
extern "C" {
#endif

BOOL Gen5Import_HasSprites(void);
BOOL Gen5Import_HasHealthBoxes(void);

// Takes what it can from the ROM. message: what happened, for the player
BOOL Gen5Import_FromRom(const char *romPath, char *message, u32 messageSize);
void Gen5Import_Remove(void); // back to Platinum's own look

// Android: after the player chose the Platinum ROM, offers to add the Gen 5 look
void Gen5Import_AskAtFirstStart(void);

// Texts in the device's language: German, else English
BOOL Gen5Import_SpeaksGerman(void);

#ifdef __cplusplus
}
#endif

#endif // POKEPLATINUM_PORT_GEN5_IMPORT_H