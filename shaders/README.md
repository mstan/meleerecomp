# Portable pipeline recipes

`pipelines.json` contains observed graphics pipeline configurations for the
original USA v1.02 disc identity: renderer state recipes, without compiled
driver blobs or texture data. The shared engine compiles the manifest into its
preparation cache and retains compatible recipes learned on the player's machine.

The initial catalog combines observed menu, Classic, Adventure, Versus and
widescreen review scenes. It is not an exhaustive list of reachable materials.
Melee's HSD material code builds TEV expressions using runtime texture, shadow,
toon and render-mode state; stored material descriptors alone do not enumerate
every resulting pipeline. Unseen supported states use the shared general shader
while their specialized pipelines compile.

Recipes belong to one renderer mode. The tools resolve it from `title.json`'s
build selections; pass `--selection NAME=VALUE` to match a build that replaced
one, or `--runtime-abi FILE` for a renderer-produced contract.

Extend the catalog with observed caches. The current catalog is read directly,
so its recipes are kept:

```text
python gcnllr/tools/pipeline_cache.py export shaders/pipelines.json shaders/pipelines.json CACHE.db [OTHER_CACHE.db ...] --title title.json
```

Or merge what a Play profile learned (its `display-cache`) into the declared
catalog:

```text
python gcnllr/tools/pipeline_cache.py merge-profile shaders/pipelines.json PROFILE_DIRECTORY --title title.json
```

Do not commit the SQLite caches or GPU-specific binaries. Packaging performs the
manifest conversion through the shared engine pipeline.
