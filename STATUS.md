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
| Adventure first stage/match | Live Mushroom Kingdom gameplay, movement and menu return observed in the initial candidate; current owner review pending |
| Classic first match | Corrected candidate runs Bowser's first fight with movement, jumps and attacks; owner review pending |
| Versus match | Initial Onett countdown reached; corrected candidate requires the owner's match check |
| Remaining emulation/native path audit | Sampled gameplay has no CPU interpreter work; native HLE DSP and GPU rendering active |

The shared compiler/runtime correction for nonlocal guest returns is merged.
The optimized candidate builds and uses verified native continuations for
the previously broken return path. Classic no longer triggers the observed
memory failure. Versus still needs confirmation on this candidate.

Startup still interprets installed exception-vector code (218,118 instructions
in the current observed run). This is separate
from the sampled compiled gameplay; the current audit does not claim complete
native coverage. Widescreen remains deferred, and no new native subsystem
replacement is part of this stand-up.

Compilation and annotation import do not establish gameplay correctness or
native execution coverage. Each mode requires a picture, execution liveness and
an individual owner review result.
