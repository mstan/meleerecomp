/* SPDX-License-Identifier: MIT */
/* GALE01 revision 2 camera/HUD bindings, derived from the pinned decomp's
 * layouts. Presentation only: never alter gameplay camera bounds or timing. */
#include "backend/native_function_abi.h"
#include "gcnllr/native_ui_view.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    CURRENT_COBJ = 0x804d765c,
    CURRENT_CAMERA_GOBJ = 0x804d7818,
    RENDER_PASS = 0x804d76c0,
    HUD = 0x804a0fd8,
    NAMETAG_GOBJ = 0x804d6d68,
    FLASH_CAMERA_GOBJ = 0x8043369c,
    MAGNIFY = 0x804a1de0,
    GOBJ_OBJECT = 0x28,
    GOBJ_USER_DATA = 0x2c,
    JOBJ_TRANSLATE = 0x38,
    /* ifMagnify_804A1DE0.player[6]: gobj, arrow jobj, image, state (0x10). */
    MAGNIFY_PLAYERS = MAGNIFY + 0x14,
    MAGNIFY_SLOTS = 6,
    /* un_804A1F10 (if_2FD9.c, "Stc_rarwmdls"): edge arrows of human players
     * beside the left/right screen edge. gobjs +0x04, kind +0x28 (0 hidden,
     * 1 left, 2 right), player slot +0x2c; four of each. */
    EDGE_ARROWS = 0x804a1f10,
    EDGE_ARROW_SLOTS = 4,
    /* player_slots (StaticPlayer, 0xe90): transformed[] +0x0c, entity[] +0xb0. */
    PLAYER_SLOTS = 0x80453080,
    STATIC_PLAYER_SIZE = 0xe90,
    /* Fighter: x890_cameraBox (CmSubject*), x2188 screen position (S32Vec2). */
    FIGHTER_CAMERA_BOX = 0x890,
    FIGHTER_SCREEN = 0x2188,
    /* CmSubject: bone_pos (Vec3), ext.v.z (forward extent). */
    SUBJECT_BONE = 0x1c,
    SUBJECT_FORWARD = 0x3c,
    /* HSD_CObj fields; HSD_WObj position. */
    COBJ_SCISSOR = 0x1c,
    COBJ_EYE = 0x24,
    COBJ_INTEREST = 0x28,
    COBJ_FOV = 0x40,
    COBJ_ASPECT = 0x44,
    COBJ_TYPE = 0x50,
    COBJ_VIEW = 0x54,
    WOBJ_POSITION = 0x0c,
};

/* ifMagnify_802FB73C clamps the direction to this rectangle (4:3 pixels from
 * the screen centre); ifMagnify_802FB8C0 converts it to HUD units. */
static const float MAGNIFY_EDGE_X = 252.70001f, MAGNIFY_EDGE_Y = 162.7f;
static const float MAGNIFY_HUD_X = 0.09125f;

static int valid(DrNativeCpu* cpu, u32 p, u32 size) {
    (void)cpu;
    /* mem1_size bounds the optional direct view, and may be zero when guest
     * aliases require ordered callbacks. It is not the guest RAM capacity.
     * Melee's GameCube MEM1 has 24 MiB through cached and uncached mirrors. */
    const u32 capacity = 0x01800000u;
    const u32 offset = p & 0x3fffffff;
    const u32 region = p & 0xfe000000u;
    return (region == 0x80000000u || region == 0xc0000000u) &&
        size <= capacity && offset <= capacity - size;
}

static u32 word(DrNativeCpu* cpu, u32 p) {
    return valid(cpu, p, 4) ? dr_native_load32(cpu, p, cpu->work) : 0;
}

