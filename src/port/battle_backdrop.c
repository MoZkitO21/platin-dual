// Painted battle backgrounds; see include/port/battle_backdrop.h
#include "port/battle_backdrop.h"

#include <nitro.h>
#include <simulator/sim.h>

#include "constants/narc.h"
#include "generated/battle_backgrounds.h"
#include "generated/battle_terrains.h"
#include "generated/map_headers.h"
#include "generated/time_of_day.h"

#include "battle/battle_display.h"
#include "battle/battle_system.h"
#include "battle/healthbox.h"
#include "port/gear_data.h"

#include "char_transfer.h"
#include "map_header.h"
#include "spl.h"
#include "sprite.h"

#define BACKDROP_COLORS     112 // the background's 7 palettes
#define FIRST_PALETTE       172 // in pl_batt_bg: three (day, evening, night) per background
#define PARTY_GAUGE_CHAR_ID 20413

typedef struct Backdrop {
    u16 width;
    u16 height;
    u8 enemyX; // where the opponent stands
    u8 enemyY;
    u8 colors; // 1 to colors
    const u8 *pixels;
    u16 palettes[3][64]; // day, evening, night
} Backdrop;

#include "battle_backdrop_data.inc"

static int sScene = SCENE_NONE;
static int sTime = 0;
static BOOL sShown = FALSE;
static BOOL sBaseLayerFull = FALSE;

