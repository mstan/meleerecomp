# Portable pipeline recipes

`pipelines.json` contains observed GX pipeline configurations for the original
USA v1.02 disc identity. These are renderer state recipes, without compiled
driver blobs or texture data. The shared engine compiles the manifest into its
preparation cache and retains compatible recipes learned on the player's machine.

The initial catalog combines observed menu, Classic, Adventure, Versus and
widescreen review scenes. It is not an exhaustive list of reachable materials.
Melee's HSD material code builds TEV expressions using runtime texture, shadow,
toon and render-mode state; stored material descriptors alone do not enumerate
every resulting pipeline. Unseen supported states use the shared general shader
while their specialized pipelines compile.

Update the catalog using the shared engine tools:

```text
python gcnllr/tools/pipeline_cache.py export shaders/pipelines.json CACHE.db [OTHER_CACHE.db ...] --title title.json
```

Include the previous catalog's compiled cache when extending it, so previously
captured configurations remain present:

```text
python gcnllr/tools/pipeline_cache.py compile shaders/pipelines.json PREVIOUS.db --title title.json
python gcnllr/tools/pipeline_cache.py export shaders/pipelines.json PREVIOUS.db NEW_CACHE.db --title title.json
```

Do not commit the SQLite caches or GPU-specific binaries. Packaging performs the
manifest conversion through the shared engine pipeline.