static float number(DrNativeCpu* cpu, u32 p) {
    u32 bits = word(cpu, p);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static u32 camera(DrNativeCpu* cpu, u32 gobj) {
    return valid(cpu, gobj, GOBJ_OBJECT + 4) ? word(cpu, gobj + GOBJ_OBJECT) : 0;
}

static int is_hud(DrNativeCpu* cpu, u32 cobj) {
    const u32 gobj = word(cpu, HUD);
    return cobj && word(cpu,gobj+0x1c) == 0x802f36b8u && cobj == camera(cpu,gobj);
}

static int is_ui(DrNativeCpu* cpu, u32 cobj) {
    return is_hud(cpu, cobj) ||
        (cobj && cobj == camera(cpu, word(cpu, NAMETAG_GOBJ))) ||
        (valid(cpu, cobj, 0x54) && dr_native_load8(cpu, cobj + 0x50, cpu->work) == 3);
}

static float expansion(void) {
    float ratio = dr_native_ui_view_pixel_aspect(640, 480);
    return isfinite(ratio) && ratio > 0 ? ratio : 1.f;
}

/* ifMagnify_802FBBDC draws each zoomed fighter through its own small
 * orthographic camera into the top-left EFB corner and copies that into the
 * bubble texture. It is the camera GObj whose GXLinkMax callback is running
 * (HSD_GObj_80390FC0 publishes it). The render pass does not identify it: it
 * is SCREEN until a frame's first shadow, and a UI scope there would move the
 * fighter's raster out of the copied corner, leaving only the erase colour. */
static int is_magnifier_render(DrNativeCpu* cpu, u32 cobj) {
    const u32 gobj = word(cpu, CURRENT_CAMERA_GOBJ);
    return cobj && word(cpu, gobj + 0x1c) == 0x802fbbdcu && cobj == camera(cpu, gobj);
}

static int is_screen(DrNativeCpu* cpu, u32 cobj) {
    if (!valid(cpu, cobj, 0x54) || is_magnifier_render(cpu, cobj)) return 0;
    if (word(cpu, RENDER_PASS) != 3) return 1;
    /* HSD_Init_803755A8 deliberately does not restore the render-pass flag.
     * After shadows it therefore remains OFFSCREEN for the full-size world,
     * HUD and name tags too. Their viewport distinguishes them from the small
     * shadow render targets without changing the game's render-pass state. */
    return number(cpu, cobj + 0x0c) == 0.f &&
        number(cpu, cobj + 0x10) == 640.f &&
        number(cpu, cobj + 0x14) == 0.f &&
        number(cpu, cobj + 0x18) == 480.f;
}

static float world_expansion(DrNativeCpu* cpu) {
    const u32 cobj = word(cpu, CURRENT_COBJ);
    if (!is_screen(cpu, cobj) || is_ui(cpu, cobj) ||
        cobj == camera(cpu, word(cpu, FLASH_CAMERA_GOBJ))) return 1.f;
    return expansion();
}

void melee_widescreen_projection_upload(DrNativeCpu* cpu, u32 matrix, u32 type) {
    /* Change the completed drawing matrix, after register publication and any
     * floating-point service. Persistent camera/gameplay fields stay original. */
    const float ratio = world_expansion(cpu);
    if (type!=0 || ratio == 1.f || !valid(cpu,matrix,64)) return;
    for (u32 i=0;i<4;++i) {
        const float value=number(cpu,matrix+i*4)/ratio;
        u32 bits;memcpy(&bits,&value,4);
        dr_native_store32(cpu,matrix+i*4,bits,cpu->work);
    }
}

void melee_widescreen_erase(DrNativeCpu* cpu) {
    /* HSD_CObjEraseScreen constructs its clear quad from the unchanged
     * camera aspect/frustum. Match the widened drawing projection, including
     * the solid sky colour behind finite stage scenery. Only the two X
     * arguments to HSD_EraseRect change; viewport, depth and colour stay intact.
     * UI and offscreen cameras use their original projection and clear. */
    const float ratio = world_expansion(cpu);
    cpu->fpr[3].lane[0] *= ratio;
    cpu->fpr[4].lane[0] *= ratio;
}

u32 melee_widescreen_camera_begin(DrNativeCpu* cpu, u32 unused) {
    (void)unused;
    const u32 cobj = word(cpu, CURRENT_COBJ);
    const float ratio = is_screen(cpu, cobj) && is_ui(cpu, cobj)
        ? expansion() : 1.f;
    return dr_native_ui_view_begin(cpu, ratio, 0.f);
}

/* Camera-space position of a model-space point through cobj's view matrix. */
static void view_point(DrNativeCpu* cpu, u32 cobj, const float v[3], float eye[3]) {
    for (u32 row = 0; row != 3; ++row) {
        eye[row] = number(cpu, cobj + COBJ_VIEW + row * 16 + 12);
        for (u32 i = 0; i != 3; ++i)
            eye[row] += number(cpu, cobj + COBJ_VIEW + row * 16 + i * 4) * v[i];
    }
}

/* A point in whole-EFB normalized device coordinates (+y up), unclamped.
 * Perspective (1) and orthographic (3) cameras, as the HUD cameras use.
 * Returns bit 0 when x is valid and bit 1 when y is valid. */
enum { NDC_X = 1, NDC_Y = 2, NDC_XY = 3 };
static int ndc_point(DrNativeCpu* cpu, u32 cobj, const float v[3], float* x, float* y) {
    float eye[3];
    int valid_axes = 0;
    view_point(cpu, cobj, v, eye);
    const u32 type = dr_native_load8(cpu, cobj + COBJ_TYPE, cpu->work);
    if (type == 1 && eye[2] < -0.0001f) {
        const float tangent = tanf(number(cpu, cobj + COBJ_FOV) * 0.00872664626f);
        const float aspect = number(cpu, cobj + COBJ_ASPECT);
        if (tangent > 0.f && aspect > 0.f) {
            *x = eye[0] / (-eye[2] * tangent * aspect);
            *y = eye[1] / (-eye[2] * tangent);
            valid_axes = NDC_XY;
        }
    } else if (type == 3) {
        const float top = number(cpu, cobj + 0x40), bottom = number(cpu, cobj + 0x44);
        const float left = number(cpu, cobj + 0x48), right = number(cpu, cobj + 0x4c);
        if (right > left) {
            *x = (2.f * eye[0] - right - left) / (right - left);
            valid_axes |= NDC_X;
        }
        if (top != bottom) {
            *y = (2.f * eye[1] - top - bottom) / (top - bottom);
            valid_axes |= NDC_Y;
        }
    }
    if ((valid_axes & NDC_X) && !isfinite(*x)) valid_axes &= ~NDC_X;
    if ((valid_axes & NDC_Y) && !isfinite(*y)) valid_axes &= ~NDC_Y;
    return valid_axes;
}

/* Original camera-space X position expressed in whole-EFB normalized space.
 * This holds each HUD panel's anchor while its contents keep their proportions. */
static float anchor(DrNativeCpu* cpu, u32 cobj, u32 position) {
    float v[3], x = 0.f, y = 0.f;
    for (u32 i = 0; i != 3; ++i) v[i] = number(cpu, position + i * 4);
    if (!(ndc_point(cpu, cobj, v, &x, &y) & NDC_X)) return 0.f;
    return fmaxf(-1.f, fminf(1.f, x));
}

/* ── Off-screen magnifier and edge arrows ────────────────────────────────
 * The game decides "off-screen" from the fighter's camera-subject bone
 * projected through the 4:3 match camera (ftLib_UpdateScreenVisibility ->
 * Camera_80030BBC, Fighter x221F_b0 and x2188). That flag feeds gameplay:
 * ifMagnify_802FBBDC turns it into the magnifier state that off-screen
 * damage, results bonuses and the edge record read (fighter.c, plbonuslib.c,
 * pltrick.c), and ifMagnify_802FB73C stores the edge from the 4:3 clamp. All
 * of that stays exactly as on a 4:3 console. Only the drawing follows the
 * wider picture: a fighter inside it has no bubble or edge arrow, and a
 * bubble outside it sits on the same ray at the wide edge with the original
 * margin. Every value derives from the per-field pixel aspect. */

/* The 4:3 screen-space offset (pixels from the centre, +y up) the game uses
 * for this player: ifMagnify_802FB8C0 reads x2188 through ftLib_GetScreenPos. */
static int fighter_offset(DrNativeCpu* cpu, u32 slot, float* dx, float* dy) {
    if (slot >= MAGNIFY_SLOTS) return 0;
    const u32 player = PLAYER_SLOTS + slot * STATIC_PLAYER_SIZE;
    const u32 index = dr_native_load8(cpu, player + 0x0c, cpu->work);
    if (index > 1) return 0;
    const u32 gobj = word(cpu, player + 0xb0 + index * 4);
    if (!valid(cpu, gobj, GOBJ_USER_DATA + 4)) return 0;
    const u32 fighter = word(cpu, gobj + GOBJ_USER_DATA);
    if (!valid(cpu, fighter, FIGHTER_SCREEN + 8)) return 0;
    *dx = (float)(s32)word(cpu, fighter + FIGHTER_SCREEN) - 320.f;
    *dy = -((float)(s32)word(cpu, fighter + FIGHTER_SCREEN + 4) - 240.f);
    return 1;
}

/* Camera_80030BBC's scissor test against the 640x480 screen, widened by the
 * pixel aspect: px in [0, 640) and py in [0, 480) become this rectangle. */
static int inside_picture(float dx, float dy, float ratio) {
    return dx >= -320.f * ratio && dx < 320.f * ratio && dy > -240.f && dy <= 240.f;
}

/* HUD NDC per magnifier edge pixel along x, measured through the HUD camera
 * at the root's own depth (the bubble roots sit on one plane). */
static int magnify_scale(DrNativeCpu* cpu, u32 cobj, const float root[3], float* scale) {
    float a[3] = {0.f, root[1], root[2]}, b[3] = {MAGNIFY_HUD_X * MAGNIFY_EDGE_X, root[1], root[2]};
    float ax, ay, bx, by;
    if (!(ndc_point(cpu, cobj, a, &ax, &ay) & NDC_X) || !(ndc_point(cpu, cobj, b, &bx, &by) & NDC_X)) return 0;
    *scale = (bx - ax) / MAGNIFY_EDGE_X;
    return isfinite(*scale) && *scale > 0.f;
}

/* ifMagnify_802FB73C against the wide picture's rectangle: the same vertical
 * limit and the same physical margin from the side edges. Returns nonzero
 * when the bubble sits on a side edge (the game's edges 2 and 4). */
static int magnify_edge(float dx, float dy, float ratio, float scale, float* ex, float* ey) {
    const float limit_x = fmaxf(0.f, MAGNIFY_EDGE_X + (ratio - 1.f) / scale);
    const float limit_y = MAGNIFY_EDGE_Y;
    if (dx == 0.f || limit_x == 0.f || fabsf(dy / dx) > limit_y / limit_x) {
        *ey = dy > 0.f ? limit_y : -limit_y;
        *ex = dx == 0.f ? 0.f : fmaxf(-limit_x, fminf(limit_x, *ey * dx / dy));
        return 0;
    }
    *ex = dx > 0.f ? limit_x : -limit_x;
    *ey = fmaxf(-limit_y, fminf(limit_y, *ex * dy / dx));
    return 1;
}

/* A scope whose geometry and scissor land entirely beyond the right edge:
 * x' = a(1-s) + s*x = 2 + 2s + s*x >= 2 + s for x in [-1, 1]. */
static u32 hidden_scope(DrNativeCpu* cpu, float ratio) {
    const float s = 1.f / ratio;
    return dr_native_ui_view_begin(cpu, ratio, (2.f + 2.f * s) / (1.f - s));
}

/* ifMagnify_802FB73C exit (inside ifMagnify_802FB8C0 under the HUD camera):
 * the edge it stored for gameplay stays; the vertical position of a bubble
 * outside the wide picture moves to the wide rectangle. Its horizontal
 * position follows at draw time (melee_widescreen_joint_begin), because the
 * HUD scissor travels with the drawing transform. */
void melee_widescreen_magnify_edge(DrNativeCpu* cpu, u32 dir, u32 out) {
    const float ratio = expansion();
    const u32 cobj = word(cpu, CURRENT_COBJ);
    if (ratio == 1.f || cpu->resume || !valid(cpu, dir, 8) || !valid(cpu, out, 8) ||
        !is_screen(cpu, cobj) || !is_hud(cpu, cobj)) return;
    const float dx = number(cpu, dir), dy = number(cpu, dir + 4);
    if (!isfinite(dx) || !isfinite(dy) || inside_picture(dx, dy, ratio)) return;
    float scale, ex, ey;
    const float plane[3] = {0.f, 0.f, 0.f};
    if (!magnify_scale(cpu, cobj, plane, &scale)) return;
    magnify_edge(dx, dy, ratio, scale, &ex, &ey);
    u32 bits;
    memcpy(&bits, &ey, 4);
    dr_native_store32(cpu, out + 4, bits, cpu->work);
}

/* Draw-time placement of one magnifier bubble root. */
static u32 magnify_scope(DrNativeCpu* cpu, u32 cobj, u32 slot, u32 position) {
    const float ratio = expansion();
    float dx, dy, root[3], x, y, scale, ex, ey, target, unused;
    if (ratio == 1.f || !fighter_offset(cpu, slot, &dx, &dy))
        return dr_native_ui_view_begin(cpu, ratio, anchor(cpu, cobj, position));
    if (inside_picture(dx, dy, ratio)) return hidden_scope(cpu, ratio);
    for (u32 i = 0; i != 3; ++i) root[i] = number(cpu, position + i * 4);
    if (!(ndc_point(cpu, cobj, root, &x, &y) & NDC_X) || !magnify_scale(cpu, cobj, root, &scale))
        return dr_native_ui_view_begin(cpu, ratio, anchor(cpu, cobj, position));
    magnify_edge(dx, dy, ratio, scale, &ex, &ey);
    const float wide[3] = {MAGNIFY_HUD_X * ex, root[1], root[2]};
    if (!(ndc_point(cpu, cobj, wide, &target, &unused) & NDC_X))
        return dr_native_ui_view_begin(cpu, ratio, anchor(cpu, cobj, position));
    /* Squeezed about a, the root lands at the wide target squeezed about the
     * centre: a + (x - a)s = s*target. */
    const float s = 1.f / ratio;
    return dr_native_ui_view_begin(cpu, ratio, s * (target - x) / (1.f - s));
}

/* Draw-time placement of one edge arrow root (fn_802FDA78 sets it beside the
 * left or right edge for a bubble on edge 2 or 4). Squeezed about that edge,
 * it keeps its physical margin from it, as a side-edge bubble does (the
 * bubble's anchor below reduces to the same edge). It is hidden while its
 * fighter is inside the wide picture or the fighter's bubble sits on the wide
 * top or bottom edge. The game's request, ordering and sound stay unchanged. */
static u32 edge_arrow_scope(DrNativeCpu* cpu, u32 cobj, u32 index, u32 position) {
    const float ratio = expansion();
    const u32 kind = dr_native_load8(cpu, EDGE_ARROWS + 0x28 + index, cpu->work);
    const u32 slot = dr_native_load8(cpu, EDGE_ARROWS + 0x2c + index, cpu->work);
    const float plane[3] = {0.f, 0.f, 0.f};
    float dx, dy, scale, ex, ey;
    if (ratio != 1.f && kind != 0 && fighter_offset(cpu, slot, &dx, &dy) &&
        (inside_picture(dx, dy, ratio) ||
         (magnify_scale(cpu, cobj, plane, &scale) && !magnify_edge(dx, dy, ratio, scale, &ex, &ey))))
        return hidden_scope(cpu, ratio);
    if (kind == 1 || kind == 2) return dr_native_ui_view_begin(cpu, ratio, kind == 1 ? -1.f : 1.f);
    return dr_native_ui_view_begin(cpu, ratio, anchor(cpu, cobj, position));
}

/* ftLib_UpdateScreenVisibility exit. A false result culls the fighter model
 * from the match camera (ftDrawCommon_80080C28) when Camera_80030CFC finds
 * its camera subject (bone, forward extent + 15) outside the 4:3 scissor.
 * Repeat that test against the wider picture and draw a fighter it reaches.
 * x221F_b0 and x2188, which the game reads, are never changed. */
void melee_widescreen_fighter_visibility(DrNativeCpu* cpu, u32 gobj, u32 fighter) {
    const float ratio = expansion();
    const u32 cobj = word(cpu, CURRENT_COBJ);
    if (cpu->resume || cpu->gpr[3] != 0 || !(ratio > 1.f) ||
        !valid(cpu, cobj, COBJ_VIEW + 48) || dr_native_load8(cpu, cobj + COBJ_TYPE, cpu->work) != 1) return;
    if (!fighter && valid(cpu, gobj, GOBJ_USER_DATA + 4)) fighter = word(cpu, gobj + GOBJ_USER_DATA);
    if (!valid(cpu, fighter, FIGHTER_CAMERA_BOX + 4)) return;
    const u32 subject = word(cpu, fighter + FIGHTER_CAMERA_BOX);
    const u32 eye_wobj = word(cpu, cobj + COBJ_EYE), interest_wobj = word(cpu, cobj + COBJ_INTEREST);
    if (!valid(cpu, subject, SUBJECT_FORWARD + 4) || !valid(cpu, eye_wobj, WOBJ_POSITION + 12) ||
        !valid(cpu, interest_wobj, WOBJ_POSITION + 12)) return;
    float bone[3], eye[3], interest[3], axis[3], offset[3], closest[3];
    for (u32 i = 0; i != 3; ++i) {
        bone[i] = number(cpu, subject + SUBJECT_BONE + i * 4);
        eye[i] = number(cpu, eye_wobj + WOBJ_POSITION + i * 4);
        interest[i] = number(cpu, interest_wobj + WOBJ_POSITION + i * 4);
        axis[i] = eye[i] - interest[i];
        offset[i] = bone[i] - interest[i];
    }
    /* lbVector_8000E838: the closest point of the view axis to the bone. */
    const float length = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
    const float along = length < 1e-5f ? 0.f :
        (axis[0] * offset[0] + axis[1] * offset[1] + axis[2] * offset[2]) / length;
    float toward[3], distance = 0.f;
    for (u32 i = 0; i != 3; ++i) {
        closest[i] = interest[i] + axis[i] * along;
        toward[i] = closest[i] - bone[i];
        distance += toward[i] * toward[i];
    }
    distance = sqrtf(distance);
    const float range = number(cpu, subject + SUBJECT_FORWARD) + 15.f;
    if (!isfinite(distance) || !isfinite(range) || distance < range || distance == 0.f) return;
    float point[3], view[3];
    for (u32 i = 0; i != 3; ++i) point[i] = bone[i] + toward[i] / distance * range;
    /* lbVector_WorldToScreen: points at or behind the near limit move in front. */
    view_point(cpu, cobj, point, view);
    if (view[2] > -0.01f) {
        const float shift = -view[2] - 0.01f;
        for (u32 i = 0; i != 3; ++i) point[i] += number(cpu, cobj + COBJ_VIEW + 32 + i * 4) * shift;
        view_point(cpu, cobj, point, view);
    }
    const float tangent = tanf(number(cpu, cobj + COBJ_FOV) * 0.00872664626f);
    const float aspect = number(cpu, cobj + COBJ_ASPECT);
    if (!(tangent > 0.f) || !(aspect > 0.f) || !(view[2] < 0.f)) return;
    const float x = view[0] / (-view[2] * tangent * aspect), y = view[1] / (-view[2] * tangent);
    const float left = number(cpu, cobj + 0x0c), right = number(cpu, cobj + 0x10);
    const float top = number(cpu, cobj + 0x14), bottom = number(cpu, cobj + 0x18);
    const float px = left + (right - left) * 0.5f * (1.f + x), py = top + (bottom - top) * 0.5f * (1.f - y);
    const float scissor_left = (float)dr_native_load16(cpu, cobj + COBJ_SCISSOR, cpu->work);
    const float scissor_right = (float)dr_native_load16(cpu, cobj + COBJ_SCISSOR + 2, cpu->work);
    const float scissor_top = (float)dr_native_load16(cpu, cobj + COBJ_SCISSOR + 4, cpu->work);
    const float scissor_bottom = (float)dr_native_load16(cpu, cobj + COBJ_SCISSOR + 6, cpu->work);
    const float centre = 0.5f * (scissor_left + scissor_right), half = 0.5f * (scissor_right - scissor_left);
    if (isfinite(px) && isfinite(py) && px >= centre - half * ratio && px < centre + half * ratio &&
        py >= scissor_top && py < scissor_bottom)
        cpu->gpr[3] = 1;
}

u32 melee_widescreen_joint_begin(DrNativeCpu* cpu, u32 jobj) {
    const u32 cobj = word(cpu, CURRENT_COBJ);
    /* A sorted draw receives a child joint rather than its owning GObj.
     * Keep the entire original HUD hierarchy on its common root anchor. */
    for (unsigned i=0;i<64 && valid(cpu,jobj,0x44);++i) {
        const u32 parent=word(cpu,jobj+0x0c);
        if(!valid(cpu,parent,0x44) || parent==jobj)break;
        jobj=parent;
    }
    if (!is_screen(cpu, cobj) || !is_hud(cpu, cobj) ||
        !valid(cpu, jobj, JOBJ_TRANSLATE + 12))
        return dr_native_ui_view_begin(cpu, is_ui(cpu, cobj) && is_screen(cpu, cobj)
            ? expansion() : 1.f, 0.f);
    const u32 position = jobj + JOBJ_TRANSLATE;
    const float x = number(cpu, position), y = number(cpu, position + 4);
    int anchored = 0;
    /* Timer and six supported HUD slots (including team/extra fighter modes). */
    for (u32 i = 0; i != 7; ++i) {
        const u32 p = HUD + 0x0c + i * 12;
        if (fabsf(x - number(cpu, p)) < 3.f && fabsf(y - number(cpu, p + 4)) < 3.f)
            anchored = 1;
    }
    /* Magnifier bubbles stay square and follow the wide picture's edge, or
     * are hidden while their fighter is inside it. */
    for (u32 i = 0; i != MAGNIFY_SLOTS; ++i)
        if (camera(cpu, word(cpu, MAGNIFY_PLAYERS + i * 0x10)) == jobj)
            return magnify_scope(cpu, cobj, i, position);
    /* Edge arrows hold their side of the display, as the HUD panels do. */
    for (u32 i = 0; i != EDGE_ARROW_SLOTS; ++i)
        if (camera(cpu, word(cpu, EDGE_ARROWS + 0x04 + i * 4)) == jobj)
            return edge_arrow_scope(cpu, cobj, i, position);
    return dr_native_ui_view_begin(cpu, expansion(), anchored ? anchor(cpu, cobj, position) : 0.f);
}

#include "extra_roster.inc"
