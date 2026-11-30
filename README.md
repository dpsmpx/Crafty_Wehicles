# Crafty Vehicles

Мобильная 3D инженерная песочница на Godot 4 / GDScript.

- [Техническое задание](docs/SPECIFICATION.md)
- [Архитектура](docs/ARCHITECTURE.md)
- [План разработки](docs/ROADMAP.md)

Открыть `project.godot` в Godot 4.5.1 (Compatibility renderer). F6/F5 — запуск проекта. Первая версия в разработке. Не считать APK или физическое тестирование подтверждёнными до успешной сборки и проверки на устройстве.

### Android-сборки
CI на `main` создаёт подписанный ARM64 APK версии 0.1.0-alpha.1 (versionCode 13). Артефакт `CraftyVehicles-android-signed` содержит APK, SHA-256 и отпечаток сертификата. Необходимы репозиторные секреты `KEYSTORE_BASE64`, `KEYSTORE_PASSWORD`, `KEY_ALIAS`, `KEY_PASSWORD`. PR используют временную debug-подпись. Переход с debug-подписи на постоянную может потребовать удаления старой установки; перед этим сохраните чертежи. Официальный релиз и приёмка Android пока не выполнены.

Тестовая приёмка: [ANDROID_ACCEPTANCE.md](docs/ANDROID_ACCEPTANCE.md). Сборка-кандидат не является официальным релизом.
