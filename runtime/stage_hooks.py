# SPDX-License-Identifier: MIT
"""GALE01 v1.02 VS stage-select scene and stage marker bindings."""


def _scene(callback):
    return (f"    extern void melee_stage_{callback}(DrNativeCpu*);\n"
            f"    if (!cpu->continue_pc) melee_stage_{callback}(cpu);", "")


def _object(callback):
    return (f"    extern void melee_stage_{callback}(DrNativeCpu*, u32);\n"
            f"    if (!cpu->continue_pc) melee_stage_{callback}(cpu, cpu->gpr[3]);", "")


def _spawn(rebirth):
    # Stage_80224E38(Vec3*, slot) and Stage_80224E64(slot, Vec3*).
    arg = 3 if rebirth else 4
    return (
        "    extern u32 melee_stage_marker(DrNativeCpu*, int);\n"
        f"    const u32 stage_vec = cpu->continue_pc ? 0 : cpu->gpr[{arg}];\n"
        f"    const u32 stage_marker = stage_vec ? melee_stage_marker(cpu, {int(rebirth)}) : 0;",
        "extern void melee_stage_position(DrNativeCpu*, u32, u32); "
        "if (stage_marker) melee_stage_position(cpu, stage_vec, stage_marker);")


def stage_hooks():
    return {
        "0x8025A998": _scene("enter"),
        "0x8025B850": _scene("frame"),
        "0x8025BB5C": _scene("exit"),
        "0x80259C28": _scene("confirm"),
        "0x80259D84": _object("name"),
        "0x8025A090": _object("preview"),
        "0x80224E64": _spawn(False),
        "0x80224E38": _spawn(True),
    }
