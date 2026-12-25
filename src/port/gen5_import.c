// The sprites and HP boxes of the player's own Gen 5 ROM. See include/port/gen5_import.h
#include "port/gen5_import.h"

#include <nitro.h>
#include <SDL2/SDL.h>
#include <simulator/sim_carts.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef SDK_BUILD_ANDROID
#include <simulator/sim.h>
#include <simulator/sim_android.h>
#endif

#include "port/gen5_healthbox.h"
#include "port/gen5_sprites.h"

#define SPRITES_FILE "gen5-sprites.narc"
#define BOXES_FILE   "gen5-healthbox.bin"

#define TEXT(de, en) (Gen5Import_SpeaksGerman() ? (de) : (en))

typedef struct Blob {
    u8 *data;
    u32 size;
} Blob;

static u32 Read16(const u8 *p)
{
    return p[0] | (p[1] << 8);
}

static u32 Read32(const u8 *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((u32)p[3] << 24);
}

static BOOL Has(const Blob *blob, u32 offset, u32 size)
{
    return blob->data != NULL && offset <= blob->size && size <= blob->size - offset;
}

static void FreeBlob(Blob *blob)
{
    free(blob->data);
    blob->data = NULL;
    blob->size = 0;
}

// --- The ROM --------------------------------------------------------------------------------

static BOOL ReadAt(FILE *rom, u32 offset, void *out, u32 size)
{
    return fseeko(rom, (off_t)offset, SEEK_SET) == 0 && fread(out, 1, size, rom) == size;
}

static BOOL ReadBlob(FILE *rom, u32 offset, u32 size, u32 maxSize, Blob *out)
{
    out->data = NULL;
    out->size = 0;
    if (size == 0 || size > maxSize) {
        return FALSE;
    }
    // A few bytes more: the decompressor may look past the end of a broken file
    out->data = calloc(1, size + 8);
    if (out->data == NULL || !ReadAt(rom, offset, out->data, size)) {
        FreeBlob(out);
        return FALSE;
    }
    out->size = size;
    return TRUE;
}

// The number of the file "a/0/x/y" (path: "a", "0", "x", "y"), or -1
static int FindFile(const Blob *names, const char *const path[4])
{
    u32 directory = 0;
    for (int depth = 0; depth < 4; depth++) {
        if (!Has(names, directory * 8, 8)) {
            return -1;
        }
        u32 at = Read32(names->data + directory * 8);
        u32 file = Read16(names->data + directory * 8 + 4);
        const u32 length = (u32)strlen(path[depth]);
        BOOL found = FALSE;
        while (Has(names, at, 1) && names->data[at] != 0) {
            const u32 size = names->data[at] & 0x7F;
            const BOOL isDirectory = (names->data[at] & 0x80) != 0;
            if (!Has(names, at + 1, size + 2)) {
                return -1;
            }
            const BOOL same = size == length && memcmp(names->data + at + 1, path[depth], size) == 0;
            at += 1 + size;
            if (isDirectory) {
                if (same && depth < 3) {
                    directory = Read16(names->data + at) & 0xFFF;
                    found = TRUE;
                    break;
                }
                at += 2;
            } else {
                if (same && depth == 3) {
                    return (int)file;
                }
                file++;
            }
        }
        if (!found) {
            return -1;
        }
    }
    return -1;
}

static BOOL LocateFile(FILE *rom, const char *const path[4], u32 *offset, u32 *size)
{
    u8 header[16];
    u8 row[8];
    Blob names;
    if (!ReadAt(rom, 0x40, header, sizeof(header)) || !ReadBlob(rom, Read32(header), Read32(header + 4), 0x400000, &names)) {
        return FALSE;
    }
    const int file = FindFile(&names, path);
    FreeBlob(&names);
    if (file < 0 || (u32)file * 8 + 8 > Read32(header + 12) || !ReadAt(rom, Read32(header + 8) + file * 8, row, 8)) {
        return FALSE;
    }
    *offset = Read32(row);
    *size = Read32(row + 4) - *offset;
    return Read32(row + 4) > *offset;
}

