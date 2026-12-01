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
