# Suspension / running gear roadmap (CV-SUS-01)

User acceptance: the HUD from UX-S12 was tested successfully on a real device. Remaining reported issue: stock vehicles scrape chassis on bridge entrances; wheels placed under the body look detached. Do not enlarge tires to hide the issue.

## Reference study
- Trailmakers: separate steering hinge and suspension spring, simple functional blocks. https://trailmakers.wiki.gg/wiki/Mechanical_Blocks
- Scrap Mechanic: sport/off-road spring presets and adjustable stiffness; avoid requiring players to build a multi-joint mechanism for every ordinary wheel. https://scrapmechanic.fandom.com/wiki/Sport_Suspension ; https://scrapmechanic.fandom.com/wiki/Off-Road_Suspension
- Rover Builder: beams, springs and wheels are independently assembled; useful for optional advanced construction. https://store.steampowered.com/app/683770/Rover_Builder/
- Scraps: modular chassis and tunable suspension, with mass/handling tradeoffs. https://steamcommunity.com/app/350150/allnews/

## Architecture decision
Reuse existing wheel contact, spring/damper, bump-stop, traction and axle load telemetry. A wheel is still a leaf of its owning rigid cluster, not a rigid structural bridge. Do not create a full rigid body + joint stack per wheel on mobile. Separate static hub drop from compression/rebound travel; keep wheel radius 0.49 m. New extra ride-height setting 0–60 cm, existing stiffness/damping/travel controls retained. New demo and road recipes use +30 cm, off-road +40 cm, cargo/crane +15 cm to preserve reach. Older drafts keep their default until edited. This is a real physics parameter, not only a rendering offset.

CV-SUS-01: shared physical/editor rest geometry; actual adjacent non-wheel mounting face, interpolated bracket/shaft/sleeve from face to hub, low and detailed render paths; editor picking at actual preview wheel; validate settings, serialization and stable flat-ground clearance. No separate axle parts yet; visual mounts are local presentation metadata, not collider geometry or network/replay format changes.

CV-SUS-02: add a simple standalone axle/mount catalog family (fixed drop bracket, independent suspension, paired axle); explicit ports for wheel hubs and chassis, axle orientation, prevent unsupported/wheel-to-wheel attachment, mass/strength/clearance geometry; no requirement to assemble multiple arms. Offer quick pair/both axle configuration and preserve custom construction; optional steerable/driven hub roles reuse existing drivetrain. Validate collisions through whole travel, support-side selection and fracture topology. Extend snapshot/replay capture to preserve visual mounts or derive them from authoritative data.

CV-SUS-03: optional advanced arm/beam/spring assembly using existing frame links where practical; guided setup, compression limits, load-based spring and damping recommendations, clearance/approach/departure diagnostics, unobstructed wheel sweep, visual preview under load. Keep advanced parts optional.

## Acceptance gate
No wheel-radius increase, no disabling body collision, no artificial upward impulses. Compare stock and raised cars on same terrain; flat settle and measured clearance, then bridge approaches in both directions, 10–30 cm step/ramp (within tire geometry/traction), crest/breakover, loaded cargo, suspension travel, left/right turns and braking, asymmetric wheel height, wheel attachment on lowered chassis, editor pick/save/reopen, LAN/replay visual parity, Android performance and real-device screenshots. Distinguish geometric feasibility from actual driving. CI alone is not device acceptance. No release without approval.

## CV-SUS-02A (CI pending)
Fix S01 MSVC shadow warning, floating-point comparison at nominal +15 cm, and missing replay mount geometry. WMS1 optional visual suffix stores bounded wheel mount endpoints and stable wheel/player IDs; decoder validates correspondence to actual hub, duplicates and range. LAN/replay blend matching endpoints and old visual archives without the suffix remain readable. Old clients cannot decode the new suffix. Separate axle components and obstacle tests remain next.

## CV-SUS-02B (CI pending)
First standalone axle components: drop axle mount adds 15 cm and independent suspension mount adds 30 cm to physical hub drop. Both retain existing wheel spring/damper and actual block mass/strength/full-cell conservative collision geometry. Lateral ports along X only; normal chassis faces remain valid, incorrect mount orientation rejected in block/hybrid/flexible assembly. Shared physical and editor geometry; two RU/EN catalog entries, models and tests. Combined offset can reach 90 cm. These are independent support modules, not yet a rigid transverse axle or a multi-link mechanism. Next: paired tuning and crossmember, loaded obstacle trials. No release.

## CV-SUS-02C — stability correction candidate (CI pending)
Windows run 49078319107: Android build passed; Windows LAN/network/audio 29/29; load suite 20/22. Alpine ascent and desert circuit lost all wheel contacts after five and three checkpoints respectively; near-zero horizontal forward projection suggests a rollover or nose-over. Exact attitude was not logged. The raised +40 cm offroad recipe is a likely contributor, not a proven sole cause. Use +20 cm for offroad factory recipes, retaining 0–60 cm custom drop, existing tire size, collision geometry, spring and damping, and cargo/road settings. Add measured settled clearance and custom-height regressions plus explicit body-up and forward vertical diagnostics in route logs. Full routes, checkpoint requirements, time limits and CI gates remain unchanged. Do not merge until the full suite passes. Real bridge/step and loaded testing remain open.

## CV-SUS-02D — low center of gravity and replay regression (CI pending)
S02C raised factory offroad by 20 cm: Windows full alpine ascent and crossing passed with gold; desert nose-over remains confirmed by attitude telemetry. Preserve lift; swap the heavy motor into the center chassis cell under the cab and the displaced block into its former location for the standard offroad recipe only. Same mass, power, footprint, tire size and mounting geometry; improved fore/aft support margin. New static and physical braking tests, no changes to route acceptance. Legacy CRF1 test explicitly excludes WMS1 data, modern replay validates endpoints, interpolation and invalid mounts; frame budget includes bounded WMS1 suffix. No claim of fixed desert route until CI passes. Loaded obstacle and paired axle work remains next.
