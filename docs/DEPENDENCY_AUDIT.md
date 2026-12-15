# CV-OPT-30: аудит зависимостей активного native backend

База: e2baa69, CI 49238807250 success. Проверены CMakeLists.txt, native-engine.yml, build-openssl.sh, оба Android package scripts. Это аудит объявленных зависимостей и процесса поставки, не SBOM, не полный аудит лицензий ресурсов и не заключение о безопасности версий.

| Компонент | Использование и доказательство | Статус |
|---|---|---|
| OpenSSL SSL + Crypto | CMake find_package(OpenSSL 3.0 REQUIRED), OPENSSL_USE_STATIC_LIBS TRUE, cv_core INTERFACE | Сохранить TLS; статический режим запрошен, фактические импорты проверяются отчётом |
| Android OpenSSL 3.5.9 | SHA-256 603f5602e2eef00d77fbd429d34dcd5822bb301757a1bc9cdb24c670f1eb859a, android-arm64 API 24, no-shared/no-tests/no-module | Закреплён источник и хеш; cache по скрипту/ABI/API/NDK; LICENSE.txt в обоих APK |
| Windows OpenSSL | vcpkg x64-windows-static-md, binary cache по ревизии vcpkg и ImageVersion | Версия разрешается CI runner/vcpkg; copyright в архиве сервера; не заявлять эквивалентность Android версии |
| Linux OpenSSL | Ubuntu libssl-dev, штатные подписанные APT sources | Версия определяется runner, copyright в архиве |
| GLES/EGL, Mesa | GLESv3/GLESv2 и EGL; Mesa software smoke на host; Android системные EGL/GLES | Платформенный графический backend; не включать host Mesa в Android |
| Сокеты, ws2_32, Android log | Платформенные системные API | Не заменять самодельной реализацией |
| Android SDK 35, NDK 27.2.12479018, C++ static STL, Java 8 | CMake Android arm64-v8a API 24; javac, d8, aapt2, zipalign, apksigner | Gradle/Maven не используются в активном CI; проверить notices статической STL/toolchain перед публичным релизом |
| CMake, Ninja, MSVC, Actions | Инструменты сборки | Не runtime-зависимости приложения |

## Фактические проверки кандидата

`native_engine/tools/audit_candidate.sh` запускается после проверки подписи и копирования артефактов, до создания SHA256SUMS.txt. Проверяет непустые OpenSSL notices, идентичность Android notices; извлекает обе arm64 .so без перепаковки APK; фиксирует размеры четырёх сырых дистрибутивов и двух распакованных .so, динамические секции ELF, импорт DLL PE, хеши notices. Отчёт BINARY-AUDIT.txt входит в подписанный-кандидат bundle и его контрольные суммы (не меняет APK или подпись). Не требует дополнительных загрузок пакетов. Успех первой проверки ожидается в OPT-30.

## Открытые вопросы

- Проверить первый фактический BINARY-AUDIT.txt и сопоставить imports с ожидаемыми платформенными API; отсутствие DT_NEEDED не доказывает отсутствие статически включённого кода.
- Уточнить версии host/Windows OpenSSL по фактическим сборкам, security advisories, транзитивные статические библиотеки, notices NDK libc++/compiler runtime и ресурсы.
- Исторический Godot, native_bridge/native_probe и ассеты — отдельная инвентаризация; не удалять и не считать частью активной сборки без проверки.
- Не менять TLS, протокол и линковку только ради уменьшения размера без измерений и сетевых регрессий.

## OPT-31: фактическая проверка OPT-30

CI 49241495615, artifact 16729997351: ZIP скачан, все 12 SHA256SUMS entries совпали. CI Linux нашёл libcrypto.a версии 3.0.13, Ubuntu package libssl-dev 3.0.13-0ubuntu3.18; Windows vcpkg openssl:x64-windows-static-md@3.5.10, CMake libcrypto.lib. Android pinned 3.5.9. У всех четырёх бинарников нет динамического импорта libssl/libcrypto в проверенном отчёте; Android ELF содержат определённые SSL_new, SSL_accept, SSL_connect, OpenSSL_version (readelf -Ws). Не утверждать, что версии полностью эквивалентны или проверены все CVE.

| Бинарник | Наблюдаемые импорты |
|---|---|
| Linux server | libstdc++.so.6, libm.so.6, libgcc_s.so.1, libc.so.6 |
| Android game | libEGL.so, libGLESv3.so, liblog.so, libdl.so, libm.so, libc.so |
| Android server | liblog.so, libdl.so, libm.so, libc.so |
| Windows server | CRYPT32, WS2_32, KERNEL32, USER32, ADVAPI32, MSVCP140, VCRUNTIME140, VCRUNTIME140_1, api-ms-win-crt-* |

