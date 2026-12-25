// Moving Black and White sprites. See include/port/gen5_sprites.h
#include "port/gen5_sprites.h"

#include <nitro.h>
#include <math.h>
#include <nnsys.h>
#include <simulator/sim_carts.h>
#include <simulator/sim_texture_packs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/graphics.h"
#include "constants/narc.h"
#include "constants/species.h"

#include "heap.h"
#include "narc.h"
#include "pokemon_sprite.h"
#include "port/gen5_healthbox.h"

#define ARCHIVE_FILE "gen5-sprites.narc"

// The archive has 20 files for each sprite: the front ones, the back ones, two palettes
#define FILES_PER_SPRITE   20
#define FILE_BACK          9 // first file of the back sprite
#define FILE_PARTS         2 // the parts, as one 256 pixels wide picture
#define FILE_PARTS_FEMALE  3 // empty: same as the male's
#define FILE_CELL_ANIM     5
#define FILE_MULTICELL     6
#define FILE_MULTICELL_ANIM 7
#define FILE_CELL_RECTS    8
#define FILE_PALETTE       18
#define FILE_PALETTE_SHINY 19

#define ARCEUS_PALETTES 14253 // of the types from Fighting on, normal and shiny in turns

// Black 2 and White 2 have more forms: the numbers after the last species are higher
#define FILES_BW            14285
#define FILES_B2W2          15065
#define B2W2_MORE_FORMS     33 // before the first form's sprite
#define B2W2_MORE_FILES     780 // before Arceus' palettes
#define LAST_SPECIES_SPRITE 649

// The canvas a sprite is put together on, in DS pixels, and where the ground point is on it
#define CANVAS_W   192
#define CANVAS_H   144
#define CANVAS_X   96
#define CANVAS_Y   120
#define CANVAS_RES 2 // canvas pixels per DS pixel, each way

// The back sprites are small in Gen 5, whose battle camera is close to the player's side
#define BACK_SCALE_NUM 3
#define BACK_SCALE_DEN 2
#define BACK_SINK      5 // DS pixels of the feet behind the text box

#define TEXTURE_ADDR 0x7FF00 // see SIM_SetOverrideTexture

typedef struct SpriteFiles {
    u8 *parts;
    u32 partsSize;
    u8 *cellAnim;
    u32 cellAnimSize;
    u8 *multiCell;
    u32 multiCellSize;
    u8 *multiCellAnim;
    u32 multiCellAnimSize;
    u8 *rects;
    u32 rectsSize;
} SpriteFiles;

typedef struct Slot {
    BOOL valid; // the sprite below is loaded
    const PokemonSpriteManager *monSpriteMan;
    u16 narcID;
    u16 character;
    BOOL back;
    SpriteFiles files;
    PokemonSpriteTemplate template;
    u32 startTime;
    int groundX; // of the ground point, from the centre of the original's 80x80 frame
    int groundY;
    u8 pixels[CANVAS_W * CANVAS_RES * CANVAS_H * CANVAS_RES]; // palette indices
    u8 rgba[CANVAS_W * CANVAS_RES * CANVAS_H * CANVAS_RES * 4];
    u8 copy[10 * 10 * TILE_SIZE_4BPP];
    float fit; // the size of a copy that stands in for the sprite: the tallest and widest are
               // made smaller to go in the 80x80 frame
} Slot;

typedef struct Affine {
    int index;
    float a, b, c, d; // x' = a x + b y + tx, y' = c x + d y + ty
    float tx, ty;
} Affine;

// A 2D copy of a sprite, in the video memory of the objects or of a background
typedef struct LiveCopy {
    u8 *dest; // NULL: free
    const void *owner;
    int slot;
    BOOL written;
} LiveCopy;

#define MAX_COPIES   16
#define MAX_MANAGERS 8

static Slot *sSlots[MAX_MON_SPRITES];
static LiveCopy sCopies[MAX_COPIES];
static PokemonSpriteManager *sManagers[MAX_MANAGERS];
static u32 sTime; // the same for a sprite and its copies

static FILE *sArchive;
static BOOL sArchiveTried;
static BOOL sReload; // the files were replaced
static BOOL sB2W2;
static u32 sFileCount;
static u8 *sFileTable; // start and end of each file
static u32 sFileData;

static u16 Read16(const u8 *p)
{
    return (u16)(p[0] | (p[1] << 8));
}

static s16 ReadS16(const u8 *p)
{
    return (s16)Read16(p);
}

static u32 Read32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

// --- The archive ----------------------------------------------------------------------------

BOOL Gen5Sprites_IsArchive(const u8 *header)
{
    const u32 count = Read32(header + 24);
    return memcmp(header, "NARC", 4) == 0 && memcmp(header + 16, "BTAF", 4) == 0 && (count == FILES_BW || count == FILES_B2W2);
}

void Gen5Sprites_Reload(void)
{
    sReload = TRUE;
}

