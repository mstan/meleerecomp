# Initial stand-up

The original GALE01 USA revision2 executable matches the pinned Melee1.02
decomp identity. Shared native generation successfully emitted its functions;
the structural annotation overlay imports its names, extents and source units.

The title uses the engine's launcher and build pipeline. First-pass presentation
is original4:3 at native1x resolution, with the existing interpolation choices.
Widescreen support is deferred.

| Case | Status |
| --- | --- |
| Normal launcher Play to base game | Optimized launcher reaches the retail intro, title and menus |
| Adventure first stage/match | Live Mushroom Kingdom gameplay, movement and menu return observed; owner review pending |
| Classic first match | Live Great Bay fight reached; later animation failure under investigation |
| Versus match | Onett match countdown reached; subsequent animation failure under investigation |
| Remaining emulation/native path audit | Sampled gameplay has no CPU interpreter work; native HLE DSP and GPU rendering active |

The shared compiler/runtime correction for nonlocal guest returns is merged.
The next optimized candidate is rebuilding for gameplay qualification. The
Classic and Versus failures remain open until that candidate is exercised.

Startup still interprets installed exception-vector code. This is separate
from the sampled compiled gameplay; the current audit does not claim complete
native coverage. Widescreen remains deferred, and no new native subsystem
replacement is part of this stand-up.

Compilation and annotation import do not establish gameplay correctness or
native execution coverage. Each mode requires a picture, execution liveness and
an individual owner review result.