// The map's scene, whatever the ground; SCENE_NONE: by its background
static int SceneOfMap(int map)
{
    switch (map) {
    case MAP_HEADER_TWINLEAF_TOWN:
    case MAP_HEADER_SOLACEON_TOWN:
    case MAP_HEADER_AMITY_SQUARE:
    case MAP_HEADER_ROUTE_201:
    case MAP_HEADER_ROUTE_203:
    case MAP_HEADER_ROUTE_209:
    case MAP_HEADER_TROPHY_GARDEN:
        return SCENE_WIESE;
    case MAP_HEADER_CELESTIC_TOWN:
    case MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE:
    case MAP_HEADER_LAKE_VERITY:
    case MAP_HEADER_LAKE_VERITY_LOW_WATER:
    case MAP_HEADER_LAKE_VALOR:
    case MAP_HEADER_VALOR_LAKEFRONT:
    case MAP_HEADER_POKEMON_LEAGUE:
    case MAP_HEADER_FULLMOON_ISLAND:
    case MAP_HEADER_NEWMOON_ISLAND:
    case MAP_HEADER_PAL_PARK:
    case MAP_HEADER_SPRING_PATH:
    case MAP_HEADER_ROUTE_204_SOUTH:
    case MAP_HEADER_ROUTE_218:
    case MAP_HEADER_ROUTE_221:
    case MAP_HEADER_ROUTE_224:
        return SCENE_HUEGEL;
    case MAP_HEADER_FLOAROMA_TOWN:
    case MAP_HEADER_FLOAROMA_MEADOW:
    case MAP_HEADER_FLOWER_PARADISE:
    case MAP_HEADER_SENDOFF_SPRING:
    case MAP_HEADER_ETERNA_FOREST_OUTSIDE:
    case MAP_HEADER_ROUTE_205_NORTH:
    case MAP_HEADER_ROUTE_229:
        return SCENE_LICHTUNG;
    case MAP_HEADER_SANDGEM_TOWN:
    case MAP_HEADER_RESORT_AREA:
    case MAP_HEADER_ROUTE_213:
    case MAP_HEADER_ROUTE_219:
    case MAP_HEADER_ROUTE_220:
    case MAP_HEADER_ROUTE_222:
    case MAP_HEADER_ROUTE_223:
    case MAP_HEADER_ROUTE_230:
        return SCENE_STRAND;
    case MAP_HEADER_ROUTE_210_SOUTH:
    case MAP_HEADER_ROUTE_215:
        return SCENE_STEPPE;
    case MAP_HEADER_ROUTE_212_SOUTH:
    case MAP_HEADER_GREAT_MARSH_1:
    case MAP_HEADER_GREAT_MARSH_2:
    case MAP_HEADER_GREAT_MARSH_3:
    case MAP_HEADER_GREAT_MARSH_4:
    case MAP_HEADER_GREAT_MARSH_5:
    case MAP_HEADER_GREAT_MARSH_6:
    case MAP_HEADER_LAKE_VALOR_DRAINED:
        return SCENE_SUMPF;
    case MAP_HEADER_ROUTE_228:
        return SCENE_WUESTE;
    case MAP_HEADER_IRON_ISLAND:
    case MAP_HEADER_ROUTE_208:
    case MAP_HEADER_ROUTE_210_NORTH:
    case MAP_HEADER_ROUTE_211_EAST:
    case MAP_HEADER_ROUTE_225:
    case MAP_HEADER_ROUTE_226:
    case MAP_HEADER_SURVIVAL_AREA:
        return SCENE_BERG2;
    case MAP_HEADER_SPEAR_PILLAR:
    case MAP_HEADER_SPEAR_PILLAR_DIALGA:
    case MAP_HEADER_SPEAR_PILLAR_PALKIA:
    case MAP_HEADER_HALL_OF_ORIGIN:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_1:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_2:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_3:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_4:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_5:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_6:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_7:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_1_NORTHWEST_DEAD_END:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_1_SOUTHEAST_DEAD_END:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_2_NORTHEAST_DEAD_END:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_2_SOUTHEAST_DEAD_END:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_3_NORTHWEST_DEAD_END:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_3_SOUTHWEST_DEAD_END:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_4_SOUTHEAST_DEAD_END:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_5_SOUTHWEST_DEAD_END:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_6_NORTHWEST_DEAD_END:
    case MAP_HEADER_SOLACEON_RUINS_ROOM_6_SOUTHEAST_DEAD_END:
    case MAP_HEADER_TURNBACK_CAVE_ENTRANCE:
    case MAP_HEADER_TURNBACK_CAVE_PILLAR_ROOM:
        return SCENE_RUINE;
    case MAP_HEADER_SPEAR_PILLAR_DISTORTED:
    case MAP_HEADER_TURNBACK_CAVE_GIRATINA_ROOM:
        return SCENE_ZERRWELT;
    case MAP_HEADER_STARK_MOUNTAIN_ROOM_1:
    case MAP_HEADER_STARK_MOUNTAIN_ROOM_2:
    case MAP_HEADER_STARK_MOUNTAIN_ROOM_3:
        return SCENE_VULKAN;
    case MAP_HEADER_SNOWPOINT_TEMPLE_1F:
    case MAP_HEADER_SNOWPOINT_TEMPLE_B1F:
    case MAP_HEADER_SNOWPOINT_TEMPLE_B2F:
    case MAP_HEADER_SNOWPOINT_TEMPLE_B3F:
    case MAP_HEADER_SNOWPOINT_TEMPLE_B4F:
    case MAP_HEADER_SNOWPOINT_TEMPLE_B5F:
    case MAP_HEADER_MT_CORONET_ICEBERG_RUINS:
    case MAP_HEADER_ICEBERG_RUINS:
    case MAP_HEADER_SNOWPOINT_CITY_GYM:
        return SCENE_EISHOEHLE;
    case MAP_HEADER_MT_CORONET_4F_ROOMS_1_AND_2:
    case MAP_HEADER_MT_CORONET_4F_ROOM_3:
    case MAP_HEADER_MT_CORONET_5F:
    case MAP_HEADER_MT_CORONET_6F:
        return SCENE_SCHNEEHOEHLE;
    case MAP_HEADER_VICTORY_ROAD_1F:
    case MAP_HEADER_VICTORY_ROAD_1F_ROOM_1:
    case MAP_HEADER_VICTORY_ROAD_1F_ROOM_2:
    case MAP_HEADER_VICTORY_ROAD_1F_ROOM_3:
    case MAP_HEADER_SOLACEON_RUINS_MANIAC_TUNNEL_ROOM:
    case MAP_HEADER_RUIN_MANIAC_CAVE_SHORT:
    case MAP_HEADER_RUIN_MANIAC_CAVE_LONG:
    case MAP_HEADER_MANIAC_TUNNEL:
    case MAP_HEADER_ROUTE_228_ROCK_PEAK_RUINS:
    case MAP_HEADER_ROCK_PEAK_RUINS:
        return SCENE_ERDHOEHLE;
    case MAP_HEADER_IRON_ISLAND_1F:
    case MAP_HEADER_IRON_ISLAND_B1F_LEFT_ROOM:
    case MAP_HEADER_IRON_ISLAND_B1F_RIGHT_ROOM:
    case MAP_HEADER_IRON_ISLAND_B2F_LEFT_ROOM:
    case MAP_HEADER_IRON_ISLAND_B2F_RIGHT_ROOM:
    case MAP_HEADER_IRON_ISLAND_B3F:
    case MAP_HEADER_IRON_ISLAND_IRON_RUINS:
    case MAP_HEADER_IRON_RUINS:
    case MAP_HEADER_VERITY_CAVERN:
    case MAP_HEADER_VALOR_CAVERN:
    case MAP_HEADER_ACUITY_CAVERN:
        return SCENE_TROPFSTEIN;
    case MAP_HEADER_OREBURGH_CITY_GYM:
        return SCENE_ARENA_BRAUN;
    case MAP_HEADER_ETERNA_CITY_GYM:
        return SCENE_ARENA_GRUEN;
    case MAP_HEADER_HEARTHOME_CITY_GYM_ENTRANCE_ROOM:
    case MAP_HEADER_HEARTHOME_CITY_GYM_TRAINER_ROOM_1:
    case MAP_HEADER_HEARTHOME_CITY_GYM_TRAINER_ROOM_2:
    case MAP_HEADER_HEARTHOME_CITY_GYM_LEADER_ROOM:
        return SCENE_ARENA_LILA;
    case MAP_HEADER_VEILSTONE_CITY_GYM:
    case MAP_HEADER_COMMUNICATION_CLUB_COLOSSEUM_2P:
    case MAP_HEADER_COMMUNICATION_CLUB_COLOSSEUM_4P:
    case MAP_HEADER_BATTLEGROUND:
        return SCENE_ARENA;
    case MAP_HEADER_PASTORIA_CITY_GYM:
        return SCENE_ARENA_BLAU;
    case MAP_HEADER_CANALAVE_CITY_GYM:
        return SCENE_ARENA_STAHL;
    case MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_1:
    case MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_2:
    case MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_3:
        return SCENE_ARENA_GELB;
    case MAP_HEADER_OLD_CHATEAU:
    case MAP_HEADER_OLD_CHATEAU_DINING_AREA:
    case MAP_HEADER_OLD_CHATEAU_SIDE_ROOMS:
    case MAP_HEADER_OLD_CHATEAU_CORRIDOR:
    case MAP_HEADER_OLD_CHATEAU_BACK_WEST_ROOM:
    case MAP_HEADER_OLD_CHATEAU_BACK_MIDDLE_WEST_ROOM:
    case MAP_HEADER_OLD_CHATEAU_BACK_MIDDLE_ROOM:
    case MAP_HEADER_OLD_CHATEAU_BACK_MIDDLE_EAST_ROOM:
    case MAP_HEADER_OLD_CHATEAU_BACK_EAST_ROOM:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_1F:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_2F:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_3F:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_4F:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_5F:
        return SCENE_SPUK;
    default:
        return SCENE_NONE;
    }
}

