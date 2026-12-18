# Credits and scope

DriveMix is distributed under GNU GPL version 3. See LICENSE.

The engine hash catalog in src/profiles.inc is adapted from jackonick/redline-menu (GPL-3.0), revision 8a63c16d55b194e556dc290702430155179b69f4, crates/larp-loader/src/bench_route/engine_sounds.rs. carvol.rs, enginesnd.rs and handling.rs in that directory document the car entity, engine component, slot and game database interfaces used here. DriveMix implements its own VISE integration, controls and state management. It does not load REDLINE or swap sounds.

https://github.com/jackonick/redline-menu/tree/8a63c16d55b194e556dc290702430155179b69f4/crates/larp-loader/src/bench_route

The VISE 0.7.1 SDK headers in vendor are MIT licensed, copyright 2026 letilav0. See vendor/LICENSE-VISE.txt. The build identity and native calls follow VISE's 1.0.2.1 profile.

https://github.com/letilav0/VISE/releases/tag/v0.7.1

LMB lock recognition uses binary fingerprints from the 0.6.3 compatibility work for Modmee and the custom ultrawide builds. No game, LMB or Modmee binary is bundled.