static BOOL OpenArchive(void)
{
    if (sArchiveTried) {
        return sArchive != NULL;
    }
    sArchiveTried = TRUE;

    FILE *file = fopen(SIM_SettingsPath(ARCHIVE_FILE), "rb");
    if (file == NULL) {
        printf("Gen 5 sprites: no %s, the original sprites stay\n", ARCHIVE_FILE);
        return FALSE;
    }

    u8 header[28];
    if (fread(header, 1, sizeof(header), file) == sizeof(header) && Gen5Sprites_IsArchive(header)) {
        const u32 tableSize = Read32(header + 20);
        const u32 count = Read32(header + 24);
        u8 block[8];
        if (tableSize == 12 + count * 8) {
            u8 *table = malloc(count * 8);
            if (table != NULL && fread(table, 8, count, file) == count && fread(block, 1, 8, file) == 8) {
                sFileData = 16 + tableSize + Read32(block + 4) + 8;
                sFileTable = table;
                sFileCount = count;
                sB2W2 = count == FILES_B2W2;
                sArchive = file;
                printf("Gen 5 sprites: %u files\n", (unsigned)count);
                return TRUE;
            }
            free(table);
        }
    }
    printf("Gen 5 sprites: %s isn't the archive a/0/0/4 of a Gen 5 game\n", ARCHIVE_FILE);
    fclose(file);
    return FALSE;
}

// The compression of the DS's SDK ("LZ11")
u8 *Gen5Sprites_Decompress(const u8 *in, u32 inSize, u32 *outSize)
{
    u32 size = Read32(in) >> 8;
    if (size == 0 || size > 0x40000) {
        return NULL;
    }
    u8 *out = malloc(size);
    if (out == NULL) {
        return NULL;
    }
    u32 o = 0, i = 4;
    while (o < size) {
        if (i >= inSize) {
            break;
        }
        const u8 flags = in[i++];
        for (int bit = 7; bit >= 0 && o < size; bit--) {
            if ((flags & (1 << bit)) == 0) {
                if (i >= inSize) {
                    break;
                }
                out[o++] = in[i++];
                continue;
            }
            if (i + 4 > inSize + 2) {
                free(out);
                return NULL;
            }
            u32 length = in[i] >> 4;
            if (length == 0) {
                length = (((in[i] & 15) << 4) | (in[i + 1] >> 4)) + 0x11;
                i++;
            } else if (length == 1) {
                length = (((in[i] & 15) << 12) | (in[i + 1] << 4) | (in[i + 2] >> 4)) + 0x111;
                i += 2;
            } else {
                length++;
            }
            const u32 back = (((in[i] & 15) << 8) | in[i + 1]) + 1;
            i += 2;
            if (back > o) {
                free(out);
                return NULL;
            }
            for (; length > 0 && o < size; length--, o++) {
                out[o] = out[o - back];
            }
        }
    }
    if (o < size) {
        free(out);
        return NULL;
    }
    *outSize = size;
    return out;
}

static u8 *ReadFile(u32 index, BOOL maybeCompressed, u32 *outSize)
{
    *outSize = 0;
    if (index >= sFileCount) {
        return NULL;
    }
    const u32 start = Read32(sFileTable + index * 8);
    const u32 size = Read32(sFileTable + index * 8 + 4) - start;
    if (size == 0 || size > 0x40000) {
        return NULL;
    }
    // A few bytes more: the decompressor may look past the end of a broken file
    u8 *data = calloc(1, size + 8);
    if (data == NULL || fseek(sArchive, (long)(sFileData + start), SEEK_SET) != 0 || fread(data, 1, size, sArchive) != size) {
        free(data);
        return NULL;
    }
    if (maybeCompressed && data[0] == 0x11) {
        u8 *raw = Gen5Sprites_Decompress(data, size, outSize);
        free(data);
        return raw;
    }
    *outSize = size;
    return data;
}

// --- Which sprite ---------------------------------------------------------------------------

typedef struct SpriteID {
    int sprite; // -1: none
    BOOL back;
    BOOL female;
    int palette; // file
} SpriteID;

static int FormSprite(int base, int first, int form)
{
    return form == 0 ? base : first + form - 1;
}

