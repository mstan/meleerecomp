# Super Smash Bros. Melee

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