// A member of an archive, decompressed
static BOOL ReadMember(const Blob *narc, u32 index, Blob *out)
{
    out->data = NULL;
    out->size = 0;
    if (!Has(narc, 0, 28) || memcmp(narc->data, "NARC", 4) != 0 || index >= Read32(narc->data + 24)) {
        return FALSE;
    }
    const u32 names = 16 + Read32(narc->data + 20);
    if (!Has(narc, 28 + index * 8, 8) || !Has(narc, names, 8)) {
        return FALSE;
    }
    const u32 start = Read32(narc->data + 28 + index * 8);
    const u32 end = Read32(narc->data + 28 + index * 8 + 4);
    const u32 at = names + Read32(narc->data + names + 4) + 8 + start;
    if (end <= start || !Has(narc, at, end - start)) {
        return FALSE;
    }
    const u32 size = end - start;
    u8 *data = calloc(1, size + 8);
    if (data == NULL) {
        return FALSE;
    }
    memcpy(data, narc->data + at, size);
    if (data[0] == 0x11 && size > 4 && Read32(data) >> 8 != 0) {
        out->data = Gen5Sprites_Decompress(data, size, &out->size);
        free(data);
        return out->data != NULL;
    }
    out->data = data;
    out->size = size;
    return TRUE;
}

// --- The HP boxes ---------------------------------------------------------------------------

enum {
    ART_BOX_W = 128,
    ART_BOX_H = 32,
    ART_GLYPH_W = 11,
    ART_GLYPH_H = 13,
    ART_COLOR_BLACK = 2,
};

// In a/0/1/1 of Black 2 and White 2
enum {
    MEMBER_PALETTE = 430,
    MEMBER_ICONS = 434,
    MEMBER_SLASH = 456,
    MEMBER_COUNT = 572,
};

// A block of a Nitro file, by its name as it's stored. 0: none
static u32 FindBlock(const Blob *file, const char *name)
{
    u32 at = 16;
    while (Has(file, at, 8)) {
        if (memcmp(file->data + at, name, 4) == 0) {
            return at;
        }
        const u32 size = Read32(file->data + at + 4);
        if (size < 8) {
            break;
        }
        at += size;
    }
    return 0;
}

static const u8 *FindTiles(const Blob *file, u32 *size)
{
    const u32 at = FindBlock(file, "RAHC");
    if (at == 0 || !Has(file, at, 32)) {
        return NULL;
    }
    *size = Read32(file->data + at + 24);
    const u32 start = at + 8 + Read32(file->data + at + 28);
    return Has(file, start, *size) ? file->data + start : NULL;
}

static BOOL ReadPalette(const Blob *file, u16 palette[16])
{
    const u32 at = FindBlock(file, "TTLP");
    if (at == 0 || !Has(file, at, 24)) {
        return FALSE;
    }
    const u32 start = at + 8 + Read32(file->data + at + 20);
    if (!Has(file, start, 32)) {
        return FALSE;
    }
    for (int i = 0; i < 16; i++) {
        palette[i] = (u16)Read16(file->data + start + i * 2);
    }
    return TRUE;
}

static u8 TilePixel(const u8 *tiles, u32 tile, int x, int y)
{
    return tiles[tile * 32 + y * 4 + x / 2] >> (4 * (x & 1)) & 15;
}

// Two colors of the originals are free for the violet of "poisoned"
static u8 BoxColor(u8 color)
{
    return color == 14 ? 13 : color == 4 ? ART_COLOR_BLACK
                                         : color;
}

static BOOL WriteTiles(FILE *out, const Blob *file, u32 first, u32 count)
{
    u32 size = 0;
    const u8 *tiles = FindTiles(file, &size);
    if (tiles == NULL || (first + count) * 32 > size) {
        return FALSE;
    }
    for (u32 tile = first; tile < first + count; tile++) {
        for (int i = 0; i < 64; i++) {
            fputc(BoxColor(TilePixel(tiles, tile, i % 8, i / 8)), out);
        }
    }
    return TRUE;
}