// The Gen 5 sprite of a sprite template. See BuildPokemonSpriteTemplate for the numbers.
static SpriteID FindSpriteBW(const PokemonSpriteTemplate *spriteTemplate)
{
    SpriteID id = { -1, FALSE, FALSE, 0 };
    int character = spriteTemplate->character;
    int palette = spriteTemplate->palette;
    BOOL shiny = FALSE;

    if (spriteTemplate->spindaSpots != 0) {
        return id; // Spinda's spots are drawn onto the original
    }

    switch (spriteTemplate->narcID) {
    case NARC_INDEX_POKETOOL__POKEGRA__PL_POKEGRA:
    case NARC_INDEX_POKETOOL__POKEGRA__POKEGRA:
        if (character / 6 < 1 || character / 6 > SPECIES_ARCEUS || character % 6 > 3 || palette / 6 != character / 6) {
            return id;
        }
        id.sprite = character / 6;
        id.back = character % 6 < 2;
        id.female = (character % 2) == 0;
        shiny = palette % 6 == 5;
        break;

    case NARC_INDEX_POKETOOL__POKEGRA__OTHERPOKE:
        palette += 20; // Diamond and Pearl's: the same, with 20 files less before the palettes
        if (character >= 134) {
            return id;
        }
        // fallthrough
    case NARC_INDEX_POKETOOL__POKEGRA__PL_OTHERPOKE:
        id.back = (character % 2) == 0;
        if (character < 8) {
            id.sprite = FormSprite(SPECIES_DEOXYS, 682, character / 2);
            shiny = palette == 155;
        } else if (character < 64) {
            id.sprite = FormSprite(SPECIES_UNOWN, 652, (character - 8) / 2);
            shiny = palette == 157;
        } else if (character < 72) {
            id.back = character < 68;
            id.sprite = FormSprite(SPECIES_CASTFORM, 679, (character - 64) % 4);
            shiny = palette >= 162;
        } else if (character < 78) {
            id.sprite = FormSprite(SPECIES_BURMY, 685, (character - 72) / 2);
            shiny = palette & 1;
        } else if (character < 84) {
            id.sprite = FormSprite(SPECIES_WORMADAM, 687, (character - 78) / 2);
            shiny = palette & 1;
        } else if (character < 88) {
            id.back = character < 86;
            id.sprite = FormSprite(SPECIES_SHELLOS, 690, character % 2);
            shiny = palette & 1;
        } else if (character < 92) {
            id.back = character < 90;
            id.sprite = FormSprite(SPECIES_GASTRODON, 691, character % 2);
            shiny = palette & 1;
        } else if (character < 96) {
            id.back = character < 94;
            id.sprite = FormSprite(SPECIES_CHERRIM, 689, character % 2);
            shiny = palette >= 188;
        } else if (character < 132) {
            // Arceus: one sprite, a palette per type (Platinum also has a "???" type, 9)
            const int type = (character - 96) / 2;
            id.sprite = SPECIES_ARCEUS;
            shiny = palette & 1;
            if (type != 0 && type != 9) {
                id.palette = ARCEUS_PALETTES + (type - (type > 9 ? 2 : 1)) * 2 + (shiny ? 1 : 0);
                return id;
            }
        } else if (character < 134) {
            return id; // the eggs
        } else if (character < 138) {
            id.sprite = FormSprite(SPECIES_SHAYMIN, 698, (character - 134) / 2);
            shiny = palette & 1;
        } else if (character < 150) {
            id.sprite = FormSprite(SPECIES_ROTOM, 692, (character - 138) / 2);
            shiny = palette & 1;
        } else if (character < 154) {
            id.sprite = FormSprite(SPECIES_GIRATINA, 697, (character - 150) / 2);
            shiny = palette & 1;
        } else {
            return id;
        }
        break;

    default: // trainers, the substitute...
        return id;
    }

    id.palette = id.sprite * FILES_PER_SPRITE + (shiny ? FILE_PALETTE_SHINY : FILE_PALETTE);
    return id;
}

static SpriteID FindSprite(const PokemonSpriteTemplate *spriteTemplate)
{
    SpriteID id = FindSpriteBW(spriteTemplate);
    if (id.sprite >= 0 && OpenArchive() && sB2W2) {
        if (id.palette >= ARCEUS_PALETTES) {
            id.palette += B2W2_MORE_FILES;
        } else if (id.sprite > LAST_SPECIES_SPRITE) {
            id.palette += B2W2_MORE_FORMS * FILES_PER_SPRITE;
        }
        if (id.sprite > LAST_SPECIES_SPRITE) {
            id.sprite += B2W2_MORE_FORMS;
        }
    }
    return id;
}

// --- Loading --------------------------------------------------------------------------------

static void FreeFiles(SpriteFiles *files)
{
    free(files->parts);
    free(files->cellAnim);
    free(files->multiCell);
    free(files->multiCellAnim);
    free(files->rects);
    memset(files, 0, sizeof(*files));
}

static BOOL LoadFiles(SpriteFiles *files, const SpriteID *id)
{
    const u32 base = id->sprite * FILES_PER_SPRITE + (id->back ? FILE_BACK : 0);

    memset(files, 0, sizeof(*files));
    if (id->female) {
        files->parts = ReadFile(base + FILE_PARTS_FEMALE, TRUE, &files->partsSize);
    }
    if (files->parts == NULL) {
        files->parts = ReadFile(base + FILE_PARTS, TRUE, &files->partsSize);
    }
    files->cellAnim = ReadFile(base + FILE_CELL_ANIM, TRUE, &files->cellAnimSize);
    files->multiCell = ReadFile(base + FILE_MULTICELL, TRUE, &files->multiCellSize);
    files->multiCellAnim = ReadFile(base + FILE_MULTICELL_ANIM, TRUE, &files->multiCellAnimSize);
    // Never compressed: it starts with the number of cells, which may look like it is
    files->rects = ReadFile(base + FILE_CELL_RECTS, FALSE, &files->rectsSize);

    if (files->parts == NULL || files->cellAnim == NULL || files->multiCell == NULL || files->multiCellAnim == NULL
        || files->rects == NULL || files->partsSize < 0x30 + 128 * 8 || files->cellAnimSize < 0x30
        || files->multiCellSize < 0x30 || files->multiCellAnimSize < 0x30 || files->rectsSize < 12
        || Read16(files->parts + 0x1A) != 32) {
        FreeFiles(files);
        return FALSE;
    }
    return TRUE;
}

// The part of the original's first frame that has a picture, from the frame's top left corner
static void GetOriginalBounds(const PokemonSpriteTemplate *spriteTemplate, enum HeapID heapID, int *centerX, int *bottom)
{
    NNSG2dCharacterData *charData;
    void *ncgr = NARC_AllocAndReadWholeMemberByIndexPair(spriteTemplate->narcID, spriteTemplate->character, heapID);
    int left = MON_SPRITE_FRAME_WIDTH, right = 0, last = 0;

    *centerX = MON_SPRITE_FRAME_WIDTH / 2;
    *bottom = MON_SPRITE_FRAME_HEIGHT;
    if (ncgr == NULL) {
        return;
    }
    NNS_G2dGetUnpackedCharacterData(ncgr, &charData);
    u8 *raw = charData->pRawData;
    PokemonSprite_Decrypt(raw, spriteTemplate->narcID);

    for (int y = 0; y < MON_SPRITE_FRAME_HEIGHT; y++) {
        for (int x = 0; x < MON_SPRITE_FRAME_WIDTH; x++) {
            const u8 pair = raw[y * MON_SPRITE_FRAME_WIDTH + x / 2];
            if ((x & 1 ? pair >> 4 : pair & 15) != 0) {
                left = x < left ? x : left;
                right = x + 1 > right ? x + 1 : right;
                last = y + 1;
            }
        }
    }
    Heap_Free(ncgr);
    if (last > 0) {
        *centerX = (left + right) / 2;
        *bottom = last;
    }
}

