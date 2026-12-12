# SPDX-License-Identifier: MIT
"""Melee v1.02 title bindings; reusable hook machinery lives in gcnllr."""
from native_hook_codegen import wrap_bodies


def scope(begin):
    return (
        f"    extern u32 {begin}(DrNativeCpu*, u32);\n"
        f"    const u32 melee_view_token = {begin}(cpu, cpu->gpr[3]);",
        "extern void dr_native_ui_view_end(DrNativeCpu*, u32); "
        "dr_native_ui_view_end(cpu, melee_view_token);",
    )


def selection_access(mod_id, callers):
    # At a normal return the original function has restored LR. Restrict the
    # override to selection callers, leaving progression and save queries alone.
    matches = " || ".join(f"cpu->lr == 0x{pc:08X}u" for pc in callers)
    return ("", "extern int gcnllr_title_mod_enabled(const char*); "
            f'if (({matches}) && gcnllr_title_mod_enabled("{mod_id}")) cpu->gpr[3] = 1;')


def after_dol(output, profile, options):
    wrap_bodies(output, {
        # gm_IsCKindUnlocked: mncharsel layout, portraits, restored selections
        # and tournament picks. Do not fake the all-unlocked achievement.
        "0x80164840": selection_access("title.all-fighters", (
            0x802645FC, 0x80264808, 0x80264AD4, 0x80264EC4,
            0x80193790, 0x8019E248, 0x8019E384)),
        # gm_80164430: mnStageSel, RandomStageSwitch eligibility and tournament.
        # gm_IsStageUnlocked actually reads the player's random-stage preferences.
        "0x80164430": selection_access("title.all-vs-stages", (
            0x8025AD7C, 0x80164368, 0x8018F4C0)),
        # Use the completed matrix at the actual GPU upload boundary.
        "0x803412BC": (
            "    extern void melee_widescreen_projection_upload(DrNativeCpu*, u32, u32);\n"
            "    if (!cpu->continue_pc) melee_widescreen_projection_upload(cpu, cpu->gpr[3], cpu->gpr[4]);", ""),
        # Camera clears are quads sized from the original camera fields.
        "0x80374AA0": (
            "    extern void melee_widescreen_erase(DrNativeCpu*);\n"
            "    if (!cpu->continue_pc) melee_widescreen_erase(cpu);", ""),
        # Camera's draw traversal and individual HUD model roots.
        "0x80390ED0": scope("melee_widescreen_camera_begin"),
        "0x80368608": scope("melee_widescreen_camera_begin"),
        # Transparent joints are drawn later by the camera's sorted Z list.
        "0x803743B8": scope("melee_widescreen_joint_begin"),
        # ifMagnify_802FB73C(player, dir, out): the gameplay edge stays; a
        # bubble outside the wide picture takes the wide rectangle's height.
        # A continuation re-entry has no arguments and changes nothing.
        "0x802FB73C": (
            "    const u32 melee_edge_dir = cpu->continue_pc ? 0 : cpu->gpr[4];\n"
            "    const u32 melee_edge_out = cpu->continue_pc ? 0 : cpu->gpr[5];",
            "extern void melee_widescreen_magnify_edge(DrNativeCpu*, u32, u32); "
            "melee_widescreen_magnify_edge(cpu, melee_edge_dir, melee_edge_out);"),
        # ftLib_UpdateScreenVisibility(gobj): only its draw/cull result widens.
        # A continuation re-entry keeps the fighter in r31 (nonvolatile 17).
        "0x80086A8C": (
            "    const u32 melee_visibility_gobj = cpu->continue_pc ? 0 : cpu->gpr[3];\n"
            "    const u32 melee_visibility_fighter = cpu->continue_pc ? cpu->nonvolatile_gpr[17] : 0;",
            "extern void melee_widescreen_fighter_visibility(DrNativeCpu*, u32, u32); "
            "melee_widescreen_fighter_visibility(cpu, melee_visibility_gobj, melee_visibility_fighter);"),
    })


def after_rel(output, original, profile):
    pass