// The first cell of a sprite: its left 128 pixels
static BOOL WriteBox(FILE *out, const Blob *charFile, const Blob *cellFile)
{
    static const u8 sSizes[3][4][2] = {
        { { 8, 8 }, { 16, 16 }, { 32, 32 }, { 64, 64 } },
        { { 16, 8 }, { 32, 8 }, { 32, 16 }, { 64, 32 } },
        { { 8, 16 }, { 8, 32 }, { 16, 32 }, { 32, 64 } },
    };
    u8 picture[ART_BOX_H][ART_BOX_W];
    u32 size = 0;
    const u8 *tiles = FindTiles(charFile, &size);
    const u32 at = FindBlock(cellFile, "KBEC");
    if (tiles == NULL || at == 0 || !Has(cellFile, at, 24)) {
        return FALSE;
    }
    const u8 *data = cellFile->data;
    const u32 cells = Read16(data + at + 8);
    const u32 cellSize = Read16(data + at + 10) & 1 ? 16 : 8;
    const u32 mapping = Read32(data + at + 16);
    const u32 unit = mapping < 5 ? 1u << mapping : 1;
    const u32 cell = at + 8 + Read32(data + at + 12);
    if (cells == 0 || !Has(cellFile, cell, cells * cellSize)) {
        return FALSE;
    }
    const u32 count = Read16(data + cell);
    const u32 objects = cell + cells * cellSize + Read32(data + cell + 4);
    if (count == 0 || !Has(cellFile, objects, count * 6)) {
        return FALSE;
    }

    memset(picture, 0, sizeof(picture));
    int left = 512, top = 256;
    for (int i = (int)count - 1; i >= 0; i--) {
        const u32 a0 = Read16(data + objects + i * 6), a1 = Read16(data + objects + i * 6 + 2), a2 = Read16(data + objects + i * 6 + 4);
        if (a0 >> 14 > 2) {
            return FALSE;
        }
        const int width = sSizes[a0 >> 14][a1 >> 14][0], height = sSizes[a0 >> 14][a1 >> 14][1];
        const int y0 = (int)(a0 & 255) - ((a0 & 255) > 127 ? 256 : 0), x0 = (int)(a1 & 511) - ((a1 & 511) > 255 ? 512 : 0);
        left = x0 < left ? x0 : left;
        top = y0 < top ? y0 : top;
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                const u32 tile = (a2 & 1023) * unit + y / 8 * (width / 8) + x / 8;
                if ((tile + 1) * 32 > size) {
                    return FALSE;
                }
                const u8 color = TilePixel(tiles, tile, x % 8, y % 8);
                const int toX = x0 + 64 + (a1 & 0x1000 ? width - 1 - x : x), toY = y0 + 16 + (a1 & 0x2000 ? height - 1 - y : y);
                if (color != 0 && toX >= 0 && toX < ART_BOX_W && toY >= 0 && toY < ART_BOX_H) {
                    picture[toY][toX] = BoxColor(color);
                }
            }
        }
    }
    if (left != -64 || top != -16) {
        return FALSE; // not the boxes
    }
    return fwrite(picture, 1, sizeof(picture), out) == sizeof(picture);
}

// The words PAR, FRZ, SLP, PSN and BRN: 20x6 pixels in four tiles, recolored for the palette
static BOOL WriteStatuses(FILE *out, const Blob *file)
{
    static const u8 sColors[5][4][2] = {
        { { 9, 10 }, { 8, 9 }, { 15, 1 } },
        { { 6, 12 }, { 5, 11 }, { 15, 1 } },
        { { 3, 15 }, { 2, 15 }, { 15, 1 } },
        { { 13, 14 }, { 14, 4 }, { 15, 1 } },
        { { 12, 8 }, { 11, 7 }, { 15, 1 } },
    };
    u32 size = 0;
    const u8 *tiles = FindTiles(file, &size);
    if (tiles == NULL || size < 24 * 32) {
        return FALSE;
    }
    for (int status = 0; status < 5; status++) {
        for (int y = 0; y < 6; y++) {
            for (int x = 1; x < 21; x++) {
                u8 color = TilePixel(tiles, (status + 1) * 4 + x / 8, x % 8, y);
                for (int i = 0; i < 3; i++) {
                    if (color == sColors[status][i][0]) {
                        color = sColors[status][i][1];
                        break;
                    }
                }
                fputc(color, out);
            }
        }
    }
    return TRUE;
}