// --- Putting it together --------------------------------------------------------------------

// Frame of sequence `sequence` of a NANR or NMAR file at `time`; its start time too
static BOOL ReadAnim(const u8 *file, u32 fileSize, int sequence, u32 time, Affine *out, u32 *frameStart)
{
    const u32 sequences = 0x18 + Read32(file + 0x1C);
    const u32 frames = 0x18 + Read32(file + 0x20);
    const u32 values = 0x18 + Read32(file + 0x24);

    if (sequence >= Read16(file + 0x18) || sequences + sequence * 16 + 16 > fileSize) {
        return FALSE;
    }
    const u8 *seq = file + sequences + sequence * 16;
    const u32 frameCount = Read16(seq);
    const u32 loopStart = Read16(seq + 2);
    const u32 type = Read16(seq + 4);
    const u32 playMode = Read32(seq + 8);
    const u32 firstFrame = frames + Read32(seq + 12);
    if (frameCount == 0 || firstFrame + frameCount * 8 > fileSize) {
        return FALSE;
    }

    u32 total = 0, beforeLoop = 0;
    for (u32 i = 0; i < frameCount; i++) {
        if (i == loopStart) {
            beforeLoop = total;
        }
        total += Read16(file + firstFrame + i * 8 + 4);
    }
    if (time >= total) {
        const BOOL loops = playMode == 2 || playMode == 4;
        time = loops && total > beforeLoop ? beforeLoop + (time - total) % (total - beforeLoop) : (total > 0 ? total - 1 : 0);
    }

    u32 frame = 0, start = 0;
    while (frame + 1 < frameCount && time >= start + Read16(file + firstFrame + frame * 8 + 4)) {
        start += Read16(file + firstFrame + frame * 8 + 4);
        frame++;
    }
    if (frameStart != NULL) {
        *frameStart = time - start;
    }

    const u32 at = values + Read32(file + firstFrame + frame * 8);
    if (at + 16 > fileSize + 8) {
        return FALSE;
    }
    const u8 *value = file + at;
    float angle = 0.0f, scaleX = 1.0f, scaleY = 1.0f;
    out->index = Read16(value);
    out->tx = 0.0f;
    out->ty = 0.0f;
    if (type == 1) {
        angle = Read16(value + 2) * (2.0f * 3.14159265f / 65536.0f);
        scaleX = (s32)Read32(value + 4) / 4096.0f;
        scaleY = (s32)Read32(value + 8) / 4096.0f;
        out->tx = ReadS16(value + 12);
        out->ty = ReadS16(value + 14);
    } else if (type == 2) {
        out->tx = ReadS16(value + 4);
        out->ty = ReadS16(value + 6);
    }
    const float cosine = angle == 0.0f ? 1.0f : cosf(angle);
    const float sine = angle == 0.0f ? 0.0f : sinf(angle);
    out->a = cosine * scaleX;
    out->b = -sine * scaleY;
    out->c = sine * scaleX;
    out->d = cosine * scaleY;
    return TRUE;
}

static int Clamp(int value, int low, int high)
{
    return value < low ? low : (value > high ? high : value);
}

// One rectangle of the parts picture, through `m`
static void DrawRect(Slot *slot, const Affine *m, float x0, float y0, int width, int height, int texX, int texY)
{
    const SpriteFiles *files = &slot->files;
    const int partsH = Read16(files->parts + 0x18) * 8;
    const float det = m->a * m->d - m->b * m->c;

    if (width <= 0 || height <= 0 || texX < 0 || texY < 0 || texX + width > 256 || texY + height > partsH
        || 0x30 + (u32)(texY + height) * 128 > files->partsSize || (det < 0.0001f && det > -0.0001f)) {
        return;
    }

    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    for (int i = 0; i < 4; i++) {
        const float x = x0 + (i & 1 ? width : 0), y = y0 + (i & 2 ? height : 0);
        const float cx = (m->a * x + m->b * y + m->tx + CANVAS_X) * CANVAS_RES;
        const float cy = (m->c * x + m->d * y + m->ty + CANVAS_Y) * CANVAS_RES;
        minX = cx < minX ? cx : minX;
        maxX = cx > maxX ? cx : maxX;
        minY = cy < minY ? cy : minY;
        maxY = cy > maxY ? cy : maxY;
    }
    const int left = Clamp((int)floorf(minX), 0, CANVAS_W * CANVAS_RES);
    const int right = Clamp((int)ceilf(maxX), 0, CANVAS_W * CANVAS_RES);
    const int top = Clamp((int)floorf(minY), 0, CANVAS_H * CANVAS_RES);
    const int bottom = Clamp((int)ceilf(maxY), 0, CANVAS_H * CANVAS_RES);

    // From canvas pixels back to the part's: steps in 16.16 fixed point
    const float stepUX = m->d / det / CANVAS_RES, stepVX = -m->c / det / CANVAS_RES;
    const s32 du = (s32)(stepUX * 65536.0f), dv = (s32)(stepVX * 65536.0f);
    const s32 maxU = width << 16, maxV = height << 16;
    const u8 *parts = files->parts + 0x30;

    for (int y = top; y < bottom; y++) {
        const float dx = (left + 0.5f) / CANVAS_RES - CANVAS_X - m->tx;
        const float dy = (y + 0.5f) / CANVAS_RES - CANVAS_Y - m->ty;
        s32 u = (s32)(((m->d * dx - m->b * dy) / det - x0) * 65536.0f);
        s32 v = (s32)(((-m->c * dx + m->a * dy) / det - y0) * 65536.0f);
        u8 *out = &slot->pixels[y * CANVAS_W * CANVAS_RES + left];

        for (int x = left; x < right; x++, out++, u += du, v += dv) {
            if (u >= 0 && u < maxU && v >= 0 && v < maxV) {
                const int px = texX + (u >> 16);
                const u8 pair = parts[(texY + (v >> 16)) * 128 + (px >> 1)];
                const u8 color = px & 1 ? pair >> 4 : pair & 15;
                if (color != 0) {
                    *out = color;
                }
            }
        }
    }
}

