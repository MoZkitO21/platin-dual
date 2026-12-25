// The ROM's language; see include/port/rom_language.h
#include "port/rom_language.h"

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef SDK_BUILD_ANDROID
#include <SDL2/SDL.h>
#include <simulator/sim_RomExtractor.h>

#include "port/gen5_import.h"
#endif

#define ARM9_ADDRESS 0x02000000

// The German game, revision 0
#define DE_WORDS_BY_LETTER 0xF7520 // 27 addresses
#define DE_WORD_GROUPS     0xF7888 // 12 rows of address, length, function
#define DE_CREDITS_OVERLAY "overlay9/overlay9_99.bin"
#define DE_CREDITS         0x3F64 // rows of 3 halfwords
#define DE_CREDITS_COUNT   224

#define LETTERS     27
#define GROUPS      12
#define MAX_CREDITS 300

static BOOL sIsUS = TRUE;
static u8 *sArm9;
static u32 sArm9Size;
static const u16 *sLetters[LETTERS];
static RomWordList sGroups[GROUPS];
static BOOL sHasWords;
static u16 sCredits[MAX_CREDITS][3];
static int sCreditsCount;

static u8 *ReadAll(const char *path, u32 *sizeOut)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    u8 *data = NULL;
    if (fseek(file, 0, SEEK_END) == 0) {
        long size = ftell(file);
        if (size > 0 && size < 16 * 1024 * 1024 && fseek(file, 0, SEEK_SET) == 0) {
            data = malloc(size);
            if (data != NULL && fread(data, 1, size, file) != (size_t)size) {
                free(data);
                data = NULL;
            }
            *sizeOut = (u32)size;
        }
    }
    fclose(file);
    return data;
}

static u32 ReadU32(const u8 *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((u32)p[3] << 24);
}

// The words at a DS address, which must hold at least length of them
static const u16 *WordsAt(u32 address, u32 length)
{
    if ((address & 1) != 0 || address < ARM9_ADDRESS || address - ARM9_ADDRESS + length * 2 > sArm9Size) {
        return NULL;
    }
    return (const u16 *)(sArm9 + (address - ARM9_ADDRESS));
}

static BOOL LoadWords(void)
{
    sArm9 = ReadAll("arm9.bin", &sArm9Size);
    if (sArm9 == NULL || DE_WORD_GROUPS + GROUPS * 12 > sArm9Size) {
        return FALSE;
    }
    for (int i = 0; i < LETTERS; i++) {
        const u16 *words = WordsAt(ReadU32(sArm9 + DE_WORDS_BY_LETTER + i * 4), 1);
        if (words == NULL) {
            return FALSE;
        }
        int length = 0;
        while (WordsAt(ARM9_ADDRESS + (u32)((const u8 *)(words + length) - sArm9), 1) != NULL && words[length] != 0xFFFF) {
            if (++length > 400) {
                return FALSE;
            }
        }
        sLetters[i] = words;
    }
    for (int i = 0; i < GROUPS; i++) {
        const u8 *row = sArm9 + DE_WORD_GROUPS + i * 12;
        u32 length = ReadU32(row + 4);
        const u16 *words = WordsAt(ReadU32(row), length);
        if (words == NULL || length == 0 || length > 400) {
            return FALSE;
        }
        sGroups[i] = (RomWordList) { words, length };
    }
    return TRUE;
}

static void LoadCredits(void)
{
    u32 size = 0;
    u8 *overlay = ReadAll(DE_CREDITS_OVERLAY, &size);
    if (overlay != NULL && DE_CREDITS + DE_CREDITS_COUNT * 6 <= size) {
        memcpy(sCredits, overlay + DE_CREDITS, DE_CREDITS_COUNT * 6);
        BOOL ok = TRUE;
        for (int i = 0; i < DE_CREDITS_COUNT; i++) {
            ok = ok && sCredits[i][0] == i && sCredits[i][2] <= 1 && (i == 0 || sCredits[i][1] > sCredits[i - 1][1]);
        }
        sCreditsCount = ok ? DE_CREDITS_COUNT : 0;
    }
    free(overlay);
}

#ifdef SDK_BUILD_ANDROID
// The first start: the player's ROM has to be known before the game looks at its language (the
// file system would only ask for it at the first file it doesn't find)
static void ImportRom(void)
{
    FILE *file = fopen("header.bin", "rb");
    if (file == NULL) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, Gen5Import_SpeaksGerman() ? "Spieldaten fehlen" : "Game files missing",
            Gen5Import_SpeaksGerman() ? "Tippe auf OK und w\u00e4hle dann deine Pok\u00e9mon-Platin-ROM (.nds) aus."
                                      : "Tap OK, then choose your Pok\u00e9mon Platinum ROM (.nds).", NULL);
        SIM_ShowRomExtractionDialog();
        Gen5Import_AskAtFirstStart();
        file = fopen("header.bin", "rb");
    }
    if (file != NULL) {
        if (fread((void *)HW_ROM_HEADER_BUF, 1, 0x160, file) != 0x160) {
            printf("header.bin is too short\n");
        }
        fclose(file);
    }
}
#endif

void RomLanguage_Init(void)
{
#ifdef SDK_BUILD_ANDROID
    ImportRom();
#endif
    char code[4] = { 0 };
    memcpy(code, (const u8 *)HW_ROM_HEADER_BUF + 0x0C, 4);
    FILE *file = fopen("header.bin", "rb");
    if (file != NULL) {
        if (fseek(file, 0x0C, SEEK_SET) != 0 || fread(code, 1, 4, file) != 4) {
            memset(code, 0, sizeof(code));
        }
        fclose(file);
    }

    sIsUS = code[0] == '\0' || memcmp(code, "CPUE", 4) == 0;
    if (memcmp(code, "CPUD", 4) == 0) {
        gGameLanguage = LANGUAGE_GERMAN;
        sHasWords = LoadWords();
        LoadCredits();
        printf("ROM language: German (word lists %s, staff roll %s)\n", sHasWords ? "found" : "not found",
            sCreditsCount > 0 ? "found" : "not found");
    }
}

BOOL RomLanguage_IsUS(void)
{
    return sIsUS;
}

BOOL RomLanguage_WordGroup(int group, RomWordList *out)
{
    if (!sHasWords || group < 0 || group >= GROUPS) {
        return FALSE;
    }
    *out = sGroups[group];
    return TRUE;
}

const u16 *RomLanguage_WordsByLetter(int letter)
{
    return sHasWords && letter >= 0 && letter < LETTERS ? sLetters[letter] : NULL;
}

const u16 (*RomLanguage_Credits(int *count))[3]
{
    if (sCreditsCount == 0) {
        return NULL;
    }
    *count = sCreditsCount;
    return (const u16(*)[3])sCredits;
}