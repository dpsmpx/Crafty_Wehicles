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

### W02b — editable high-resolution terrain (CI passed)

W02a passed native CI 48193954528, Godot CI 48193954626 and signed preview publication 48194796663. The map JSON admission and editor now allow up to 65×65 vertices, still within the existing 256 KiB/16384-node JSON and 96 KiB replay ground limits. Map Studio → Map camera and grid → Refine terrain grid previews the dimension/spacing change and applies a checked, undoable subdivision. It preserves the original diagonal, heights, surface materials, world extent, spawn, objects and goals; no bilinear smoothing. W01 recipes and their career IDs are unchanged. Refining an official map creates a custom fingerprint; old builds may reject dense map JSON. Existing LAN packet size limits remain in force; dense maps are not claimed to be accepted by every LAN configuration. Sand painting uses the same validated surface range as the native/UI palette. Tests cover rectangular nonplanar terrain, material parity, bounds, stale edits, undo/redo, 65×65 JSON/replay, chunks and the first physics tick. Finer sculpting is now possible; automatic terrain LOD is not yet implemented.

### W02c — conservative seam-preserving terrain LOD (CI passed)

W02b passed native CI 48195954945, Godot CI 48195955030 and signed preview publication 48196694616. Large terrain chunks now optionally carry one coarse mesh generated at upload, never per frame. A 4×4-cell patch keeps its complete perimeter and original center, replacing 32 triangles with 16 only when the material is uniform, the common-plane slab is at most 0.2 m and both fine/coarse triangle normals are close to its reference normal. Mixed materials, steep features and partial patches remain full resolution. Coarse chunks are stored only for at least 12.5% triangle savings. The original heightfield, collision, saves and replay format are untouched. Conservative perspective depth (at least 36 m across the chunk) and at most one pixel projected displacement choose LOD per view; near/invalid/orthographic views stay full detail. Full and coarse mesh lifecycles are shared with live rendering, replay and export; stats distinguish LOD savings from culling. Flat uniform chunks can halve triangles; additional GPU memory is required, rough or mixed terrain may not simplify, and actual FPS and lighting transitions need device acceptance.

### W02d1 — finite water regions and terrain-clipped surface (host compile fix included in W02d2)

W02c passed native CI 48198395201 and signed preview 48199132472. Native map v6 adds up to four non-overlapping rectangular water regions, each [xmin,zmin,xmax,zmax,level] in world metres, within the heightfield. Dry map versions 1–5 retain their canonical bytes. The water depth query is separate from Surface and ground collision. Exact original terrain triangles are clipped to the rectangle and the waterline; the opaque provisional depth-tinted surface is rendered in the same static chunks. LOD stays full on wet maps to avoid shoreline errors. Replay ground gains an optional tagged CWR1 extension, while dry replay data is unchanged; old clients reject wet map/replay data. Existing JSON/replay budgets remain. Map editor supports revision-checked atomic region replacement/removal and undo through native commands; Android Map camera and grid → Water regions supports entry/edit/removal of up to four regions with a localized provisional-physics warning. A built-in water map is still pending. Actual GLES smoke coverage includes visible water color and extra triangle submission. No water force, buoyancy, drag, waves, transparency or fluid simulation yet. This is a geometry/data foundation, not a finished playable water mechanic.

### W02d2 — water forces and proving ground (CI passed)

Native run 48201134379 compiled Android and Windows but failed Linux host compilation in the new replay test because of a missing namespace qualification; the three calls are fixed. Godot CI 48201134401 and signed preview 48201951470 succeeded, not proof of host tests. Implement approximate immersion using eight column samples per colliding shape, clipped to real bed and water level, with prism volume correction. Freshwater density 1000 kg/m³, upward buoyancy capped at three times body weight, exponential linear and angular damping proportional to immersion. Forces applied at centre of mass, no righting torque, fluid currents, hull sealing, wheel hydrodynamics or full fluid simulation. Wet maps disable sleeping conservatively; dry simulation unchanged. A new deterministic 256×256 m sandbox Water proving ground uses a 65×65 grid, 0.6 m ford, 5 m lake, dry approach and two differently weighted crates. Native menu and RU/EN label; canonical map/replay and career ID tests. Host tests cover half/full immersion, float/sink, cap, damping, dry/air path, long-run stability and actual world integration. Existing map/replay formats and 120 Hz tick retained. Physical Android playability and performance pending.

### W02e1 — decorative vegetation and forest expedition (Linux/Android passed; Windows fix in W02e2)

W02d2 passed native CI 48202583229, Godot CI 48202583218 and signed preview 48203477529. Native map v7 adds bounded explicit cosmetic plant records [kind,u,v,variant], up to 384, normalized 16-bit coordinates and 16 variants, unique positions. Versions 1–6 retain canonical bytes. Replay adds optional CVP1 after optional CWR1; old readers reject vegetation data. New Forest expedition sandbox reuses the Highland basin terrain/objects without modifying the existing map or its career ID; deterministic integer hash places original conifers, bushes and grass on suitable grassy slopes, outside the route/spawn/object clearance zones. Terrain edits suppress plants on water or unsuitable surfaces without deleting placement records. Static separate per-terrain-chunk full/far vegetation meshes use independent union bounds and frustum culling. At 100 m minimum perspective depth, reduce foliage polygons and omit grass. Native render-only off switch and diagnostic counters; no per-frame mesh rebuilding. No new physics bodies, protocol packet change, or external assets. Host tests for deterministic map JSON, invalid data, replay extensions, collision body count, chunk assignment, mesh bounds/LOD, GLES reuse and teardown. No Android graphics toggle yet, no individual plant placement tool or collidable trees, no instancing or measured Android performance; LOD transitions are abrupt.

### W02e2 — vegetation editing and presentation quality (CI pending)

Native run 48204833198 passed Linux host and Android, failed Windows compilation because Windows SDK defines the legacy macro `far`. Rename the vegetation function parameter and local bounds variable; no global macro workaround. Add four Map Studio terrain brushes: plant tree, bush, grass and erase nearest (2.5 m). Placement uses normalized quantized coordinates, deterministic variants, grass/slope/water checks and spawn, object, bridge and goal clearance; maintain the 384 plant budget. Native numeric brush coordinates and tap use the same validated undoable path. Clear-all is revision-checked with confirmation; undo restores placements. Android graphics preference offers Off/Automatic/Full, independent of resolution presets; saved transactionally with reset to Automatic, applied on GL thread to live game and replay. Map editing always uses Full so hidden graphics do not impede editing; independent video exporter keeps Automatic. Tests cover brush edits, rejection, undo/redo, grid refinement, stale clear, graphics draft and distant GPU geometry. No schema/protocol or physics change. Collidable trees remain a separate task: avoid invisible obstacles when presentation is disabled and duplicate scene/replay rendering.

### Remaining W02 work
- Measure terrain LOD performance and visual transitions on denser maps.
- Improve water material/transparency, wet-map LOD, shape-level righting torque, sealed hulls and individual wet sleep revalidation.
- W02e3: opt-in collidable trees with always-visible trunks, original textured/instanced variants; measure mobile performance.
- Rock formations and original terrain textures, sand detail, wet/dry transition.
- Larger arenas for AI and LAN PvP: validated spawn locations, navigation, team balance, objective placement, authoritative terrain and replay compatibility.
- Large engineering maps with meaningful choices: bridges, steep alternate climbs, obstacles, recovery routes, loading and unload zones.
- Physical device and multiplayer acceptance, terrain culling and frame-time/memory measurement; do not lower physics rate for visuals.

W01 does not claim vegetation geometry, water physics, actual bot navigation on these maps or full route completion.