// The font's glyph of a character. -1: none
static int FindGlyph(const Blob *font, u32 firstMap, u32 code)
{
    int glyph = -1;
    u32 at = firstMap;
    for (int maps = 0; maps < 256 && at != 0 && Has(font, at, 12); maps++) {
        const u32 begin = Read16(font->data + at), end = Read16(font->data + at + 2), type = Read16(font->data + at + 4);
        const u32 table = at + 12;
        u32 found = 0xFFFF;
        if (type == 0 && code >= begin && code <= end && Has(font, table, 2)) {
            found = Read16(font->data + table) + code - begin;
        } else if (type == 1 && code >= begin && code <= end && Has(font, table + (code - begin) * 2, 2)) {
            found = Read16(font->data + table + (code - begin) * 2);
        } else if (type == 2 && Has(font, table, 2)) {
            const u32 count = Read16(font->data + table);
            for (u32 i = 0; i < count && Has(font, table + 2 + i * 4, 4); i++) {
                if (Read16(font->data + table + 2 + i * 4) == code) {
                    found = Read16(font->data + table + 4 + i * 4);
                }
            }
        }
        if (found != 0xFFFF) {
            glyph = (int)found;
        }
        at = Read32(font->data + at + 8);
    }
    return glyph;
}

static BOOL WantedCharacter(u32 code)
{
    switch (code) {
    case 0x2642:
    case 0x2640:
    case 0x2019:
    case 0x2018:
    case 0x201C:
    case 0x201D:
    case 0x2026:
    case 0x2013:
        return TRUE;
    }
    return code <= 0x7FF;
}

// Counts the characters, and writes them when there's a file to
static int WriteGlyphs(FILE *out, const Blob *font)
{
    const u32 info = FindBlock(font, "FNIF");
    if (info == 0 || !Has(font, info + 8, 20)) {
        return -1;
    }
    const u32 glyphs = Read32(font->data + info + 16), firstMap = Read32(font->data + info + 24);
    if (!Has(font, glyphs, 8)) {
        return -1;
    }
    const u32 width = font->data[glyphs], height = font->data[glyphs + 1];
    const u32 size = Read16(font->data + glyphs + 2), bits = font->data[glyphs + 6];
    const u32 pictureSize = (width * height * bits + 7) / 8;
    if (width == 0 || width > 32 || height != ART_GLYPH_H || bits == 0 || bits > 4 || size < pictureSize + 3) {
        return -1;
    }
    int count = 0;
    for (u32 code = 0; code <= 0x2642; code++) {
        const int glyph = WantedCharacter(code) ? FindGlyph(font, firstMap, code) : -1;
        if (glyph < 0) {
            continue;
        }
        const u32 at = glyphs + 8 + glyph * size;
        if (!Has(font, at, size)) {
            return -1;
        }
        const int left = (s8)font->data[at], drawn = font->data[at + 1], advance = font->data[at + 2];
        if (left < 0 || left > 4 || left + drawn > ART_GLYPH_W || advance > 12) {
            return -1;
        }
        count++;
        if (out == NULL) {
            continue;
        }
        const u8 *picture = font->data + at + size - pictureSize;
        u8 row[4 + ART_GLYPH_W * ART_GLYPH_H + 1] = { (u8)code, (u8)(code >> 8), (u8)advance };
        for (u32 y = 0; y < height; y++) {
            for (int x = 0; x < drawn && x < (int)width; x++) {
                u8 color = 0;
                for (u32 bit = (y * width + x) * bits, i = 0; i < bits; i++, bit++) {
                    color = color << 1 | (picture[bit / 8] >> (7 - bit % 8) & 1);
                }
                row[4 + y * ART_GLYPH_W + left + x] = color;
            }
        }
        fwrite(row, 1, sizeof(row), out);
    }
    return count;
}

