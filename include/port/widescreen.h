#ifndef POKEPLATINUM_PORT_WIDESCREEN_H
#define POKEPLATINUM_PORT_WIDESCREEN_H

// Widescreen overworld (experimental: Settings > Display > Widescreen, libntr's setting).
// While the field map is shown in clear weather, libntr draws the 3D scene as wide as the
// top display and the field camera's projection is widened to match, so more of the map
// shows on the sides. The 2D layers (text boxes, menus, the location banner) stay 4:3 in
// the middle. Weather and Flash's darkness are 2D overlays that would only cover the
// middle, so those scenes stay 4:3, as do menus and other screens off the field map.
//
// Battles without a painted background (port/battle_backdrop.h) stay 4:3 (black bars at the
// sides): their backdrop is a 256-pixel picture and the bases and HP boxes are placed for 256
// pixels, so there's nothing real to show at the sides.

#include <nitro/types.h>

#include "field/field_system_decl.h"

#include "camera.h"

#ifdef __cplusplus
extern "C" {
#endif

// Once per main loop iteration: tells libntr whether this scene may be wide
void Widescreen_Update(void);

// Camera_ComputeProjectionMatrix: the aspect ratio to project the camera with
fx32 Widescreen_AspectRatio(const Camera *camera, fx32 aspectRatio);

// The cut-in before a battle (overlay005's encounter effects), drawn over the wide field map
// until the map is gone: BG3 goes on at the sides (a banner that scrolls) or is stretched over
// them (black shapes that fill the screen); the sprites may go there, as they are or with their
// places spread over the whole width
#define WIDESCREEN_CUT_IN_BG3            (1 << 0)
#define WIDESCREEN_CUT_IN_BG3_STRETCHED  (1 << 1)
#define WIDESCREEN_CUT_IN_SPRITES        (1 << 2)
#define WIDESCREEN_CUT_IN_SPRITES_SPREAD (1 << 3)
void Widescreen_SetCutIn(u32 flags);

// How far the scene goes on past the DS screen's left and right edges now, in its pixels
int Widescreen_Margin(void);

// The field map's 3D rendering is about to start: widens or narrows the field camera's
// projection when libntr's wide state changed
void Widescreen_BeforeFieldRender(FieldSystem *fieldSystem);

#ifdef __cplusplus
}
#endif

#endif // POKEPLATINUM_PORT_WIDESCREEN_H