static int SceneOfBackground(int background)
{
    static const s8 sScenes[] = {
        [BACKGROUND_PLAIN] = SCENE_ROUTE,
        [BACKGROUND_WATER] = SCENE_STRAND,
        [BACKGROUND_CITY] = SCENE_STADT,
        [BACKGROUND_FOREST] = SCENE_WALD,
        [BACKGROUND_MOUNTAIN] = SCENE_BERG,
        [BACKGROUND_SNOW] = SCENE_SCHNEE,
        [BACKGROUND_INDOORS_1] = SCENE_INNEN,
        [BACKGROUND_INDOORS_2] = SCENE_INNEN_KUEHL,
        [BACKGROUND_INDOORS_3] = SCENE_INNEN,
        [BACKGROUND_CAVE_1] = SCENE_ERDHOEHLE,
        [BACKGROUND_CAVE_2] = SCENE_TROPFSTEIN,
        [BACKGROUND_CAVE_3] = SCENE_DUNKELHOEHLE,
        [BACKGROUND_AARON] = SCENE_ARENA_GRUEN,
        [BACKGROUND_BERTHA] = SCENE_ARENA_BRAUN,
        [BACKGROUND_FLINT] = SCENE_ARENA_FEUER,
        [BACKGROUND_LUCIAN] = SCENE_ARENA_LILA,
        [BACKGROUND_CYNTHIA] = SCENE_ARENA_GOLD,
        [BACKGROUND_DISTORTION_WORLD] = SCENE_ZERRWELT,
        [BACKGROUND_BATTLE_TOWER] = SCENE_ARENA_BLAU,
        [BACKGROUND_BATTLE_FACTORY] = SCENE_ARENA_STAHL,
        [BACKGROUND_BATTLE_ARCADE] = SCENE_ARENA_GELB,
        [BACKGROUND_BATTLE_CASTLE] = SCENE_ARENA_GOLD,
        [BACKGROUND_BATTLE_HALL] = SCENE_ARENA,
    };
    return background >= 0 && background < (int)NELEMS(sScenes) ? sScenes[background] : SCENE_NONE;
}

