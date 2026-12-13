# Crafty Vehicles

Самостоятельная мобильная 3D инженерная песочница: собирайте машины из модулей, настраивайте механику и электрические цепи, испытывайте конструкции, перевозите грузы, проходите гонки и играйте по локальной сети. Собственный C++20 движок, Android/NDK/JNI, OpenGL ES 3.

## Скачать
[GitHub Releases](https://github.com/dpsmpx/Crafty_Wehicles/releases/latest) — стабильные подписанные APK и серверы. Последний подтверждённый выпуск: [0.1.7](https://github.com/dpsmpx/Crafty_Wehicles/releases/tag/v0.1.7). Основная игра: CraftyVehicles-native-preview.apk (историческое имя файла). Android 7.0+ (API 24), arm64-v8a, GLES 3.0, landscape. Отдельный APK сервера необязателен. Linux/Windows x64 выделенные серверы в том же релизе. Перед установкой сохраните важные чертежи и карты. Идентификатор приложения и ключ подписи сохраняются; полная совместимость всех экспериментальных данных не гарантируется.

## Возможности
- Конструктор: Модульные детали, 24 ориентации, балки, узлы, гибкие связи, покраска, настройки деталей, симметрия, undo/redo, шаблоны, инспектор и испытания.
- Физика 120 Гц: колёса, силовые установки, нагрев, энергия, механизмы, разрушение, груз, лебёдки и физические соединения.
- Песочницы, задания, тренировка, гонки, комбинированные миссии и локальные соревнования; большой мир, рельеф, вода, растительность, физический мост. Редактор карт, медали и история.
- Локальная библиотека, восстановление черновиков, импорт/экспорт, повторы и видеовывод (поддержка кодека зависит от устройства).
- LAN, выделенные серверы Android/Linux/Windows, обнаружение, совместное редактирование и игровые режимы; Wi-Fi Direct экспериментален. Не обещается WAN/Интернет-сервис.
- RU/EN, сенсорное управление, графические настройки. Цель 120 FPS High, не измеренный результат.

## Разработка
`main` — интегрированная база, dev/* — проверяемые задачи. Godot сохранён только как история, не является целевым backend. Сборка и тестирование: [Native engine](native_engine/README.md). [CI](https://github.com/dpsmpx/Crafty_Wehicles/actions/workflows/native-engine.yml). Не публиковать выпуск без явного разрешения.

## Документация
[TODO](TODO.md) · [Оптимизация](docs/OPTIMIZATION.md) · [Статус](docs/STATUS.md) · [Публикация и монетизация](docs/STORE_RELEASE_PLAN.md) · [Подвеска](docs/SUSPENSION_ROADMAP.md) · [Дорожная карта](docs/ROADMAP.md) · [Требования](docs/SPECIFICATION.md) · [Архитектура](docs/ARCHITECTURE.md) · [Мир](docs/WORLD_EXPANSION.md) · [Интеграция](docs/INTEGRATION_ACCEPTANCE.md) · [Android](docs/ANDROID_ACCEPTANCE.md) · [Производительность](docs/PERFORMANCE.md) · [Интерфейс](docs/UI_REDESIGN.md) · [Модели](docs/PART_MODELS_PLAN.md) · [Повторы](docs/REPLAY_ACCEPTANCE.md) · [Механизмы](docs/ACTUATOR_TUNING.md) · [Автоматика](docs/ADVANCED_AUTOMATION.md) · [Покраска](docs/PAINT.md) · [Группы оружия](docs/WEAPON_GROUPS.md) · [История выпусков](docs/releases/README.md).

Текущие задачи и отложенные работы: [TODO.md](TODO.md). Технический статус и результаты CI: [STATUS.md](docs/STATUS.md).

[Полная предыдущая редакция и история этапов](https://github.com/dpsmpx/Crafty_Wehicles/blob/bf5cf5e5eff86b3583bc9adaa6d4abebb25cc3de/README.md) (зафиксированный снимок, не текущие инструкции).
