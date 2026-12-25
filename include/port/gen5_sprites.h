#ifndef POKEPLATINUM_PORT_GEN5_SPRITES_H
#define POKEPLATINUM_PORT_GEN5_SPRITES_H

// The moving Pokemon sprites of Black and White in place of Platinum's own, wherever the
// game draws Pokemon with a PokemonSpriteManager (battles, summary, Pokedex, evolution...).
//
// The pictures come from the player's own copy of a Gen 5 game: the archive a/0/0/4 of
// that ROM, saved by port/gen5_import.c as "gen5-sprites.narc" in the app's folder (SIM_SettingsPath). They are
// never part of the app. Without the file the game draws its own sprites.
//
// A Gen 5 sprite is a puppet of up to 28 parts that move, turn and stretch. It's put
// together on the CPU for each frame and drawn as one quad with a texture of its own
// (SIM_SetOverrideTexture), through the same transforms as the original sprite. Its
// palette takes the original's place in the manager, so fades and flashes just work.

#include "pokemon_sprite.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Gen5SpriteQuad {
    int x; // of the canvas' top left corner, from the centre of the 80x80 frame
    int y;
    int width; // negative: mirrored
    int height;
} Gen5SpriteQuad;

// Puts sprite `index`'s own Gen 5 palette in place of the one just loaded
void Gen5Sprites_LoadPalette(const PokemonSpriteTemplate *spriteTemplate, u16 *palette);

// Makes sprite `index`'s picture for this frame. FALSE: draw the original.
BOOL Gen5Sprites_Prepare(PokemonSpriteManager *monSpriteMan, int index, Gen5SpriteQuad *quad);

// The first 28 bytes of a file are the archive's
BOOL Gen5Sprites_IsArchive(const u8 *header);
// The file was replaced or removed: looked at again when no sprite is in use
void Gen5Sprites_Reload(void);
// "LZ11". NULL if it's broken; else free() it
u8 *Gen5Sprites_Decompress(const u8 *in, u32 inSize, u32 *outSize);

// The managers there are, whose sprites may get 2D copies
void Gen5Sprites_AddManager(PokemonSpriteManager *monSpriteMan);
void Gen5Sprites_RemoveManager(const PokemonSpriteManager *monSpriteMan);

// Battles lay 2D copies of a Pokemon over it (stat changes, afterimages, while a Poke Ball
// opens...). Gives the 10x10 tiles of the copy, in the order of
// CharacterSprite_LoadPokemonSprite. From then on the tiles at `dest`, in video memory, move
// along with the sprite. NULL: use the original's tiles.
u8 *Gen5Sprites_MakeCopy(const void *owner, const PokemonSprite *monSprite, u8 *dest);
// Once per frame, before the sprites are drawn
void Gen5Sprites_UpdateCopies(const PokemonSpriteManager *monSpriteMan);
// The copies of an owner, or the one at `dest`, are gone
void Gen5Sprites_EndCopies(const void *owner);
void Gen5Sprites_EndCopy(const u8 *dest);
// A palette was read from an archive: if it's for a copy, the Gen 5 one goes in its place
void Gen5Sprites_ReplaceCopyPalette(int narcID, int member, u16 *palette);

#ifdef __cplusplus
}
#endif

#endif // POKEPLATINUM_PORT_GEN5_SPRITES_H