static void DrawPuppet(Slot *slot, u32 time)
{
    const SpriteFiles *files = &slot->files;
    const u8 *multi = files->multiCell;
    Affine whole;
    u32 sinceFrame;

    memset(slot->pixels, 0, sizeof(slot->pixels));
    if (!ReadAnim(files->multiCellAnim, files->multiCellAnimSize, 0, time, &whole, &sinceFrame)
        || whole.index >= Read16(multi + 0x18)) {
        return;
    }

    const u32 entry = 0x18 + Read32(multi + 0x1C) + whole.index * 8;
    if (entry + 8 > files->multiCellSize) {
        return;
    }
    const int nodeCount = Read16(multi + entry);
    const u32 nodes = 0x18 + Read32(multi + 0x20) + Read32(multi + entry + 4);
    if (nodes + nodeCount * 8 > files->multiCellSize) {
        return;
    }
    const u32 cellCount = Read32(files->rects);

    for (int i = nodeCount - 1; i >= 0; i--) { // the first one is on top
        const u8 *node = multi + nodes + i * 8;
        const u8 attributes = node[6];
        Affine part, m;
        if ((attributes & 0x20) == 0) {
            continue; // hidden
        }
        // Parts start over with each frame of the whole, or just go on
        const u32 partTime = (attributes & 15) == 0 ? sinceFrame : time;
        if (!ReadAnim(files->cellAnim, files->cellAnimSize, Read16(node), partTime, &part, NULL)
            || part.index >= (int)cellCount || 12 + (u32)part.index * 48 + 48 > files->rectsSize) {
            continue;
        }
        part.tx += ReadS16(node + 2);
        part.ty += ReadS16(node + 4);
        m.a = whole.a * part.a + whole.b * part.c;
        m.b = whole.a * part.b + whole.b * part.d;
        m.c = whole.c * part.a + whole.d * part.c;
        m.d = whole.c * part.b + whole.d * part.d;
        m.tx = whole.a * part.tx + whole.b * part.ty + whole.tx;
        m.ty = whole.c * part.tx + whole.d * part.ty + whole.ty;

        for (int j = 0; j < 2; j++) {
            const u8 *rect = files->rects + 12 + part.index * 48 + j * 24;
            const s32 width = (s32)Read32(rect + 8) >> 12, height = (s32)Read32(rect + 12) >> 12;
            if (width > 0) {
                DrawRect(slot, &m, (s32)Read32(rect) / 256.0f, -(s32)Read32(rect + 4) / 256.0f, width, height,
                    (s32)Read32(rect + 16) >> 12, (s32)Read32(rect + 20) >> 12);
            }
        }
    }
}

// Where the ground point goes so the first picture stands where the original does
static void PlaceSprite(Slot *slot, const PokemonSpriteTemplate *spriteTemplate, enum HeapID heapID)
{
    int centerX, bottom;
    int left = CANVAS_W * CANVAS_RES, right = 0, last = 0;

    GetOriginalBounds(spriteTemplate, heapID, &centerX, &bottom);
    DrawPuppet(slot, 0);
    for (int y = 0; y < CANVAS_H * CANVAS_RES; y++) {
        for (int x = 0; x < CANVAS_W * CANVAS_RES; x++) {
            if (slot->pixels[y * CANVAS_W * CANVAS_RES + x] != 0) {
                left = x < left ? x : left;
                right = x + 1 > right ? x + 1 : right;
                last = y + 1;
            }
        }
    }
    int offsetX = 0, offsetY = 0; // from the ground point to the picture's bottom centre
    if (last > 0) {
        offsetX = (left + right) / 2 / CANVAS_RES - CANVAS_X;
        offsetY = last / CANVAS_RES - CANVAS_Y;
    }
    if (slot->back) {
        offsetX = offsetX * BACK_SCALE_NUM / BACK_SCALE_DEN;
        offsetY = offsetY * BACK_SCALE_NUM / BACK_SCALE_DEN - BACK_SINK;
    }
    slot->groundX = centerX - MON_SPRITE_FRAME_WIDTH / 2 - offsetX;
    slot->groundY = bottom - MON_SPRITE_FRAME_HEIGHT / 2 - offsetY;
}

