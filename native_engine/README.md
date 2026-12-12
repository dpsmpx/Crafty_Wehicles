# Crafty Vehicles — Native engine
Актуализация: 12 декабря 2026. Интегрированная база S02 (`bf5cf5e`), CI [48946176857](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/48946176857) — 4/4. Релиз 0.1.6 опубликован, 0.1.7 готовится; факт публикации определяется GitHub Releases и заданием publish-stable. Native — единственная активная реализация. Физическая приёмка Android/LAN не завершена.

## Host build
Requirements: CMake ≥3.20, C++20 compiler, OpenSSL ≥3.0, Ninja optional; EGL/GLES development libraries for renderer tests.
```sh
cmake -S native_engine -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release -DCV_ENABLE_GLES=ON
cmake --build build/native
ctest --test-dir build/native -LE load --output-on-failure
ctest --test-dir build/native -L load --verbose --output-on-failure
```
Windows CI: Visual Studio 2022 x64, vcpkg openssl:x64-windows-static-md, CV_ENABLE_GLES=OFF. See exact [workflow](../.github/workflows/native-engine.yml); Windows selected targets differ from Linux.
## Android
CMake/NDK, Android SDK 35, minSdk 24, arm64-v8a. See workflow for exact compiler/toolchain invocation. package-preview.sh and android-server/package-server.sh package using persistent repository signing secrets; do not generate or expose a new key. Current target game 0.1.7/code8, server 0.1.4/code5. Both APK signatures checked against v0.1.6. 
## Server
Build cv_lan_server; `cv_lan_server --help` for current CLI. Options include bind/port, map, coop/duel/teams/service-duel/race/capture/slalom, highland, discover, players, grace, history, admin file and ticks. Use a trusted LAN and matched client/server builds. No WAN support claim.
## Structure and validation
[Architecture](../docs/ARCHITECTURE.md), [integration evidence](../docs/INTEGRATION_ACCEPTANCE.md), [device acceptance](../docs/ANDROID_ACCEPTANCE.md), [roadmap](../docs/ROADMAP.md). Native only; historical Godot checks manual and not a release gate. Host 97 tests, Windows 51 as of S02; Android compiles JNI/GLES and runs JVM checks. Release publication needs all four CI jobs, verified candidate and explicit versioned main push. 
[Полная предыдущая редакция и история этапов](https://github.com/dpsmpx/Crafty_Wehicles/blob/bf5cf5e5eff86b3583bc9adaa6d4abebb25cc3de/native_engine/README.md) (зафиксированный снимок, не текущие инструкции).
