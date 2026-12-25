// The HP boxes of White 2. See include/port/gen5_healthbox.h
#include "port/gen5_healthbox.h"

#include <nitro.h>
#include <nnsys.h>
#include <simulator/sim_carts.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/charcode.h"
#include "constants/graphics.h"
#include "constants/heap.h"
#include "constants/pokemon.h"
#include "constants/string.h"

#include "battle/battle_system.h"

#include "bg_window.h"
#include "charcode.h"
#include "charcode_convert.h"
#include "palette.h"
#include "pokemon.h"
#include "sprite.h"
#include "sprite_system.h"
#include "string_gf.h"
#include "text.h"
#include "unk_0208C098.h"

#define ART_FILE    "gen5-healthbox.bin"
#define ART_VERSION 1

// The sprite: two objects of 64x64 pixels side by side
#define CANVAS_W 128
#define CANVAS_H 64

#define BOX_W   128
#define BOX_H   32
#define GLYPH_W 11
#define GLYPH_H 13

#define BOXES 4 // battlers

enum BoxArtID {
    BOX_ENEMY = 0,
    BOX_PLAYER,
    BOX_ENEMY_DOUBLES,
    BOX_PLAYER_DOUBLES,
    BOX_COUNT,
};

enum StatusID {
    STATUS_PARALYZED = 0,
    STATUS_FROZEN,
    STATUS_ASLEEP,
    STATUS_POISONED,
    STATUS_BURNED,
    STATUS_COUNT,
};

// Of the palette
enum Paint {
    PAINT_NONE = 0,
    PAINT_WHITE = 1,
    PAINT_BLACK = 2,
    PAINT_GREEN = 5,
    PAINT_GREEN_DARK = 6,
    PAINT_RED = 7,
    PAINT_RED_DARK = 8,
    PAINT_YELLOW = 9,
    PAINT_YELLOW_DARK = 10,
    PAINT_BLUE = 11,
    PAINT_BLUE_DARK = 12,
    PAINT_GRAY = 13,
};

typedef struct Glyph {
    u16 code; // Unicode
    u8 advance;
    u8 unused;
    u8 pixels[GLYPH_W * GLYPH_H];
    u8 unused2;
} Glyph;

// The file. One byte per pixel, a color of the palette.
typedef struct Art {
    char magic[4];
    u16 version;
    u16 glyphCount;
    u16 palette[16];
    u8 boxes[BOX_COUNT][BOX_W * BOX_H];
    u8 digits[10][8 * 8];
    u8 slash[8 * 8];
    u8 genders[2][8 * 16];
    u8 ball[8 * 8];
    u8 statuses[STATUS_COUNT][20 * 6];
    Glyph glyphs[];
} Art;

typedef struct Layout {
    u8 box;
    s8 top; // the row of the sprite the box's picture starts in
    u8 nameX;
    u8 levelX; // of "Lv."
    u8 statusX;
    u8 barX; // of the HP bar's frame
} Layout;

// In rows of the box's picture
#define NAME_Y   5
#define GENDER_Y 0
#define LEVEL_Y  8
#define BALL_Y   8
#define STATUS_Y 18
#define BAR_Y    17
#define NUMBER_Y 21 // of the player's box in single battles
#define EXP_Y    30

#define EXP_X    31
#define NUMBER_X 56 // three digits, the slash, three digits

#define BAR_PIXELS 48
#define EXP_PIXELS 80

// Frames, 30 a second
#define BLINK_ON   4
#define BLINK_OFF  3
#define BLINKS     3
#define HEAL_SPEED 2 // pixels of the bar per frame
#define EXP_SPEED  2

// What a box shows
typedef struct BoxState {
    charcode_t name[MON_NAME_LEN + 1];
    BOOL hasName;
    int hp;
    int bar; // pixels
    int lost; // pixels after them
    BOOL lostShown;
    int exp; // pixels
    int start;
    int startHP;
    int timer;
} BoxState;

static const Layout sLayouts[] = {
    [HEALTHBOX_TYPE_PLAYER_SOLO] = { BOX_PLAYER, 22, 16, 80, 19, 55 },
    [HEALTHBOX_TYPE_ENEMY_SOLO] = { BOX_ENEMY, 14, 24, 88, 13, 47 },
    [HEALTHBOX_TYPE_PLAYER_SLOT_1] = { BOX_PLAYER_DOUBLES, 11, 16, 80, 19, 55 },
    [HEALTHBOX_TYPE_ENEMY_SLOT_1] = { BOX_ENEMY_DOUBLES, 11, 24, 88, 13, 47 },
    [HEALTHBOX_TYPE_PLAYER_SLOT_2] = { BOX_PLAYER_DOUBLES, 11, 16, 80, 19, 55 },
    [HEALTHBOX_TYPE_ENEMY_SLOT_2] = { BOX_ENEMY_DOUBLES, 11, 24, 88, 13, 47 },
};