static Slot *LoadSlot(PokemonSpriteManager *monSpriteMan, int index)
{
    const PokemonSprite *monSprite = &monSpriteMan->sprites[index];
    Slot *slot = sSlots[index];

    if (slot != NULL && slot->valid && slot->monSpriteMan == monSpriteMan && slot->narcID == monSprite->template.narcID
        && slot->character == monSprite->template.character) {
        slot->template = monSprite->template;
        return slot;
    }

    const SpriteID id = FindSprite(&monSprite->template);
    if (id.sprite < 0 || !OpenArchive()) {
        return NULL;
    }
    if (slot == NULL) {
        slot = calloc(1, sizeof(Slot));
        if (slot == NULL) {
            return NULL;
        }
        sSlots[index] = slot;
    }
    slot->valid = FALSE;
    for (int i = 0; i < MAX_COPIES; i++) {
        if (sCopies[i].slot == index) {
            sCopies[i].dest = NULL; // of another Pokemon
        }
    }
    FreeFiles(&slot->files);
    if (!LoadFiles(&slot->files, &id)) {
        return NULL;
    }
    slot->valid = TRUE;
    slot->monSpriteMan = monSpriteMan;
    slot->narcID = monSprite->template.narcID;
    slot->character = monSprite->template.character;
    slot->template = monSprite->template;
    slot->back = id.back;
    slot->startTime = sTime;
    PlaceSprite(slot, &monSprite->template, monSpriteMan->heapID);
    return slot;
}

static u32 SlotTime(const Slot *slot)
{
    return sTime - slot->startTime;
}

void Gen5Sprites_LoadPalette(const PokemonSpriteTemplate *spriteTemplate, u16 *palette)
{
    const SpriteID id = FindSprite(spriteTemplate);
    u32 size;

    if (id.sprite < 0 || !OpenArchive()) {
        return;
    }
    u8 *file = ReadFile(id.palette, TRUE, &size);
    if (file != NULL && size >= 0x28 + 32 && memcmp(file + 16, "TTLP", 4) == 0) {
        for (int i = 0; i < 16; i++) {
            palette[i] = Read16(file + 0x28 + i * 2);
        }
    }
    free(file);
}

BOOL Gen5Sprites_Prepare(PokemonSpriteManager *monSpriteMan, int index, Gen5SpriteQuad *quad)
{
    const PokemonSpriteTransforms *transforms = &monSpriteMan->sprites[index].transforms;
    Slot *slot = LoadSlot(monSpriteMan, index);

    if (slot == NULL) {
        return FALSE;
    }
    DrawPuppet(slot, SlotTime(slot));

    const int scaleNum = slot->back ? BACK_SCALE_NUM : 1, scaleDen = slot->back ? BACK_SCALE_DEN : 1;
    quad->width = CANVAS_W * scaleNum / scaleDen;
    quad->height = CANVAS_H * scaleNum / scaleDen;
    quad->x = slot->groundX - CANVAS_X * scaleNum / scaleDen;
    quad->y = slot->groundY - CANVAS_Y * scaleNum / scaleDen;

    // The part that shows, in canvas pixels. An edge of the 80x80 frame is no edge here:
    // the sprite may reach over it.
    int left = 0, right = CANVAS_W * CANVAS_RES, top = 0, bottom = CANVAS_H * CANVAS_RES;
    if (transforms->partialDraw) {
        const int x0 = transforms->drawXOffset, x1 = x0 + transforms->drawWidth;
        const int y0 = transforms->drawYOffset, y1 = y0 + transforms->drawHeight;
        if (x0 > 0) {
            left = (x0 - MON_SPRITE_FRAME_WIDTH / 2 - quad->x) * CANVAS_RES * scaleDen / scaleNum;
        }
        if (x1 < MON_SPRITE_FRAME_WIDTH) {
            right = (x1 - MON_SPRITE_FRAME_WIDTH / 2 - quad->x) * CANVAS_RES * scaleDen / scaleNum;
        }
        if (y0 > 0) {
            top = (y0 - MON_SPRITE_FRAME_HEIGHT / 2 - quad->y) * CANVAS_RES * scaleDen / scaleNum;
        }
        if (y1 < MON_SPRITE_FRAME_HEIGHT) {
            bottom = (y1 - MON_SPRITE_FRAME_HEIGHT / 2 - quad->y) * CANVAS_RES * scaleDen / scaleNum;
        }
        if (transforms->drawWidth == 0 || transforms->drawHeight == 0) {
            bottom = top;
        }
    }
    left = Clamp(left, 0, CANVAS_W * CANVAS_RES);
    right = Clamp(right, 0, CANVAS_W * CANVAS_RES);
    top = Clamp(top, 0, CANVAS_H * CANVAS_RES);
    bottom = Clamp(bottom, 0, CANVAS_H * CANVAS_RES);

    if (transforms->flipH) {
        quad->x = -quad->x;
        quad->width = -quad->width;
    }
    if (transforms->flipV) {
        quad->y = -quad->y;
        quad->height = -quad->height;
    }

    // The palette the game has made of it (fades, flashes)
    const u16 *palette = &monSpriteMan->plttRawData[PALETTE_SIZE * index];
    u32 colors[16];
    colors[0] = 0;
    for (int i = 1; i < 16; i++) {
        const u32 r = palette[i] & 31, g = (palette[i] >> 5) & 31, b = (palette[i] >> 10) & 31;
        colors[i] = (r << 3 | r >> 2) | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2) << 16 | 0xFF000000u;
    }

    const int block = transforms->mosaicIntensity * 2 * CANVAS_RES;
    u32 *out = (u32 *)slot->rgba;
    memset(slot->rgba, 0, sizeof(slot->rgba));
    for (int y = top; y < bottom; y++) {
        const u8 *row = &slot->pixels[(block > 0 ? y - y % block : y) * CANVAS_W * CANVAS_RES];
        u32 *outRow = out + y * CANVAS_W * CANVAS_RES;
        for (int x = left; x < right; x++) {
            const u8 color = row[block > 0 ? x - x % block : x];
            if (color != 0) {
                outRow[x] = colors[color];
            }
        }
    }

    SIM_SetOverrideTexture(index, slot->rgba, CANVAS_W * CANVAS_RES, CANVAS_H * CANVAS_RES);
    G3_TexImageParam(GX_TEXFMT_DIRECT, GX_TEXGEN_TEXCOORD, GX_TEXSIZE_S256, GX_TEXSIZE_T256, GX_TEXREPEAT_NONE, GX_TEXFLIP_NONE, GX_TEXPLTTCOLOR0_TRNS, TEXTURE_ADDR + index * 8);
    return TRUE;
}

