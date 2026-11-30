# Status — 0.0.1 development

Implemented source: six part types; bounded blueprint model and stable IDs; JSON round-trip and connectedness; procedural editor and cursor; orbit/zoom; starter/empty; single-slot local save/load; generated test track; assembled vehicle using compound shapes and Godot vehicle wheels; throttle, brake, steer, reset; mouse/touch, keyboard and basic gamepad; speed/FPS; return to unchanged design. Headless domain and session tests and Android debug export workflow added.

Unverified until CI succeeds: GDScript compilation, simulation movement test, Android export. Physical Android tests not done. No production signing, no multiplayer, no destruction, no full localization, no full settings, no import/export UI yet. Debug key generated in CI is temporary; do not rely on it for app updates. Before distributing stable builds, configure a persistent signing key through repository secrets. 

Second development batch: mandatory combat and cargo modes specified. Initial catalog extensions, target range, secured cargo route and controls are implemented in source; await CI. Android export failure in run 46393891754 was caused by min/target SDK overrides with non-Gradle export; use stock template defaults for debug APK until Gradle packaging is introduced.

Third development batch: edit history (64 entries), atomic X symmetry, part copy, ghost preview, occupancy feedback, 3 save slots, camera orbit/pinch, FPS and shadows toggles. New editor tests. Android export requires ETC2/ASTC import even with Compatibility renderer (Godot 4.5.1 Android has_valid_project_configuration); enabled it. All newly added functionality awaits CI and device tests. FPS and shadow settings are session-only for now.

CI 46395268218 passed all jobs including Android signed debug export; artifact 15365800483. New batch: RU/EN current UI translation, persistent locale/FPS/shadows/slot/sensitivity/button size, group bounding-box clipboard, atomic paste with new IDs, app-local JSON exchange, automated tests. Android external share/file picker remains planned. New batch not yet verified. Debug signing is ephemeral; stable release key remains required.