// The digits of the level: 5x7, the leftmost pixel is bit 4
static const u8 sLevelDigits[10][7] = {
    { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
    { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E },
    { 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F },
    { 0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E },
    { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 },
    { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E },
    { 0x0E, 0x11, 0x10, 0x1E, 0x11, 0x11, 0x0E },
    { 0x1F, 0x01, 0x02, 0x02, 0x04, 0x04, 0x04 },
    { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E },
    { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x11, 0x0E },
};

static Art *sArt;
static BOOL sArtTried;
static BoxState sStates[BOXES];
static u8 sCanvas[CANVAS_H][CANVAS_W];

static BOOL LoadArt(void)
{
    if (sArtTried) {
        return sArt != NULL;
    }
    sArtTried = TRUE;

    FILE *file = fopen(SIM_SettingsPath(ART_FILE), "rb");
    if (file == NULL) {
        printf("Gen 5 HP boxes: no %s, the original boxes stay\n", ART_FILE);
        return FALSE;
    }
    Art *art = NULL;
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    if (size >= (long)sizeof(Art) && size < 0x100000) {
        art = malloc((size_t)size);
        if (art != NULL
            && (fread(art, 1, (size_t)size, file) != (size_t)size || memcmp(art->magic, "G5HB", 4) != 0
                || art->version != ART_VERSION
                || (size_t)size < sizeof(Art) + art->glyphCount * sizeof(Glyph))) {
            free(art);
            art = NULL;
        }
    }
    fclose(file);
    if (art == NULL) {
        printf("Gen 5 HP boxes: %s can't be used\n", ART_FILE);
        return FALSE;
    }
    printf("Gen 5 HP boxes: loaded\n");
    sArt = art;
    return TRUE;
}

void Gen5HealthBox_Reload(void)
{
    free(sArt);
    sArt = NULL;
    sArtTried = FALSE;
}

BOOL Gen5HealthBox_Has(const HealthBox *healthbox)
{
    return healthbox->type < NELEMS(sLayouts) && LoadArt();
}

void Gen5HealthBox_LoadPalette(const HealthBox *healthbox, int paletteResourceID)
{
    if (!Gen5HealthBox_Has(healthbox)) {
        return;
    }
    const u32 palette = SpriteManager_FindPlttResourceOffset(BattleSystem_GetSpriteManager(healthbox->battleSys), paletteResourceID, NNS_G2D_VRAM_TYPE_2DMAIN);
    if (palette < 16) {
        PaletteData_LoadBuffer(BattleSystem_GetPaletteData(healthbox->battleSys), sArt->palette, PLTTBUF_MAIN_OBJ, palette * 16, sizeof(sArt->palette));
    }
}

// --- Drawing --------------------------------------------------------------------------------

static void SetPixel(int x, int y, u8 color)
{
    if (x >= 0 && x < CANVAS_W && y >= 0 && y < CANVAS_H) {
        sCanvas[y][x] = color;
    }
}

static void Blit(const u8 *src, int width, int height, int x, int y)
{
    for (int row = 0; row < height; row++) {
        for (int column = 0; column < width; column++) {
            const u8 color = src[row * width + column];
            if (color != PAINT_NONE) {
                SetPixel(x + column, y + row, color);
            }
        }
    }
}

static void DrawFrame(int x, int y, int width, int height)
{
    for (int column = 0; column < width; column++) {
        SetPixel(x + column, y, PAINT_BLACK);
        SetPixel(x + column, y + height - 1, PAINT_BLACK);
    }
    for (int row = 0; row < height; row++) {
        SetPixel(x, y + row, PAINT_BLACK);
        SetPixel(x + width - 1, y + row, PAINT_BLACK);
    }
}

static void DrawHPBar(const BoxState *state, int x, int y)
{
    u8 light = PAINT_GREEN, dark = PAINT_GREEN_DARK;
    switch (App_BarColor(state->bar, BAR_PIXELS)) {
    case BARCOLOR_YELLOW:
        light = PAINT_YELLOW;
        dark = PAINT_YELLOW_DARK;
        break;
    case BARCOLOR_RED:
        light = PAINT_RED;
        dark = PAINT_RED_DARK;
        break;
    }
    DrawFrame(x, y, BAR_PIXELS + 2, 5);
    for (int i = 0; i < BAR_PIXELS; i++) {
        u8 edge = PAINT_GRAY, middle = PAINT_WHITE;
        if (i < state->bar) {
            edge = dark;
            middle = light;
        } else if (state->lostShown && i < state->bar + state->lost) {
            edge = PAINT_RED;
            middle = PAINT_RED;
        }
        SetPixel(x + 1 + i, y + 1, edge);
        SetPixel(x + 1 + i, y + 2, middle);
        SetPixel(x + 1 + i, y + 3, edge);
    }
}

static void DrawExpBar(int pixels, int x, int y)
{
    DrawFrame(x, y, EXP_PIXELS + 2, 4);
    for (int i = 0; i < EXP_PIXELS; i++) {
        const BOOL odd = i & 1;
        const u8 color = i < pixels ? (odd ? PAINT_BLUE : PAINT_BLUE_DARK) : (odd ? PAINT_WHITE : PAINT_GRAY);
        SetPixel(x + 1 + i, y + 1, color);
        SetPixel(x + 1 + i, y + 2, color);
    }
}

// The HP and their maximum
static void DrawNumbers(int hp, int maxHP, int x, int y)
{
    char text[24];
    snprintf(text, sizeof(text), "%3d/%-3d", hp < 0 ? 0 : hp % 1000, maxHP < 0 ? 0 : maxHP % 1000);
    for (int i = 0; text[i] != '\0' && i < 7; i++) {
        if (text[i] == '/') {
            Blit(sArt->slash, 8, 8, x + i * 8, y);
        } else if (text[i] != ' ') {
            Blit(sArt->digits[text[i] - '0'], 8, 8, x + i * 8, y);
        }
    }
}

static BOOL MaskAt(const u8 *mask, int width, int height, int x, int y)
{
    return x >= 0 && x < width && y >= 0 && y < height && mask[y * width + x] != 0;
}

// White, with a black outline
static void DrawMask(const u8 *mask, int width, int height, int x, int y)
{
    for (int row = -1; row <= height; row++) {
        for (int column = -1; column <= width; column++) {
            if (MaskAt(mask, width, height, column, row)) {
                SetPixel(x + column, y + row, PAINT_WHITE);
                continue;
            }
            for (int i = 0; i < 9; i++) {
                if (MaskAt(mask, width, height, column + i % 3 - 1, row + i / 3 - 1)) {
                    SetPixel(x + column, y + row, PAINT_BLACK);
                    break;
                }
            }
        }
    }
}

static void DrawLevel(int level, int x, int y)
{
    u8 mask[3 * 7 * 7];
    char text[16];
    const int count = snprintf(text, sizeof(text), "%d", level % 1000);

    memset(mask, 0, sizeof(mask));
    for (int i = 0; i < count && i < 3; i++) {
        for (int row = 0; row < 7; row++) {
            for (int column = 0; column < 5; column++) {
                if (sLevelDigits[text[i] - '0'][row] & (0x10 >> column)) {
                    mask[row * 3 * 7 + i * 7 + column] = 1;
                }
            }
        }
    }
    DrawMask(mask, 3 * 7, 7, x, y);
}

static const Glyph *FindGlyph(charcode_t character)
{
    u16 code = 0;
    if (character == CHAR_MALE) {
        code = 0x2642;
    } else if (character == CHAR_FEMALE) {
        code = 0x2640;
    } else {
        char text[4];
        const int length = CharCode_ToUtf8(character, text);
        if (length == 1) {
            code = (u8)text[0];
        } else if (length == 2) {
            code = (((u8)text[0] & 0x1F) << 6) | ((u8)text[1] & 0x3F);
        }
    }
    for (int i = 0; code != 0 && i < sArt->glyphCount; i++) {
        if (sArt->glyphs[i].code == code) {
            return &sArt->glyphs[i];
        }
    }
    return NULL;
}

// A name with characters that White 2's font lacks, in the game's font
static void DrawNameInGameFont(const HealthBox *healthbox, const charcode_t *name, int right, int x, int y)
{
    static u8 sMask[72 * 16];
    Window window;
    String *string = String_Init(MON_NAME_LEN + 12, HEAP_ID_BATTLE);
    int width = 0;

    String_CopyChars(string, name);
    Window_AddToTopLeftCorner(BattleSystem_GetBgConfig(healthbox->battleSys), &window, 9, 2, 0, 0);
    Text_AddPrinterWithParamsColorAndSpacing(&window, FONT_SYSTEM, string, 0, 0, TEXT_SPEED_NO_TRANSFER, TEXT_COLOR(1, 0, 0), 0, 0, NULL);
    const u8 *tiles = window.pixels;
    for (int row = 0; row < 16; row++) {
        for (int column = 0; column < 72; column++) {
            const u8 pair = tiles[(row / 8 * 9 + column / 8) * TILE_SIZE_4BPP + row % 8 * 4 + column % 8 / 2];
            const BOOL set = ((column & 1 ? pair >> 4 : pair) & 15) == 1;
            sMask[row * 72 + column] = set;
            if (set && column >= width) {
                width = column + 1;
            }
        }
    }
    Window_Remove(&window);
    String_Free(string);

    x++;
    if (x + width + 1 > right) {
        x = right - width - 1 < 1 ? 1 : right - width - 1;
    }
    DrawMask(sMask, 72, 16, x, y);
}

static void DrawName(const HealthBox *healthbox, const charcode_t *name, int right, int x, int y)
{
    int width = 0;
    for (int i = 0; i < MON_NAME_LEN && name[i] != CHAR_EOS; i++) {
        const Glyph *glyph = FindGlyph(name[i]);
        if (glyph == NULL) {
            DrawNameInGameFont(healthbox, name, right, x, y);
            return;
        }
        width += glyph->advance;
    }
    if (x + width > right) {
        x = right - width < 0 ? 0 : right - width;
    }
    for (int i = 0; i < MON_NAME_LEN && name[i] != CHAR_EOS; i++) {
        const Glyph *glyph = FindGlyph(name[i]);
        Blit(glyph->pixels, GLYPH_W, GLYPH_H, x, y);
        x += glyph->advance;
    }
}

static void Upload(const HealthBox *healthbox)
{
    static u8 sTiles[CANVAS_W * CANVAS_H / 2];
    u8 *out = sTiles;
    for (int half = 0; half < CANVAS_W; half += 64) {
        for (int tileY = 0; tileY < CANVAS_H; tileY += 8) {
            for (int tileX = half; tileX < half + 64; tileX += 8) {
                for (int row = 0; row < 8; row++) {
                    const u8 *in = &sCanvas[tileY + row][tileX];
                    for (int column = 0; column < 8; column += 2) {
                        *out++ = in[column] | (in[column + 1] << 4);
                    }
                }
            }
        }
    }
    const NNSG2dImageProxy *imgProxy = Sprite_GetImageProxy(healthbox->mainSprite->sprite);
    MI_CpuCopy16(sTiles, (u8 *)G2_GetOBJCharPtr() + imgProxy->vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DMAIN], sizeof(sTiles));
}