// --- 2D copies ------------------------------------------------------------------------------

#define MIN_FIT 0.87f
// How much smaller the puppet has to be for the frame
static float FitFrame(const Slot *slot)
{
    const int w = CANVAS_W * CANVAS_RES, h = CANVAS_H * CANVAS_RES;
    int left = w, right = -1, top = h;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (slot->pixels[y * w + x] != 0) {
                left = x < left ? x : left;
                right = x > right ? x : right;
                top = y < top ? y : top;
            }
        }
    }
    if (right < 0) {
        return 1.0f;
    }

    const float scale = (slot->back ? (float)BACK_SCALE_NUM / BACK_SCALE_DEN : 1.0f) / CANVAS_RES;
    // From the ground point: what there is and what the frame has room for
    const float sizes[3][2] = {
        { (CANVAS_Y * CANVAS_RES - top) * scale, MON_SPRITE_FRAME_HEIGHT / 2 + slot->groundY },
        { (CANVAS_X * CANVAS_RES - left) * scale, MON_SPRITE_FRAME_WIDTH / 2 + slot->groundX },
        { (right + 1 - CANVAS_X * CANVAS_RES) * scale, MON_SPRITE_FRAME_WIDTH / 2 - slot->groundX },
    };
    float fit = 1.0f;
    for (int i = 0; i < 3; i++) {
        if (sizes[i][1] > 0 && sizes[i][0] * fit > sizes[i][1]) {
            fit = sizes[i][1] / sizes[i][0];
        }
    }
    // (a raised arm may lose its tip: made much smaller, the switch to the copy would jump)
    return fit > MIN_FIT ? fit : MIN_FIT;
}

// The puppet as it stands in slot->pixels, as the tiles of a 2D copy. alone: the sprite itself is
// hidden, the copy stands in for it (else it lies over the sprite and has to have its size)
static void MakeTiles(Slot *slot, BOOL alone)
{
    float fit = 1.0f;
    if (alone) {
        fit = FitFrame(slot);
        // (the same through the animation, which may stretch it now and then)
        if (slot->fit > 0.0f && slot->fit < fit) {
            fit = slot->fit;
        }
        slot->fit = fit;
    }
    // The order of the tiles: see SUB_REGION_ORDER in character_sprite.c
    static const u8 sRegions[][4] = { { 0, 0, 8, 8 }, { 8, 0, 2, 4 }, { 8, 4, 2, 4 }, { 0, 8, 4, 2 }, { 4, 8, 4, 2 }, { 8, 8, 2, 2 } };
    const int scaleNum = slot->back ? BACK_SCALE_NUM : 1, scaleDen = slot->back ? BACK_SCALE_DEN : 1;
    u8 *out = slot->copy;

    memset(slot->copy, 0, sizeof(slot->copy));
    for (int region = 0; region < (int)NELEMS(sRegions); region++) {
        for (int tile = 0; tile < sRegions[region][2] * sRegions[region][3]; tile++) {
            const int tileX = sRegions[region][0] + tile % sRegions[region][2];
            const int tileY = sRegions[region][1] + tile / sRegions[region][2];
            for (int i = 0; i < 64; i++) {
                const int x = tileX * 8 + i % 8 - MON_SPRITE_FRAME_WIDTH / 2 - slot->groundX;
                const int y = tileY * 8 + i / 8 - MON_SPRITE_FRAME_HEIGHT / 2 - slot->groundY;
                // The middle of the pixel, on the canvas
                const int canvasX = CANVAS_X * CANVAS_RES + (int)floorf((x + 0.5f) / fit * CANVAS_RES * scaleDen / scaleNum);
                const int canvasY = CANVAS_Y * CANVAS_RES + (int)floorf((y + 0.5f) / fit * CANVAS_RES * scaleDen / scaleNum);
                if (canvasX >= 0 && canvasX < CANVAS_W * CANVAS_RES && canvasY >= 0 && canvasY < CANVAS_H * CANVAS_RES) {
                    out[i / 2] |= slot->pixels[canvasY * CANVAS_W * CANVAS_RES + canvasX] << (i % 2 * 4);
                }
            }
            out += TILE_SIZE_4BPP;
        }
    }
}

