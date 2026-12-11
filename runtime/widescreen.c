/* SPDX-License-Identifier: MIT */
/* GALE01 revision 2 camera/HUD bindings, derived from the pinned decomp's
 * layouts. Presentation only: never alter gameplay camera bounds or timing. */
#include "backend/native_function_abi.h"
#include "gcnllr/native_ui_view.h"
#include <math.h>

enum {
    CURRENT_COBJ = 0x804d765c,
    RENDER_PASS = 0x804d76c0,
    HUD = 0x804a0fd8,
    NAMETAG_GOBJ = 0x804d6d68,
    FLASH_CAMERA_GOBJ = 0x8043369c,
    MAGNIFY = 0x804a1de0,
    GOBJ_OBJECT = 0x28,
    JOBJ_TRANSLATE = 0x38,
};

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

static int is_screen(DrNativeCpu* cpu, u32 cobj) {
    if (!valid(cpu, cobj, 0x54)) return 0;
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

/* Original camera-space X position expressed in whole-EFB normalized space.
 * This holds each HUD panel's anchor while its contents keep their proportions. */
static float anchor(DrNativeCpu* cpu, u32 cobj, u32 position) {
    float v[3], eye[3];
    for (u32 i = 0; i != 3; ++i) v[i] = number(cpu, position + i * 4);
    for (u32 row = 0; row != 3; ++row) {
        eye[row] = number(cpu, cobj + 0x54 + row * 16 + 12);
        for (u32 i = 0; i != 3; ++i)
            eye[row] += number(cpu, cobj + 0x54 + row * 16 + i * 4) * v[i];
    }
    float x = 0.f;
    const u32 type = dr_native_load8(cpu, cobj + 0x50, cpu->work);
    if (type == 1 && eye[2] < -0.0001f) {
        const float tangent = tanf(number(cpu, cobj + 0x40) * 0.00872664626f);
        const float aspect = number(cpu, cobj + 0x44);
        if (tangent > 0.f && aspect > 0.f) x = eye[0] / (-eye[2] * tangent * aspect);
    } else if (type == 3) {
        const float left = number(cpu, cobj + 0x48), right = number(cpu, cobj + 0x4c);
        if (right > left) x = (2.f * eye[0] - right - left) / (right - left);
    }
    return isfinite(x) ? fmaxf(-1.f, fminf(1.f, x)) : 0.f;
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
    /* Magnifier images remain square; their roots follow the display edge. */
    for (u32 i = 0; i != 6; ++i)
        if (camera(cpu,word(cpu,MAGNIFY+0x14+i*0x10)) == jobj) anchored = 1;
    return dr_native_ui_view_begin(cpu, expansion(), anchored ? anchor(cpu, cobj, position) : 0.f);
}
