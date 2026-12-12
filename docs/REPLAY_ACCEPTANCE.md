# Replay acceptance — 0.1.7

Актуализация: 12 декабря 2026. Интегрированная база S02 (`bf5cf5e`), CI [48946176857](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/48946176857) — 4/4. Релиз 0.1.6 опубликован, 0.1.7 готовится; факт публикации определяется GitHub Releases и заданием publish-stable. Native — единственная активная реализация. Физическая приёмка Android/LAN не завершена.

Сценарии R01–R12 сохранены, актуальны для текущего Native APK; старые форматы проверять только при наличии соответствующего архива.

Automated CI is necessary but does not prove Android playback, EGL composition,
hardware encoder output, device performance, or crash recovery after a real
process kill. Record the build SHA, Android/API version, device/GPU, codec,
resolution/FPS, test replay and observed result for each run. Mark unsupported
codec tuples N/A rather than PASS.

## Device scenarios (pending physical execution)

| ID | Procedure | Required result |
|---|---|---|
| R01 | Record a sandbox run; save, reopen, seek, frame-step and switch to free camera. | Scene and camera match the recording; no skipped first sample or stale geometry. |
| R02 | Complete a training course and engineering/freight mission with auto recording enabled. | Health bars disappear at destruction; final objective, score and medal are captured. |
| R03 | Record circuit and capture competitions versus AI. Seek across a lap, ownership change and terminal outcome. | Correct gates, ownership, lap counter and win/loss/draw at recorded time; reverse seek restores earlier state. |
| R04 | Record convoy waypoint, service, towing and repair operations. | Selected vehicle, orders, markers, integrity and cargo state agree with recorded gameplay. |
| R05 | Record a LAN round, disconnect/reconnect, join another round. | No cross-session fragment or duplicate automatic capture; completed unsaved recording retained. |
| R06 | Import an older scene-only replay and CRF4–CRF9 recordings, export/share and reimport. | Old data remains readable, absent metadata is not invented, archive bytes survive roundtrip. |
| R07 | Kill app during a recording after at least two journal segments are committed; reopen and recover. | Only contiguous complete frames recovered; no overwrite of a final saved replay. |
| R08 | Export a short clip with and without HUD in each available H.264, HEVC and VP8 codec tuple. | Video decodes, text appears only when enabled and context exists, no upside-down text or clipping beyond intended ellipsis. |
| R09 | Export nonzero-start clip with recorded sound and director camera; repeat with RU and EN. | Correct objective state, camera, monotonic timestamps, audio/video alignment and frozen language. |
| R10 | Export complex convoy HUD at 360p, 720p and 1080p where supported; include 24/30/60 FPS. | Readable text with bounded layout, no unexpected scene occlusion or graphics corruption. |
| R11 | Cancel video export while rendering and while processing audio; export again. | Temporary files and EGL/codec resources released; subsequent export works. |
| R12 | Record a long dense scene until storage or duration limit; recover/save and reopen. | No OOM, archive remains within 32 MiB/30-minute limit, valid prefix retained. |

## Performance evidence

For R08–R12 record elapsed export time, clip duration, codec tuple, peak process
memory where available, recording duration/size and dropped/missed samples.
Use the same recording and settings for HUD-on/HUD-off comparisons. No fixed
performance improvement is claimed without measurements. Do not equate host
CI success with physical-device acceptance.

## Automated coverage

Host tests cover frame formats CRF1–CRF9, CRC and malformed context rejection,
mixed-version checkpoint byte parity, seek boundaries, topology, camera and
audio scheduling. JVM tests cover recovery envelope, torn/invalid segments,
idempotent retry, library preservation, video plan and shared HUD formatting.
The hosted Android build compiles actual JNI and GLES code; codec/GL pixels
require the device scenarios above.
