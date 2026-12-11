# Initial stand-up

The original GALE01 USA revision2 executable matches the pinned Melee1.02
decomp identity. Shared native generation successfully emitted its functions;
the structural annotation overlay imports its names, extents and source units.

The title uses the engine's launcher and build pipeline, native1x resolution
and the existing interpolation choices. Presentation supports adaptive
Fit to screen, fixed16:9/21:9/32:9 and original-aspect Off. Camera matrices widen
the world; shared draw scopes preserve UI proportions and HUD anchors. Camera
clears cover the widened view. Interactive presentation review is accepted.

| Case | Status |
| --- | --- |
| Normal launcher Play to base game | Optimized launcher reaches the retail intro, title and menus |
| Adventure first stage/match | Accepted: first stage, controls and audio |
| Classic first match | Accepted: first fight, controls and audio |
| Versus match | Accepted: match, controls and audio |
| Remaining emulation/native path audit | Interpreter total stays at218,480 from menus through sampled gameplay; native HLE DSP and GPU rendering active |
| Streamed music | Accepted: continuous music through menus and a match transition |
| Functional pause and transitions | Accepted, including visual framing |
| Widescreen | Accepted: world/HUD proportions, background edges and pause-camera framing |

The shared compiler/runtime correction for nonlocal guest returns is merged.
The optimized candidate builds and uses verified native continuations for
the previously broken return path. Classic no longer triggers the observed
memory failure. All three initial mode checks are accepted.

Startup still interprets installed exception-vector code (218,118 instructions
in the original baseline;218,480 in the current candidate). The current run's
interpreter manifest lists dispatches at80000C00,80000500 and80000800; the count
does not increase between sampled menus and live Classic gameplay. DSP reports
native HLE with no interpreted instructions. This does not claim complete native
coverage. No new native subsystem replacement is part of this stand-up.

Compilation and annotation import do not establish gameplay correctness or
native execution coverage. The three initial modes and presentation changes
have individual interactive acceptance. Clean recursive-clone qualification
and release integration are tracked separately.

First-use graphics pipeline compilation can still stall. Automatic shader and
pipeline preparation is the next shared-engine phase.
