# Performance recovery — build 24
Priority: stable 60 FPS in the Android Test session, not a feature count. Keep simulation at 60 Hz and preserve package, signing and existing construction semantics.

## Implemented
- Mobile starts with the low render tier (60% 3D scale, no shadows or MSAA). The old expensive high+shadows default is migrated once when loaded, unless already saved under the new quality revision. Explicitly selected other tiers are retained. The high tier remains available.
- Balanced scale 80%; short shadow distance. Flat terrain does not cast shadows; it can receive them. Lower wheel mesh complexity.
- Cache per-body active wheels, tuned factors, surface grip, motors, lamps, configured logic entries, switches and cab. Rebuild the index only on topology change. No per-step whole-chassis sorting for motor or logic updates. Partial damage no longer rebuilds visual batches; destroyed parts invalidate the index. Avoid redundant physics setter writes and unnecessary sandbox cargo scans.
- Independent live FPS overlay in Graphics > Show FPS, persisted in settings. Detailed performance monitor remains separate.
- CI benchmark exercises a dense chassis, reports script timing and elapsed time, checks cache invalidation; experimental Jolt comparison runs without changing the shipped engine. The wall time includes headless loop overhead, and is not device or isolated native solver performance.

## Acceptance and next decisions
- Run a 20-second report on the same saved vehicle and route using the same profile at 60 FPS. Compare mean FPS, frame tail, physics CPU, draw calls and active bodies with build 23. Include a large design and a jointed vehicle, and 15-minute thermal run.
- Compare native physics backends only after all gameplay and Android acceptance tests. A backend or full engine migration is justified if measurements identify a native bottleneck and demonstrate better speed without unacceptable loss of behavior.
- No real-device performance claim from CI. No official new pre-release until the signed build is verified.

## Build 25 — full-quality 120 FPS target
User measured 39 FPS on high. Do not trade graphics or simulation quality for speed. Restore 16 cylinder segments, eight offroad treads, full terrain shadow casting and original 100 m directional shadow distance. New installs high, shadows on, 120 FPS cap; saved preferences retained. At high, 100% render scale and 2x MSAA remain. Physics unchanged at 60 Hz. 120 FPS corresponds to an 8.33 ms frame budget; display refresh and Android/driver limits may constrain actual presentation.

Exact immutable instancing for repeated terrain and tread meshes (same triangles, transforms, materials, shadow flags). Reuse immutable box collision and terrain friction resources. Audio uses existing active motor index and avoids redundant writes. Engine logging explicitly enabled on Android, stdout flush, one two-second sample of frame histogram p50/p95/p99, script physics tick time, sampled engine monitors, render CPU/GPU where available, draw calls, GPU/renderer and display rate. Copy log directly from editor or driving toolbar; includes current full engine log, not rotated sessions. No upload. Android clipboard size limits remain platform-dependent.

Previous headless 60-part benchmark (CI 46584213685): default script mean 23.95 us, Jolt 25.87 us; wall times 25.36 and 25.82 ms for 240 fixed ticks. This is not a native solver or mobile GPU comparison. Jolt is not promoted on these data. Experimental Mobile/Vulkan APK uses same source, same default physics, same package/key/version and full-quality preset, to compare renderer in isolation. Android runtime compatibility and performance unverified; compare logged actual backend (fallback possible). Next: profile real high-quality trace; if physics dominates, separate native solver comparison and prototype; if renderer dominates, native rendering path/custom engine feasibility. No target reached claim.