static BOOL IsSea(int map)
{
    switch (map) {
    case MAP_HEADER_SANDGEM_TOWN:
    case MAP_HEADER_RESORT_AREA:
    case MAP_HEADER_CANALAVE_CITY:
    case MAP_HEADER_SUNYSHORE_CITY:
    case MAP_HEADER_IRON_ISLAND:
    case MAP_HEADER_FULLMOON_ISLAND:
    case MAP_HEADER_NEWMOON_ISLAND:
    case MAP_HEADER_FLOWER_PARADISE:
    case MAP_HEADER_SEABREAK_PATH:
    case MAP_HEADER_POKEMON_LEAGUE:
    case MAP_HEADER_FIGHT_AREA:
    case MAP_HEADER_FUEGO_IRONWORKS_OUTSIDE:
    case MAP_HEADER_ROUTE_213:
    case MAP_HEADER_ROUTE_218:
    case MAP_HEADER_ROUTE_219:
    case MAP_HEADER_ROUTE_220:
    case MAP_HEADER_ROUTE_221:
    case MAP_HEADER_ROUTE_222:
    case MAP_HEADER_ROUTE_223:
    case MAP_HEADER_ROUTE_224:
    case MAP_HEADER_ROUTE_226:
    case MAP_HEADER_ROUTE_230:
        return TRUE;
    default:
        return FALSE;
    }
}

void BattleBackdrop_Choose(int mapHeaderID, int background, int terrain, int timeOfDay)
{
    const BOOL knownMap = mapHeaderID > 0 && mapHeaderID < MAP_HEADER_COUNT;
    // (surfing, the background is the water's, wherever that is)
    const int place = background == BACKGROUND_WATER && knownMap ? (int)MapHeader_GetBattleBG(mapHeaderID) : background;
    const BOOL outside = place <= BACKGROUND_SNOW;

    // The league's rooms, the frontier... are theirs, whatever the map
    sScene = place < BACKGROUND_AARON && knownMap ? SceneOfMap(mapHeaderID) : SCENE_NONE;
    if (sScene == SCENE_NONE) {
        sScene = SceneOfBackground(place);
    }
    if (outside) {
        switch (terrain) {
        case TERRAIN_WATER:
            sScene = IsSea(mapHeaderID) ? SCENE_MEER : SCENE_TEICH;
            break;
        case TERRAIN_GREAT_MARSH:
            sScene = SCENE_SUMPF;
            break;
        case TERRAIN_SNOW:
        case TERRAIN_ICE:
            sScene = SCENE_SCHNEE;
            break;
        case TERRAIN_SAND:
            sScene = mapHeaderID == MAP_HEADER_ROUTE_228 ? SCENE_WUESTE : IsSea(mapHeaderID) ? SCENE_STRAND : SCENE_BERG;
            break;
        }
    }

    switch (timeOfDay) {
    case TIMEOFDAY_TWILIGHT:
        sTime = 1;
        break;
    case TIMEOFDAY_NIGHT:
    case TIMEOFDAY_LATE_NIGHT:
        sTime = 2;
        break;
    default:
        sTime = 0;
        break;
    }
    OS_Printf("Backdrop: map %d, background %d, terrain %d, time %d: scene %d\n", mapHeaderID, background, terrain, timeOfDay, sScene);
}