static int StatusOf(const HealthBox *healthbox)
{
    switch (healthbox->status) {
    case BATTLE_ANIMATION_ASLEEP:
        return STATUS_ASLEEP;
    case BATTLE_ANIMATION_POISONED:
        return STATUS_POISONED;
    case BATTLE_ANIMATION_BURNED:
        return STATUS_BURNED;
    case BATTLE_ANIMATION_FROZEN:
        return STATUS_FROZEN;
    case BATTLE_ANIMATION_PARALYZED:
        return STATUS_PARALYZED;
    }
    return -1;
}

static void Draw(const HealthBox *healthbox, const BoxState *state)
{
    const Layout *layout = &sLayouts[healthbox->type];
    const int top = layout->top;
    const BOOL enemy = layout->box == BOX_ENEMY || layout->box == BOX_ENEMY_DOUBLES;

    memset(sCanvas, PAINT_NONE, sizeof(sCanvas));
    Blit(sArt->boxes[layout->box], BOX_W, BOX_H, 0, top);

    const int status = StatusOf(healthbox);
    if (status >= 0) {
        Blit(sArt->statuses[status], 20, 6, layout->statusX, top + STATUS_Y);
    }

    if (layout->box == BOX_PLAYER_DOUBLES && healthbox->numberMode) {
        DrawNumbers(state->hp, healthbox->maxHP, NUMBER_X, top + BAR_Y);
    } else {
        DrawHPBar(state, layout->barX, top + BAR_Y);
    }
    if (layout->box == BOX_PLAYER) {
        DrawNumbers(state->hp, healthbox->maxHP, NUMBER_X, top + NUMBER_Y);
        DrawExpBar(state->exp, EXP_X, top + EXP_Y);
    }

    const int genderX = layout->levelX - 8;
    DrawName(healthbox, state->name, genderX, layout->nameX, top + NAME_Y);
    if (healthbox->gender == GENDER_MALE || healthbox->gender == GENDER_FEMALE) {
        Blit(sArt->genders[healthbox->gender == GENDER_FEMALE], 8, 16, genderX, top + GENDER_Y);
    }
    DrawLevel(healthbox->level, layout->levelX + 9, top + LEVEL_Y);
    if (enemy && healthbox->caughtSpecies == TRUE && (BattleSystem_GetBattleType(healthbox->battleSys) & BATTLE_TYPE_TRAINER) == FALSE) {
        Blit(sArt->ball, 8, 8, layout->nameX - 9, top + BALL_Y);
    }
    Upload(healthbox);
}