static BOOL WriteBoxes(FILE *out, const Blob *battle, const Blob *common, const Blob *fonts)
{
    static const u16 sBoxes[4] = { 435, 438, 441, 444 }; // each followed by its cells
    Blob palette = { 0 }, statusPalette = { 0 }, statuses = { 0 }, icons = { 0 }, slash = { 0 }, font = { 0 };
    u16 colors[16], statusColors[16];

    BOOL ok = Read32(battle->data + 24) == MEMBER_COUNT && ReadMember(battle, MEMBER_PALETTE, &palette) && ReadMember(common, 11, &statusPalette)
        && ReadMember(common, 12, &statuses) && ReadMember(battle, MEMBER_ICONS, &icons) && ReadMember(battle, MEMBER_SLASH, &slash)
        && ReadMember(fonts, 2, &font) && ReadPalette(&palette, colors) && ReadPalette(&statusPalette, statusColors);
    const int glyphs = ok ? WriteGlyphs(NULL, &font) : -1;
    ok = ok && glyphs > 0;
    if (ok) {
        colors[4] = statusColors[14];
        colors[14] = statusColors[13];
        const u8 head[8] = { 'G', '5', 'H', 'B', 1, 0, (u8)glyphs, (u8)(glyphs >> 8) };
        fwrite(head, 1, sizeof(head), out);
        for (int i = 0; i < 16; i++) {
            fputc(colors[i] & 255, out);
            fputc(colors[i] >> 8, out);
        }
    }
    for (int i = 0; ok && i < 4; i++) {
        Blob characters = { 0 }, cells = { 0 };
        ok = ReadMember(battle, sBoxes[i], &characters) && ReadMember(battle, sBoxes[i] + 1, &cells) && WriteBox(out, &characters, &cells);
        FreeBlob(&characters);
        FreeBlob(&cells);
    }
    // The digits, the slash, male, female, the ball of a caught species
    ok = ok && WriteTiles(out, &icons, 41, 10) && WriteTiles(out, &slash, 3, 1) && WriteTiles(out, &icons, 28, 4)
        && WriteTiles(out, &icons, 27, 1) && WriteStatuses(out, &statuses) && WriteGlyphs(out, &font) == glyphs;

    FreeBlob(&palette);
    FreeBlob(&statusPalette);
    FreeBlob(&statuses);
    FreeBlob(&icons);
    FreeBlob(&slash);
    FreeBlob(&font);
    return ok;
}

// --- Importing ------------------------------------------------------------------------------

static void OutputPath(char *out, u32 size, const char *name, const char *suffix)
{
    snprintf(out, size, "%s%s", SIM_SettingsPath(name), suffix);
}

// Replaces a file once its new content is complete
static BOOL FinishFile(FILE *file, const char *name, BOOL ok)
{
    char path[1024], temporary[1024];
    OutputPath(path, sizeof(path), name, "");
    OutputPath(temporary, sizeof(temporary), name, ".tmp");
    ok = !ferror(file) && ok;
    ok = fclose(file) == 0 && ok;
    if (ok) {
        remove(path);
        ok = rename(temporary, path) == 0;
    }
    if (!ok) {
        remove(temporary);
    }
    return ok;
}

static FILE *StartFile(const char *name)
{
    char temporary[1024];
    OutputPath(temporary, sizeof(temporary), name, ".tmp");
    return fopen(temporary, "wb");
}

