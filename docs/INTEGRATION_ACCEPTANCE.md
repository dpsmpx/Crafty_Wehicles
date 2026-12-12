# Integration acceptance — 2026-12-10

Source baseline: W03f 96b3af8877956a3559836d594af71408a27e0266, native CI 48587265231 passed host, Windows LAN, Android and signed candidate bundle. Main c6a10ccdf2c42ffc30634d2acbd0ce8594c5bafc, native CI 48216777739 and Godot CI 48216778024 passed. This candidate is not a new public release.

## Integrated branches

All 13 CL-R08 development branches and dev/world-expansion-01 are ancestors of W03f. Main is an ancestor (22 commits behind before integration). Two divergent branches were reviewed: feature/native-engine (PR #2, 3 unique commits) and release/native-preview-2026-12-09 (11 unique commits). The latter already integrated the PR's missing runtime behavior and tests against the newer base and passed native CI 48291325107. Preserve the current V22 protocol, Highland modes, private-subnet filtering, existing Android Wi-Fi Direct and Bluetooth invitation implementation; do not restore obsolete V20 code or duplicate WifiDirectPanel/WifiDirectLink classes. Carry over the remaining cancellation token, bounded latest-only worker, 3 probe rounds, filters, stable available-first ordering, link-local owner rejection, Java regressions including Highland capacity, package versions (game 0.1.5/6, server 0.1.2/3), and historic preview-6 notes. Preserve release branch and PR heads as merge parents. Do not publish or overwrite preview 6. The candidate uses separate integration acceptance notes; legacy publication marker is restricted to the historical release branch. Godot CI additionally runs on integration changes in the active development branch. No release request modified.

## Automated acceptance (current, author decision 2026-12-10)

- Native hosted Linux functional and load suite, Windows LAN functional and load suite, Android native + JVM regressions, signed game/server package identity and checksums, candidate bundle: four required jobs.
- Match native run to the integration head SHA; verify actual job conclusions and candidate artifacts. Historical Godot checks are manual only, not a promotion or release gate. Historical CI records below are retained unchanged.
- Verify the game against its own requirements; neither successful builds nor host tests prove physical Android playability.

## Device acceptance (not executed)

- Install the signed candidate over preview 6 only after backing up user data. Check package identity, update/install behavior, both app variants and matching current protocol; historical preview compatibility is not required. No deletion of existing user files.
- Exercise all new W01–W03 maps, complete actual bridge/ford, ascent, freight, desert circuit and forest training/patrol routes. Check physics 120 Hz, frame pacing, terrain LOD, vegetation, water, collision and replay/export on physical devices.
- Two devices: Wi-Fi/hotspot/direct-IP/optional Wi-Fi Direct and Bluetooth invitation transfer, game and shared-editor rooms, custom ports, cancellation/reopen/pause, full and available room ordering, game/editor/all filters, Highland capture 2x2, no stale callbacks or persisted credentials. TLS admission remains explicit. Check multiple interfaces/VPN, permission denial and network isolation.
- Editor, save/load, import/export, career, replay and video export regressions; RU/EN and controller/touch. Record physical test outcomes separately before declaring readiness.

## Automated integration result

Integration head 3e84793259b8fb4e3cd2fa2d1212990c50dbb939 passed all six mandatory jobs: native 48592316607 and Godot 48592316717. Candidate bundle artifact 16428940713 (23,590,673 bytes) is present and not expired at inspection; publication skipped. Device acceptance remains unexecuted.


## Branch convergence, 2026-12-10

W03g c5bf176 passed native 48596935902 and Godot 48596935845 (six mandatory jobs); `main` fast-forwarded to this verified commit, including both historical divergent branches. PR #2 is merged. W03h staging was excluded by hard-coded push branch filters; both workflows now include `dev/**`. Keep main as the canonical checked source, use only one active staging branch per integration, compare ancestry before promotion, and preserve historical refs without force-push or deletion. W03h/W03i cumulative acceptance pending. Historical release publication guard remains unchanged.

## W03h/W03i acceptance

Verified head 3d9f4b0dffb6f4c45cf96fefa56aa8ff4117ea79 passed all six mandatory jobs (native 48606495852, Godot 48606495979); candidate 16434547061 (23,651,827 bytes) present, publication skipped. Main fast-forwarded to this SHA; subsequent W03j staged changes await CI. Physical acceptance remains open.

## W03j acceptance

Verified head 8df2f1da495ec76e8ca847fd137aef2803df18dd: native 48612658400 and Godot 48612658394 passed six mandatory jobs; candidate 16437144296 (23,676,742 bytes) available, publication skipped. Main advanced to this exact verified head. W03k cumulative CI and physical acceptance remain open.

## W03k acceptance

Verified 5a8498e58fad1f0ad8b9cc2e8b4622d9d0c2bb07: native 48622939087, Godot 48622939136, all six mandatory jobs passed. Linux 77 tests, Windows 31 tests; map load baseline recorded in W03l plan. Candidate 16444327050 (23,688,075 bytes), publication skipped. Main advanced to exact checked head; W03l pending CI. Device checks remain open.

## W03l acceptance and W03m policy

Native c4b28b8726aded05a67971a7db4c39ed5314bb75 passed 48631847570 (four jobs; Linux 77, Windows 31); signed candidate 16450346432, 23,705,370 bytes. Main advanced to the verified SHA. Author decision supersedes legacy comparisons; from W03m only Native CI gates development. W03m native runtime checks pending. Physical acceptance remains open.

## W03m acceptance

Verified 98ecb7bff9798291bcca3f0ef9e3691ec89fa5c0, native 48634714486 passed all four mandatory jobs, 78 Linux and 32 Windows tests. All 13 expedition variants passed initial native simulation and frame cadence checks. Candidate 16449489989 (23,705,570 bytes); publication skipped. Main advanced to the checked SHA. W03n rule and continuous route tests pending; physical Android checks remain open.

## W03n acceptance

Verified e0340ade7a2e2ab8c668a799c91e798256946426: native 48640390835 passed all four mandatory jobs, 78 Linux and 32 Windows tests; candidate 16453313512, 23,683,602 bytes. Both host logs report river 2556 ticks, forest route 3364 ticks, six checkpoint-rule fixtures totaling 40 goals. Main advanced to the checked SHA. W03o new route sections and staged tow pending CI; no claim of full continuous missions or Android acceptance.

## W03o recovery

Native 48645573546 on be40ce8 failed both host load suites at alpine_ascent, with matching 21,600 tick results; Android passed and candidate skipped. Main stays at W03n e0340ad. New test driver and independent CTest map cases pending. No thresholds relaxed, no release or Android physical acceptance claim.

## W03o recovery 2

Native 48649721315 (77c70cf): 14/15 host load cases, all functional tests and Android passed. Crossing trial only failed; candidate skipped. Both hosts reached z=-9.219 on bridge approach. Graded banks fix nominal deck lip; stronger center support assertion and deck telemetry pending CI. Main remains W03n e0340ad. No physical device acceptance claim.

## W03o recovery 3

Native 48652755096 on e18280c failed only crossing_trial on both hosts (lateral corridor after second checkpoint); all functional tests, Android and 14/15 load cases passed. Main retained. Replace intersecting earth lip with standard fixed inclined approach slabs and four physical pier bearings under dynamic sections. Ray geometry, initial clearance, joint count, intact constraints and full continuous crossing are mandatory; new CI pending.

## W03o acceptance

Verified bee41ba394f53c0e8dc30ee2439fa2d78fcecc48, native 48660503573 all four mandatory jobs, 90 Linux/44 Windows tests. Bridge section 4564 ticks, 175 deck support frames, 97 central support frames on both hosts, connections intact. Candidate 16463775529 (23,708,718 bytes); main advanced. W03p full route and live-fire fixtures awaiting CI, not verified yet.

## W03p acceptance

Verified 5e768e1, native 48719985157 all four mandatory jobs, 94 Linux/48 Windows tests. Full alpine and crossing gold, desert bronze, independent actual forest shots 20/20; candidate 16489952921, 23,708,849 bytes. Main advanced. W03q official loading bays and full freight pending CI. No release/device acceptance claim.

## W03q acceptance

Verified 0df6d47, native 48722606300, four mandatory jobs, 96 Linux/50 Windows tests. River freight gold 7436 ticks, quarry gold 27644 ticks, real cargo release, river 162 wet frames; candidate 16491196512. Main advanced. W03r playable patrol template and continuous combat/route acceptance pending CI. No release or physical device claim.

## W03r acceptance

Verified 35cd352, native 48728653287, four jobs, 97 Linux/51 Windows tests. Full forest patrol 8596 ticks, 8 targets, 5 goals, 20/20 hits, 1000 score; candidate 16493243764. Main advanced. W03s recommended vehicle briefing and guarded preview pending CI. No release/device acceptance claim.


### Stable release 0.1.6 — user-authorized acceptance build

Freeze content at W03s (a5d9812; native CI 48932071156 successful, candidate 16598209845). Bump game version 0.1.6/code 7, server 0.1.3/code 4; retain package IDs and existing signing-certificate guard. Stable publication on explicit main push [release-v0.1.6] only, after all mandatory CI jobs, checksum/provenance and version checks, verify published release is neither draft nor prerelease and includes both APKs. No overwrite. Manual physical-device and LAN acceptance pending; content expansion paused. See docs/releases/v0.1.6.md.


### S01 — post-0.1.6 storage stabilization (CI pending)

Release v0.1.6 at b2e3a4e published by CI 48935264413 (5/5, 97 Linux/51 Windows tests, game APK 11,498,180 bytes, server 7,180,905 bytes, all 12 assets uploaded, stable and not draft). Repeated CI 48941896483 successful; main and dev synchronized before this batch. Content remains frozen. Harden bounded document/library reads: validate limits, request at most one byte over budget, handle nonconforming zero-byte bulk reads via single-byte fallback, reject invalid stream return values, propagate provider I/O errors. Keep existing admission limit and serialized format; pre-size encoding buffer and compute CRC during writing rather than allocating another whole library copy. Guard AtomicFile writes against map/vehicle kind mismatch before opening file. Add independent old-format writer comparisons for empty, Unicode and near-limit collections, large roundtrip, boundary reads, malformed and stalled provider fixtures. No schema migration, no published artifact change, no new release. Android physical device and document provider acceptance remain open. CI pending.


### S02 — bounded persisted-byte verification (CI pending)

S01 4dacb41 passed native CI 48943954605 (four required jobs); main fast-forwarded. Replace post-AtomicFile full-buffer readback with exact streaming comparison using a 4096-byte buffer, retaining byte equality and EOF validation. Handle short and zero bulk reads, invalid counts/bytes, truncation, appended bytes and I/O failures. Regression fixtures cover exact, empty, mismatch across block boundary, truncated, trailing, short, zero, null, malformed and failing streams. No format, content or published release changes. Device acceptance remains pending.
