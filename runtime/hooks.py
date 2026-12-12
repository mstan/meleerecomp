# SPDX-License-Identifier: MIT
"""Melee v1.02 title bindings; reusable hook machinery lives in gcnllr."""
from native_hook_codegen import wrap_bodies
from pathlib import Path
import runpy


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
    stage_hooks = runpy.run_path(str(Path(__file__).with_name("stage_hooks.py")))["stage_hooks"]

    def call(name):
        return (f"    extern void melee_roster_{name}(DrNativeCpu*);\n"
                f"    if (!cpu->continue_pc) melee_roster_{name}(cpu);", "")

    def hand(port):
        return (
            "    extern u32 melee_hand_input(DrNativeCpu*,u32,u32);\n"
            f"    const u32 previous_pad = cpu->continue_pc ? 0 : melee_hand_input(cpu,cpu->gpr[3],{port});",
            "extern void melee_hand_restore(DrNativeCpu*,u32,u32); "
            f"if (previous_pad) melee_hand_restore(cpu,previous_pad,{port});")

    wrap_bodies(output, {
        **stage_hooks(),
        # Ground_801C5878 must pick and load a trophy for stage_info.x6E4.
        # In VS it would store -1, leaving one of the three drops model-less.
        "0x8016B498": ("", "extern int melee_stage_vs_snag(DrNativeCpu*); "
                       "if (cpu->lr == 0x801C5894u && melee_stage_vs_snag(cpu)) cpu->gpr[3] = 1;"),
        # Only suppress grFigureGet's award and 1P completion branch. Keep
        # the original item renderer, basket collisions and VS match rules.
        "0x80219C50": ("", "extern int melee_stage_vs_snag(DrNativeCpu*); "
                       "if (cpu->lr == 0x80219A5Cu && melee_stage_vs_snag(cpu)) cpu->gpr[3] = 0;"),
        "0x8022DD38": call("gallery"),
        "0x8026688C": call("enter"),
        "0x802669F4": call("frame"),
        # Borrow the menu's stock SIS label during a draw only. Preserve
        # the original buffer for name tags and the following frame.
        "0x803A84BC": (
            "    extern u32 melee_roster_label(DrNativeCpu*,u32);\n"
            "    const u32 label=cpu->continue_pc ? 0 : melee_roster_label(cpu,cpu->gpr[3]);",
            "extern void melee_label_restore(DrNativeCpu*,u32); "
            "if(label)melee_label_restore(cpu,label);"),
        "0x80168C5C": (
            "    extern int melee_roster_bonus_sound(void);\n"
            "    if(!cpu->continue_pc && melee_roster_bonus_sound())return;", ""),
        "0x80266D70": call("leave"),
        "0x80150894": hand(2),
        "0x80156AD8": hand(3),
        # Bosses have no results models or permanent VS stat slots.
        "0x801B15C8": ("    extern int melee_roster_result(DrNativeCpu*);\n"
                       "    if (!cpu->continue_pc && melee_roster_result(cpu)) return;", ""),
        "0x801B14A0": call("return"),
        "0x801A55EC": call("reset"),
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