static BOOL ImportSprites(FILE *rom)
{
    static const char *const sPath[4] = { "a", "0", "0", "4" };
    u8 header[28];
    u32 offset, size;
    if (!LocateFile(rom, sPath, &offset, &size) || !ReadAt(rom, offset, header, sizeof(header)) || !Gen5Sprites_IsArchive(header)) {
        return FALSE;
    }
    FILE *out = StartFile(SPRITES_FILE);
    if (out == NULL) {
        return FALSE;
    }
    const u32 chunk = 0x40000;
    u8 *buffer = malloc(chunk);
    BOOL ok = buffer != NULL && fseeko(rom, (off_t)offset, SEEK_SET) == 0;
    while (ok && size > 0) {
        const u32 part = size < chunk ? size : chunk;
        ok = fread(buffer, 1, part, rom) == part && fwrite(buffer, 1, part, out) == part;
        size -= part;
    }
    free(buffer);
    return FinishFile(out, SPRITES_FILE, ok);
}

static BOOL ImportHealthBoxes(FILE *rom)
{
    static const char *const sPaths[3][4] = { { "a", "0", "1", "1" }, { "a", "0", "8", "2" }, { "a", "0", "2", "3" } };
    Blob archives[3] = { { 0 } };
    BOOL ok = TRUE;
    for (int i = 0; ok && i < 3; i++) {
        u32 offset, size;
        ok = LocateFile(rom, sPaths[i], &offset, &size) && ReadBlob(rom, offset, size, 0x2000000, &archives[i]) && size >= 28;
    }
    if (ok) {
        FILE *out = StartFile(BOXES_FILE);
        ok = out != NULL && FinishFile(out, BOXES_FILE, WriteBoxes(out, &archives[0], &archives[1], &archives[2]));
    }
    for (int i = 0; i < 3; i++) {
        FreeBlob(&archives[i]);
    }
    return ok;
}

static BOOL Exists(const char *name)
{
    FILE *file = fopen(SIM_SettingsPath(name), "rb");
    if (file != NULL) {
        fclose(file);
    }
    return file != NULL;
}

BOOL Gen5Import_HasSprites(void)
{
    return Exists(SPRITES_FILE);
}

BOOL Gen5Import_HasHealthBoxes(void)
{
    return Exists(BOXES_FILE);
}

BOOL Gen5Import_SpeaksGerman(void)
{
    static int sGerman = -1;
    if (sGerman < 0) {
        SDL_Locale *locales = SDL_GetPreferredLocales();
        sGerman = locales != NULL && locales[0].language != NULL && strcmp(locales[0].language, "de") == 0;
        SDL_free(locales);
    }
    return sGerman;
}

BOOL Gen5Import_FromRom(const char *romPath, char *message, u32 messageSize)
{
    char code[5] = { 0 };
    FILE *rom = fopen(romPath, "rb");
    const BOOL read = rom != NULL && ReadAt(rom, 0x0C, code, 4);
    const BOOL first = read && (memcmp(code, "IRB", 3) == 0 || memcmp(code, "IRA", 3) == 0);
    const BOOL second = read && (memcmp(code, "IRE", 3) == 0 || memcmp(code, "IRD", 3) == 0);

    if (!first && !second) {
        snprintf(message, messageSize, "%s",
            TEXT("Das ist keine ROM von Pok\u00e9mon Schwarz, Wei\u00df, Schwarz 2 oder Wei\u00df 2.",
                "This isn't a ROM of Pok\u00e9mon Black, White, Black 2 or White 2."));
        if (rom != NULL) {
            fclose(rom);
        }
        return FALSE;
    }

    // (Black's and White's sprites stay when the second games' are added for the HP boxes)
    const BOOL sprites = second && Gen5Import_HasSprites() ? TRUE : ImportSprites(rom);
    const BOOL boxes = second && ImportHealthBoxes(rom);
    fclose(rom);
    printf("Gen 5 import from %s: sprites %d, HP boxes %d\n", code, sprites, boxes);
    Gen5Sprites_Reload();

    if (sprites && (boxes || first)) {
        snprintf(message, messageSize, "%s",
            boxes ? TEXT("Fertig: bewegte Sprites und KP-K\u00e4sten sind eingerichtet.", "Done: the moving sprites and the HP boxes are in.")
                  : TEXT("Fertig: die bewegten Sprites sind eingerichtet.", "Done: the moving sprites are in."));
        return TRUE;
    }
    snprintf(message, messageSize, "%s",
        sprites ? TEXT("Die Sprites sind eingerichtet, die KP-K\u00e4sten konnten aus dieser ROM aber nicht gelesen werden.",
                      "The sprites are in, but the HP boxes couldn't be read from this ROM.")
            : boxes ? TEXT("Die KP-K\u00e4sten sind eingerichtet, die Sprites konnten aus dieser ROM aber nicht gelesen werden.",
                          "The HP boxes are in, but the sprites couldn't be read from this ROM.")
                    : TEXT("Die Bilder konnten aus dieser ROM nicht gelesen werden.", "The pictures couldn't be read from this ROM."));
    return FALSE;
}