Windows требует соответствующий MSVC runtime; не обещать полностью автономный EXE. Android не импортирует libc++_shared. Проверка notices статических runtime/ассетов остаётся открытой.

### Измерение и исправление упаковки

| Библиотека | Исходный ELF, B | Локальная копия без DWARF, B | Удалено, B |
|---|---:|---:|---:|
| libcv_native.so | 43230864 | 11937208 | 31293656 |
| libcv_server.so | 25307464 | 10107032 | 15200432 |

Суммарно 46494088 B. Прямое измерение на файлах из кандидата, не оценка APK. Локально llvm-objcopy --strip-debug, проверка readelf -W -l -d --dyn-syms (полное совпадение), проверка отсутствия debug/zdebug секций, bash -n и запуск staging script на обеих копиях. Сравнение ZIP entry с локальным raw deflate level 6: game 11480050 → 4717462 B, server 7212745 → 3905982 B; это лабораторный результат сжатия, не размер нового подписанного APK. OPT-31 применяет тот же режим NDK llvm-objcopy только к staging copy, исходный ELF остаётся в build directory в рамках runner job. Не обещать постоянное хранение debug artifacts. Фактические подписанные APK и Android runtime ещё не проверены.


## UX-ABOUT — Android notices (CI pending)
Both active native APKs now expose an offline About dialog from the game main menu/settings and the dedicated server settings. Package actual OpenSSL LICENSE.txt plus full NDK r27 NOTICE.toolchain and NOTICE from the installed toolchain, and derive version metadata from the installed OpenSSL header and NDK source.properties. Verify each asset byte-for-byte after signing and across both candidate APKs; record hashes and versions in BINARY-AUDIT.txt. Shared bounded paged reader keeps long notices navigable, no network or new Maven dependencies. Original notices may mention unlinked build-tool components; Android system libraries are provided by OS. Upstream reference: https://android.googlesource.com/toolchain/prebuilts/ndk/releases/+/ba970334de63eaf03d889886457361c022376d12/r27/NOTICE.toolchain . Historical Godot/probe, host/Windows distributions and complete transitive binary SBOM/asset audit remain distinct work, not claimed complete.


## UX-ABOUT2 — signed candidate audit, 2026-12-15
Exact SHA 1d8095043b9ec6e094743516b85549effff3e3a5, CI 49610517997 success 4/4; candidate artifact 16913348708 downloaded and inspected locally, all 12 SHA256SUMS entries matched. Game APK 12 ZIP entries and server APK 11, each one arm64 native library, classes.dex, resources/manifest, license assets and signatures; game adds build-info. No separate downloaded asset packs, Godot or third-party Java JARs in APK. Both contain identical actual upstream license files: OpenSSL.txt 10175 B SHA256 7d5450cb2d142651b8afa315b5f238efc805dad827d91ba367d8516bc9d49e7a; NDK-toolchain.txt 806124 B cbe3237be53c0a819f8df6aac5358fdee848eee3b6571b4e2ca20767ebd7465e; NDK.txt 522923 B 4d5224d1c0b54ffa88b0dc0088191638fdbb7227835095dfb98f7f66b416a323; metadata 32 B OpenSSL 3.5.9, NDK 27.2.12479018. Toolchain file includes LLVM exceptions and legacy dual MIT/University of Illinois license sections for libc++, libc++abi and compiler_rt (underscore spelling in original). Windows OpenSSL notice 10175 B matches Android text. Linux OpenSSL copyright 2543 B contains upstream authors and references Apache-2.0, Artistic and GPL-1 system files; old bundle omitted these full texts. New workflow appends the three full Debian common license files to Linux notice (including source/build-tool references without asserting they are linked), checks content markers in signed APKs and desktop notices, prints hashes/sizes and checksums. No new Maven dependencies or changes to signing. Active APK declared runtime notices covered by actual upstream files; this is not exhaustive object-level SBOM, a legal certification, or audit of historical Godot/legacy assets. On-device visual notice navigation not measured. CI for changes pending.


UX-ABOUT2 interim CI 49620777248: Android-native success (including source notice markers and post-sign byte comparisons), Windows-LAN success. Host engineering failed independently on suspension geometry, so candidate-bundle audit of combined desktop and Android outputs skipped. Do not mark the full new distribution audit complete until exact-SHA candidate succeeds.
