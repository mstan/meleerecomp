# Super Smash Bros. Melee

> [!WARNING]
> **Early preview — playtesters wanted**
>
> This game boots and appears to run well, but hasn’t been tested from start to finish.
>
> We’re sharing the source to show what [gcnllr](https://github.com/mstan/gcnllr) can do and find early playtesters. Build from source or [join RAID](https://discord.gg/Ad9BwSzctP) to request a playtest build.

> [!NOTE]
> This bare-bones version of Melee is a byproduct of work on [gcnllr](https://github.com/mstan/gcnllr), a general-purpose GameCube recompiler. If you want a more fully featured PC port, check out other projects dedicated to Melee.

![Super Smash Bros. Melee gameplay](docs/preview/01-giga-bowser-and-master-hand.jpg)

<a href="docs/preview/02-extra-stage-select.jpg"><img src="docs/preview/02-extra-stage-select.jpg" width="49%" alt="Super Smash Bros. Melee — extra stage select"></a> <a href="docs/preview/03-race-to-the-finish.jpg"><img src="docs/preview/03-race-to-the-finish.jpg" width="49%" alt="Super Smash Bros. Melee — race to the finish"></a>

## Extra fighters and stages

In **Mods**, enable **Extra VS fighters** and **Extra VS stages**. Press **Z** on the VS roster to pick either Wire Frame, Master Hand, Crazy Hand or Giga Bowser. Press **Z** on the stage grid for Race to the Finish, Snag the Trophies and all 25 Target Test arenas.

## Getting started

USA v1.02 (GALE01 revision2), using the pinned gcnllr engine and its shared
recomp-ui launcher, native producer and runtime. This repository holds title
data and bindings; reusable mechanisms remain in the engine/shared cores.

Supply your original supported disc image and GameCube firmware directory
containing `ipl.bin`. Original inputs remain read-only. Developer generation
and compilation stay outside the source tree:

```powershell
git submodule update --init --recursive
python gcnllr/tools/title.py --title title.json build --disc ORIGINAL.iso --bios FIRMWARE --work-root WORK --cache CACHE --jobs 6 --quality release
```

Open `WORK/launcher/Super Smash Bros Melee.exe`, select the original disc/IPL in
the normal launcher and press Play. Player packages contain compiled game code;
they do not require a compiler or a first-run build flow.

Presentation uses native1x internal resolution. The existing shared frame
interpolation offers the native60fps choice and120fps presentation. Adaptive
widescreen defaults to Fit to screen; fixed16:9,21:9,32:9 and original-aspect Off
are available in Mods. Title-owned camera and HUD bindings use the shared
presentation API. See STATUS.md for the current validation state.

The pinned [doldecomp/melee](https://github.com/doldecomp/melee) submodule supplies
structural annotations. The shared importer validates the original executable
identity and preserves symbol extents, section types and source-file mappings.
It does not substitute decompiled C or assert matching from names alone:

```powershell
python gcnllr/tools/title.py --title title.json annotations --work-root WORK --checkout third_party/melee --output WORK/annotations
```

Original project material is MIT. Third-party dependencies retain their own
licenses and notices. No retail images, firmware, generated guest code or saves
are committed here.

---

<p align="center">
  <sub><b>R.A.I.D. — Retro AI Development</b> · a Discord for AI-assisted retro reverse-engineering, decomp &amp; recomp</sub>
</p>

<p align="center">
  <a href="https://discord.gg/Ad9BwSzctP"><img src=".github/raid-discord.png" alt="Join the Retro AI Development (R.A.I.D.) Discord" width="200"></a>
</p>
