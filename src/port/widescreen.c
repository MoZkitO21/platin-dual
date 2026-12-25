// Widescreen overworld (experimental); see include/port/widescreen.h
#include "port/widescreen.h"

#include <nitro.h>
#include <simulator/config/sim_config.h>
#include <simulator/sim.h>

#include "constants/overworld_weather.h"

#include "field/field_system.h"
#include "field/field_system_sub2_t.h"
#include "overlay005/ov5_021D5EB8.h"
#include "port/battle_backdrop.h"
#include "port/debug_field.h"
#include "port/gear_data.h"

#include "camera.h"

// The field camera's projection as last computed, and its widening
static const Camera *sFieldCamera = NULL;
static float sFieldRatio = 1.0f;

static u32 sCutIn = 0;

void Widescreen_SetCutIn(u32 flags)
{
    sCutIn = flags;
}

int Widescreen_Margin(void)
{
    return SIM_IsWidescreenActive() ? (int)((SIM_WidescreenRatio() - 1.0f) * HW_LCD_WIDTH / 2.0f + 0.5f) : 0;
}

// The field map is running with no sub-screen open (its camera exists then)
static FieldSystem *ShownFieldSystem(void)
{
    FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
    if (fieldSystem == NULL || fieldSystem->processManager == NULL || fieldSystem->processManager->child != NULL
        || !fieldSystem->runningFieldMap || fieldSystem->camera == NULL) {
        return NULL;
    }
    return fieldSystem;
}

// No weather overlay (rain, snow, sand, fog, Flash's darkness...): those are 2D and would
// only cover the 4:3 middle
static BOOL ClearWeather(FieldSystem *fieldSystem)
{
    if (fieldSystem->unk_04 == NULL || fieldSystem->unk_04->unk_0C == NULL) {
        return TRUE;
    }
    switch (ov5_021D5FE0(fieldSystem->unk_04->unk_0C)) {
    case OVERWORLD_WEATHER_CLEAR:
    case OVERWORLD_WEATHER_CLEAR_8:
    case OVERWORLD_WEATHER_CLEAR_13:
        return TRUE;
    default:
        return FALSE;
    }
}

void Widescreen_Update(void)
{
    // Battles with a painted background are wide: the 3D (the Pokemon) keeps its place in the
    // middle, the background fills the screen and the HP boxes go to its edges
    BattleBackdrop_Update();
    if (Gear_ActiveBattleSystem() != NULL && BattleBackdrop_IsShown()) {
        SIM_SetWidescreenSceneOptions(TRUE, 0);
        SIM_SetWideSprites(TRUE);
        SIM_SetWidescreenScene(TRUE);
        return;
    }

    // Other battles stay 4:3 with black bars: the backdrop is a 256-pixel picture and the bases,
    // HP boxes and text box are placed for 256 pixels, so the sides had nothing real to show
    // (they repeated the backdrop's tiles and cut the bases off at the 4:3 edges)
    FieldSystem *fieldSystem = ShownFieldSystem();
    if (fieldSystem == NULL) {
        sCutIn = 0;
    }
    SIM_SetWideSprites((sCutIn & WIDESCREEN_CUT_IN_SPRITES) ? SIM_WIDE_SPRITES_ALL
            : (sCutIn & WIDESCREEN_CUT_IN_SPRITES_SPREAD)   ? SIM_WIDE_SPRITES_SPREAD
                                                            : FALSE);
    SIM_SetWideStretchLayers((sCutIn & WIDESCREEN_CUT_IN_BG3_STRETCHED) ? 1 << 3 : 0);
    SIM_SetWidescreenSceneOptions(FALSE, (sCutIn & WIDESCREEN_CUT_IN_BG3) ? 1 << 3 : 0);
    SIM_SetWidescreenScene(Gear_ActiveBattleSystem() == NULL && fieldSystem != NULL && ClearWeather(fieldSystem));
}

static float WantedRatio(const Camera *camera)
{
    FieldSystem *fieldSystem = ShownFieldSystem();
    if (fieldSystem == NULL || camera != fieldSystem->camera || !SIM_IsWidescreenActive()) {
        return 1.0f;
    }
    return SIM_WidescreenRatio();
}

fx32 Widescreen_AspectRatio(const Camera *camera, fx32 aspectRatio)
{
    FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
    if (fieldSystem == NULL || camera != fieldSystem->camera) {
        return aspectRatio;
    }
    const float ratio = WantedRatio(camera);
    sFieldCamera = camera;
    sFieldRatio = ratio;
    return ratio == 1.0f ? aspectRatio : (fx32)((float)aspectRatio * ratio);
}

void Widescreen_BeforeFieldRender(FieldSystem *fieldSystem)
{
    Camera *camera = fieldSystem->camera;
    // Only while the field camera is the one in use: the projection is global
    if (camera == NULL || Camera_PortGetActive() != camera) {
        return;
    }
    if (sFieldCamera != camera || sFieldRatio != WantedRatio(camera)) {
        Camera_ComputeProjectionMatrix(camera->projection, camera);
    }
}
