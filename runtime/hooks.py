# SPDX-License-Identifier: MIT
"""Melee v1.02 presentation bindings; reusable hook machinery lives in gcnllr."""
from native_hook_codegen import wrap_bodies


def scope(begin):
    return (
        f"    extern u32 {begin}(DrNativeCpu*, u32);\n"
        f"    const u32 melee_view_token = {begin}(cpu, cpu->gpr[3]);",
        "extern void dr_native_ui_view_end(DrNativeCpu*, u32); "
        "dr_native_ui_view_end(cpu, melee_view_token);",
    )


def after_dol(output, profile, options):
    wrap_bodies(output, {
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
    })


def after_rel(output, original, profile):
    pass