// --- The game's calls -----------------------------------------------------------------------

static int Pixels(s32 value, s32 max, int size)
{
    if (max <= 0 || value <= 0) {
        return 0;
    }
    if (value >= max) {
        return size;
    }
    const int pixels = (int)((s64)value * size / max);
    return pixels == 0 ? 1 : pixels;
}

static int ExpPixels(const HealthBox *healthbox, s32 exp)
{
    if (healthbox->level == MAX_POKEMON_LEVEL || (s64)exp * EXP_PIXELS < healthbox->maxExp) {
        return 0;
    }
    return Pixels(exp, healthbox->maxExp, EXP_PIXELS);
}

static BoxState *StateOf(const HealthBox *healthbox)
{
    return &sStates[healthbox->battler < BOXES ? healthbox->battler : 0];
}

void Gen5HealthBox_DrawInfo(HealthBox *healthbox, u32 hp, u32 flags)
{
    BoxState *state = StateOf(healthbox);

    if ((flags & HEALTHBOX_INFO_NAME) || !state->hasName) {
        Pokemon *mon = BattleSystem_GetPartyPokemon(healthbox->battleSys, healthbox->battler, healthbox->selectedPartySlot);
        Pokemon_GetValue(mon, MON_DATA_NICKNAME, state->name);
        state->name[MON_NAME_LEN] = CHAR_EOS;
        state->hasName = TRUE;
    }
    if (flags & HEALTHBOX_INFO_HP_GAUGE) {
        HealthBox_CalcHP(healthbox, 0);
        state->bar = Pixels(healthbox->curHP, healthbox->maxHP, BAR_PIXELS);
        state->lost = 0;
        state->hp = healthbox->curHP;
    }
    if (flags & HEALTHBOX_INFO_CURRENT_HP) {
        state->hp = (int)hp;
    }
    if (flags & HEALTHBOX_INFO_EXP_GAUGE) {
        HealthBox_CalcExp(healthbox, 0);
        state->exp = ExpPixels(healthbox, healthbox->curExp);
    }
    Draw(healthbox, state);
}