BOOL BattleBackdrop_HasPicture(void)
{
    return sScene != SCENE_NONE;
}

void BattleBackdrop_Show(void)
{
    if (sScene != SCENE_NONE) {
        const Backdrop *backdrop = &sBackdrops[sScene];
        SIM_SetBackdropPicture(backdrop->pixels, backdrop->width, backdrop->height, backdrop->enemyX, backdrop->enemyY);
        sShown = TRUE;
    }
}

void BattleBackdrop_Hide(void)
{
    SIM_SetBackdropPicture(NULL, 0, 0, 0, 0);
    SIM_SetWideSpriteAnchors(NULL, 0);
    sShown = FALSE;
    BattleBackdrop_SetOpening(FALSE, 0);
}

BOOL BattleBackdrop_IsShown(void)
{
    return sShown;
}

void BattleBackdrop_ReplacePalette(int narcID, int member, u16 *palette, u32 size)
{
    if (!sShown || narcID != NARC_INDEX_BATTLE__GRAPHIC__PL_BATT_BG || member < FIRST_PALETTE || member >= FIRST_PALETTE + BACKGROUND_MAX * 3) {
        return;
    }
    const Backdrop *backdrop = &sBackdrops[sScene];
    for (u32 i = 0; i < BACKDROP_COLORS && i < size / 2; i++) {
        palette[i] = i <= backdrop->colors ? backdrop->palettes[sTime][i] : 0;
    }
}

void BattleBackdrop_SetBaseLayerFull(BOOL full)
{
    sBaseLayerFull = full;
}

void BattleBackdrop_SetOpening(BOOL opening, int terrain)
{
    // The game's clumps of grass and its rocks end just below the text box's upper edge
    fx16 foot = 0;
    if (opening) {
        if (terrain == TERRAIN_GRASS) {
            foot = FX32_CONST(1.5);
        } else if (terrain == TERRAIN_CAVE || terrain == TERRAIN_MOUNTAIN) {
            foot = FX32_CONST(3);
        }
    }
    SPLManager_PortSetFoot(foot);
}

static int AddAnchor(SIM_WideSpriteAnchor *anchors, int count, const ManagedSprite *sprite, int side)
{
    if (sprite != NULL && sprite->sprite != NULL) {
        const NNSG2dImageProxy *proxy = Sprite_GetImageProxy(sprite->sprite);
        SIM_WideSpriteAnchor *anchor = &anchors[count];
        anchor->side = side;
        anchor->start = proxy->vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DMAIN];
        if (CharTransfer_PortGetSize(anchor->start, &anchor->size)) {
            return count + 1;
        }
    }
    return count;
}

void BattleBackdrop_Update(void)
{
    SIM_WideSpriteAnchor anchors[MAX_BATTLERS * 2 + 1];
    int count = 0;
    BattleSystem *battleSys = Gear_ActiveBattleSystem();

    if (!sShown || battleSys == NULL) {
        SIM_SetWideSpriteAnchors(NULL, 0);
        SIM_SetWideStretchLayers(0);
        return;
    }
    // (the attacks' own backgrounds are BG3)
    SIM_SetWideStretchLayers((1 << 3) | (sBaseLayerFull ? 1 << 2 : 0));
    for (int i = 0; i < BattleSystem_GetMaxBattlers(battleSys) && i < MAX_BATTLERS; i++) {
        BattlerData *battlerData = BattleSystem_GetBattlerData(battleSys, i);
        if (battlerData == NULL) {
            continue;
        }
        const HealthBox *box = &battlerData->healthbox;
        const int side = box->type == HEALTHBOX_TYPE_ENEMY_SOLO || box->type == HEALTHBOX_TYPE_ENEMY_SLOT_1 || box->type == HEALTHBOX_TYPE_ENEMY_SLOT_2 ? -1 : 1;
        count = AddAnchor(anchors, count, box->mainSprite, side);
        count = AddAnchor(anchors, count, box->arrowSprite, side);
    }
    if (CharTransfer_PortGetRange(PARTY_GAUGE_CHAR_ID, &anchors[count].start, &anchors[count].size)) {
        anchors[count++].side = 0;
    }
    SIM_SetWideSpriteAnchors(anchors, count);
}