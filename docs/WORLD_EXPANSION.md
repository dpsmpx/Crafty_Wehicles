# World expansion — original maps

Design references (gameplay principles only, no copied assets or map layouts):
- Scraps: Modular Vehicle Combat — modular vehicles in broad combat arenas, cover and opportunities to choose routes: https://www.scrapsgame.com/media/
- Rover Builder — 3D engineering missions, challenging terrain and purpose-built vehicles: https://store.steampowered.com/app/683770/Rover_Builder/

## W01 — first large world package

All six built-in maps have a 256 × 256 m heightfield (33 × 33 vertices, 8 m spacing, 2048 terrain triangles). The same bounded world, terrain, map editor, replay archive, mission and career systems are used. Original deterministic recipes, not a random-map generator. Smooth start pad, continuous heightfield, shaped main routes, alternate cross-country space, material-dependent traction and collidable cover. The map edge is an elevated rim, not an impassable boundary. No new AI mode or modified existing competitive arena.

| Key | Mode | Content |
|---|---|---|
| highland_basin | Sandbox | Open hills, ridges and grass/gravel exploration without mandatory objectives |
| ridge_expedition | Engineering | Six mountain checkpoints, varied terrain, finish stop |
| dune_rally | Race time trial | Eight checkpoints on a long closed route, gravel and sand dunes |
| ravine_freight | Freight | Cargo attachment, transport through lowland and final unloading |
| quarry_range | Training | Six damageable stationary targets and collidable obstacles |
| combined_outpost | Combined | Route checkpoints plus six training targets |

Sand is surface enum value 5 (new traction, drag and render color). Existing enum values and map layout unchanged. Older clients may reject maps/replays with sand; no cross-version network compatibility claim. New map IDs and localized menu entries, surface brush and HUD included. Existing terrain physics and 120 Hz tick preserved. Automatic tests check validated map, canonical exchange, deterministic recipe, spawn elevation, vehicle admission, first physics tick, goal semantics, career identity, menu and replay terrain parity. Playability of full routes, actual speeds, completion times, mobile performance and navigation remain physical acceptance work.

## W02 — environment and terrain detail

### W02a — lossless terrain partition and culling (CI passed)

W01 passed native CI [48191518157](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/48191518157). Partition terrain into 16×16-cell GPU chunks (four for the 33×33 maps; at most 64 for the full Heightfield limit), with partial edge support and conservative world-space bounds. Keep the existing flat/small-mesh path; upload replacements transactionally, release on GL teardown and abandon on context loss. Cull only wholly invisible chunks with a float-rounding margin. Live game, editor, replay viewer and independent video export share the same ground upload. Diagnostic counters distinguish submitted and culled terrain chunks and triangles. CPU tests cover coverage, bounds, materials, normals, clipping and maximum density; GLES tests compare reference pixels, resident reuse and replacement. No physics, map/replay schema or protocol change. Actual mobile performance remains unmeasured; chunking may increase draw calls when the entire map is visible.

### W02b — editable high-resolution terrain (CI pending)

W02a passed native CI 48193954528, Godot CI 48193954626 and signed preview publication 48194796663. The map JSON admission and editor now allow up to 65×65 vertices, still within the existing 256 KiB/16384-node JSON and 96 KiB replay ground limits. Map Studio → Map camera and grid → Refine terrain grid previews the dimension/spacing change and applies a checked, undoable subdivision. It preserves the original diagonal, heights, surface materials, world extent, spawn, objects and goals; no bilinear smoothing. W01 recipes and their career IDs are unchanged. Refining an official map creates a custom fingerprint; old builds may reject dense map JSON. Existing LAN packet size limits remain in force; dense maps are not claimed to be accepted by every LAN configuration. Sand painting uses the same validated surface range as the native/UI palette. Tests cover rectangular nonplanar terrain, material parity, bounds, stale edits, undo/redo, 65×65 JSON/replay, chunks and the first physics tick. Finer sculpting is now possible; automatic terrain LOD is not yet implemented.

### Remaining W02 work
- Seam-safe terrain LOD and measured performance on denser maps.
- Water bodies: explicit geometry, shoreline, visual surface and depth; distinct shallow/deep behavior. Hydrodynamics/buoyancy separate from rendering, no solid-water illusion.
- Vegetation: original trees, bushes, grass and variation; deterministic placement and bounded density, no vegetation in route/spawn clear zones; separate cosmetic and collidable objects, instanced rendering/LOD and off option.
- Rock formations and original terrain textures, sand detail, wet/dry transition.
- Larger arenas for AI and LAN PvP: validated spawn locations, navigation, team balance, objective placement, authoritative terrain and replay compatibility.
- Large engineering maps with meaningful choices: bridges, steep alternate climbs, obstacles, recovery routes, loading and unload zones.
- Physical device and multiplayer acceptance, terrain culling and frame-time/memory measurement; do not lower physics rate for visuals.

W01 does not claim vegetation geometry, water physics, actual bot navigation on these maps or full route completion.