s32 Gen5HealthBox_UpdateHP(HealthBox *healthbox)
{
    BoxState *state = StateOf(healthbox);
    s32 hp = healthbox->curHP - healthbox->damage;
    hp = hp < 0 ? 0 : hp > healthbox->maxHP ? healthbox->maxHP
                                            : hp;
    const int bar = Pixels(hp, healthbox->maxHP, BAR_PIXELS);
    BOOL done;

    if (healthbox->hpTemp != 0) { // see HealthBox_CalcHP
        healthbox->hpTemp = 0;
        state->start = state->bar;
        state->startHP = healthbox->curHP;
        state->timer = 0;
    }

    if (bar < state->start) {
        // At once, and what's gone blinks
        done = state->timer >= BLINKS * (BLINK_ON + BLINK_OFF);
        state->hp = hp;
        state->bar = bar;
        state->lost = done ? 0 : state->start - bar;
        state->lostShown = state->timer % (BLINK_ON + BLINK_OFF) < BLINK_ON;
    } else {
        const int length = bar - state->start;
        const int grown = (state->timer + 1) * HEAL_SPEED;
        done = grown >= length;
        state->hp = done ? hp : state->startHP + (hp - state->startHP) * grown / length;
        state->bar = done ? bar : state->start + grown;
        state->lost = 0;
    }
    state->timer++;

    if (done) {
        healthbox->curHP = hp;
        healthbox->damage = 0;
    }
    Draw(healthbox, state);
    return done ? -1 : state->hp;
}

s32 Gen5HealthBox_UpdateExp(HealthBox *healthbox)
{
    BoxState *state = StateOf(healthbox);
    const int exp = ExpPixels(healthbox, healthbox->curExp - healthbox->expReward);

    if (healthbox->expTemp != 0) { // see HealthBox_CalcExp
        healthbox->expTemp = 0;
        state->exp = ExpPixels(healthbox, healthbox->curExp);
    }
    state->exp = state->exp + EXP_SPEED < exp ? state->exp + EXP_SPEED : exp;

    const BOOL done = state->exp == exp;
    if (done) {
        healthbox->curExp -= healthbox->expReward;
    }
    Draw(healthbox, state);
    return done ? -1 : 0;
}