static void ReloadFiles(void)
{
    for (int i = 0; i < MAX_MANAGERS; i++) {
        if (sManagers[i] != NULL) {
            return; // in use: next time
        }
    }
    sReload = FALSE;
    if (sArchive != NULL) {
        fclose(sArchive);
        sArchive = NULL;
    }
    free(sFileTable);
    sFileTable = NULL;
    sFileCount = 0;
    sArchiveTried = FALSE;
    Gen5HealthBox_Reload();
}

void Gen5Sprites_AddManager(PokemonSpriteManager *monSpriteMan)
{
    if (sReload) {
        ReloadFiles();
    }
    for (int i = 0; i < MAX_MANAGERS; i++) {
        if (sManagers[i] == NULL || sManagers[i] == monSpriteMan) {
            sManagers[i] = monSpriteMan;
            return;
        }
    }
}

void Gen5Sprites_RemoveManager(const PokemonSpriteManager *monSpriteMan)
{
    for (int i = 0; i < MAX_MANAGERS; i++) {
        if (sManagers[i] == monSpriteMan) {
            sManagers[i] = NULL;
        }
    }
    for (int i = 0; i < MAX_MON_SPRITES; i++) {
        if (sSlots[i] != NULL && sSlots[i]->monSpriteMan == monSpriteMan) {
            sSlots[i]->valid = FALSE;
            for (int j = 0; j < MAX_COPIES; j++) {
                if (sCopies[j].slot == i) {
                    sCopies[j].dest = NULL;
                }
            }
        }
    }
}

u8 *Gen5Sprites_MakeCopy(const void *owner, const PokemonSprite *monSprite, u8 *dest)
{
    Slot *slot = NULL;
    int index = 0;

    for (int i = 0; i < MAX_MANAGERS && monSprite != NULL && slot == NULL; i++) {
        for (int j = 0; j < MAX_MON_SPRITES && sManagers[i] != NULL; j++) {
            if (monSprite == &sManagers[i]->sprites[j]) {
                index = j;
                slot = monSprite->active ? LoadSlot(sManagers[i], j) : NULL;
                break;
            }
        }
    }
    if (slot == NULL) {
        return NULL;
    }
    DrawPuppet(slot, SlotTime(slot));
    slot->fit = 0.0f;
    MakeTiles(slot, monSprite->transforms.hide);

    LiveCopy *copy = NULL;
    for (int i = 0; i < MAX_COPIES; i++) {
        if (sCopies[i].dest == dest) {
            copy = &sCopies[i];
            break;
        }
        if (sCopies[i].dest == NULL && copy == NULL) {
            copy = &sCopies[i];
        }
    }
    if (copy != NULL) {
        copy->dest = dest;
        copy->owner = owner;
        copy->slot = index;
        copy->written = FALSE;
    }
    return slot->copy;
}

void Gen5Sprites_UpdateCopies(const PokemonSpriteManager *monSpriteMan)
{
    BOOL drawn[MAX_MON_SPRITES] = { FALSE };

    sTime = OS_GetVBlankCount();
    for (int i = 0; i < MAX_COPIES; i++) {
        LiveCopy *copy = &sCopies[i];
        if (copy->dest == NULL || sSlots[copy->slot]->monSpriteMan != monSpriteMan) {
            continue;
        }
        const Slot *slot = sSlots[copy->slot];
        const PokemonSprite *monSprite = &monSpriteMan->sprites[copy->slot];
        // Gone too: the copies of a Pokemon that has changed, and where the game has since put
        // something else
        if (!slot->valid || !monSprite->active || slot->narcID != monSprite->template.narcID
            || slot->character != monSprite->template.character
            || (copy->written && memcmp(copy->dest, slot->copy, sizeof(slot->copy)) != 0)) {
            copy->dest = NULL;
        }
    }
    for (int i = 0; i < MAX_COPIES; i++) {
        LiveCopy *copy = &sCopies[i];
        if (copy->dest == NULL || sSlots[copy->slot]->monSpriteMan != monSpriteMan) {
            continue;
        }
        Slot *slot = sSlots[copy->slot];
        const PokemonSprite *monSprite = &monSpriteMan->sprites[copy->slot];
        if (!drawn[copy->slot]) {
            DrawPuppet(slot, SlotTime(slot));
            MakeTiles(slot, monSprite->transforms.hide);
            drawn[copy->slot] = TRUE;
        }
        memcpy(copy->dest, slot->copy, sizeof(slot->copy));
        copy->written = TRUE;
    }
}

void Gen5Sprites_EndCopies(const void *owner)
{
    for (int i = 0; i < MAX_COPIES; i++) {
        if (sCopies[i].owner == owner) {
            sCopies[i].dest = NULL;
        }
    }
}

void Gen5Sprites_EndCopy(const u8 *dest)
{
    for (int i = 0; i < MAX_COPIES; i++) {
        if (sCopies[i].dest == dest) {
            sCopies[i].dest = NULL;
        }
    }
}

void Gen5Sprites_ReplaceCopyPalette(int narcID, int member, u16 *palette)
{
    for (int i = 0; i < MAX_COPIES; i++) {
        const Slot *slot = sCopies[i].dest != NULL ? sSlots[sCopies[i].slot] : NULL;
        if (slot != NULL && slot->valid && slot->template.narcID == narcID && slot->template.palette == member) {
            Gen5Sprites_LoadPalette(&slot->template, palette);
            return;
        }
    }
}
