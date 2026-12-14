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