void Gen5Import_Remove(void)
{
    remove(SIM_SettingsPath(SPRITES_FILE));
    remove(SIM_SettingsPath(BOXES_FILE));
    Gen5Sprites_Reload();
}

#ifdef SDK_BUILD_ANDROID
static BOOL Ask(const char *text)
{
    const SDL_MessageBoxButtonData buttons[] = {
        { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, TEXT("Sp\u00e4ter", "Later") },
        { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, TEXT("ROM ausw\u00e4hlen", "Choose a ROM") },
    };
    const SDL_MessageBoxData box = {
        SDL_MESSAGEBOX_INFORMATION, NULL, TEXT("Schwarz/Wei\u00df-Optik (optional)", "Black/White look (optional)"), text, 2, buttons, NULL
    };
    int pressed = 0;
    return SDL_ShowMessageBox(&box, &pressed) == 0 && pressed == 1;
}

void Gen5Import_AskAtFirstStart(void)
{
    char text[600];
    if (Gen5Import_HasSprites() && Gen5Import_HasHealthBoxes()) {
        return;
    }
    snprintf(text, sizeof(text), "%s",
        TEXT("M\u00f6chtest du bewegte Pok\u00e9mon und neue KP-K\u00e4sten im Kampf? Sie kommen aus deiner eigenen ROM:\n\n"
             "Schwarz 2 oder Wei\u00df 2: beides\nSchwarz oder Wei\u00df: nur die bewegten Pok\u00e9mon\n\n"
             "Das geht auch sp\u00e4ter in den Einstellungen unter \"Extras\".",
            "Would you like moving Pok\u00e9mon and new HP boxes in battle? They come from your own ROM:\n\n"
            "Black 2 or White 2: both\nBlack or White: the moving Pok\u00e9mon only\n\n"
            "You can also do this later in the settings, under \"Extras\"."));
    while (Ask(text)) {
        char path[1024] = { 0 }, message[300];
        int result;
        SIM_Android_RequestRomImport();
        while ((result = SIM_Android_PollRomImport(path, sizeof(path))) == 0) {
            SIM_Render(NULL); // keeps the window alive while the picker is up
        }
        if (result < 0) {
            continue;
        }
        const BOOL ok = Gen5Import_FromRom(path, message, sizeof(message));
        remove(path);
        if (ok && Gen5Import_HasHealthBoxes()) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Extras", message, NULL);
            return;
        }
        snprintf(text, sizeof(text), "%s\n\n%s", message,
            ok ? TEXT("F\u00fcr die KP-K\u00e4sten kannst du noch deine ROM von Schwarz 2 oder Wei\u00df 2 ausw\u00e4hlen.",
                     "For the HP boxes you can choose your ROM of Black 2 or White 2 as well.")
               : TEXT("M\u00f6chtest du eine andere ROM ausw\u00e4hlen?", "Would you like to choose another ROM?"));
    }
}
#else
void Gen5Import_AskAtFirstStart(void)
{
}
#endif