# Интеграционная приёмка CV-OPT

Последняя подтверждённая база: OPT-30 e1cae5a, [CI 49241495615](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49241495615) 4/4; publish-stable skipped. Main 44ffdd3 является предком (+46/-0 до OPT-31). 74 ветки, открытых PR нет. 73 branch tips присутствуют в первых 300 commits истории OPT-30; feature/native-engine дополнительно проверена compare +326/-0. Все 74 tips входят в рабочую линию на момент проверки. Не удалять старые ветки; не выпускать релиз.

## Проверенные артефакты OPT-22

| ZIP артефакт GitHub Actions | Байт | OPT-02, байт |
|---|---:|---:|
| Native preview arm64 | 11932255 | 11837553 |
| Android server arm64 | 7276565 | 7250034 |
| Linux server x64 | 2738902 | 2732217 |
| Windows server x64 | 2438875 | 2438007 |
| Candidate | 24232525 | 24104658 |

Размеры — именно ZIP артефактов, не APK или установленного приложения. Все пять доступны и не expired при проверке API. Размеры немного выросли; уменьшение файлов исходников не означает уменьшение APK или ускорение. Сопоставимые аппаратные FPS, CPU, GPU, RAM, температура, энергопотребление не измерены.

## Проверенные артефакты OPT-27

| ZIP артефакт GitHub Actions | Байт | Изменение от OPT-22, байт |
|---|---:|---:|
| Native preview arm64 | 11951305 | +19050 |
| Android server arm64 | 7276555 | −10 |
| Linux server x64 | 2738902 | 0 |
| Windows server x64 | 2438875 | 0 |
| Candidate | 24251397 | +18872 |

Все пять доступны и не expired при проверке API. Это размеры ZIP, не сырых APK; Android preview ZIP вырос примерно на 0,16% с OPT-22.

## Проверенные артефакты OPT-29

| ZIP артефакт GitHub Actions | Байт |
|---|---:|
| Native preview arm64 | 11957075 |
| Android server arm64 | 7276565 |
| Linux server x64 | 2738902 |
| Windows server x64 | 2438874 |
| Candidate | 24257149 |

Все пять доступны (API, expired=false). Базовые значения OPT-02 дополнительно сверены с API CI 49108144771. Начиная с OPT-30 кандидат должен содержать BINARY-AUDIT.txt с фактическими размерами и импортами. Не путать размер ZIP с размером APK.

## Проверенные артефакты OPT-30
Кандидат artifact 16729997351 (ZIP 24258807 B), все 12 SHA256SUMS записи проверены локально. Фактические сырые размеры из BINARY-AUDIT.txt: preview APK 11948740 B; Android server APK 7271017 B; Linux 7081816 B; Windows 5927936 B. Подробные импорты и эксперимент staging: [DEPENDENCY_AUDIT](DEPENDENCY_AUDIT.md).

## Ворота интеграции

- [x] OPT-22: Linux host, Windows LAN, Android native, signed candidate.
- [x] OPT-23: CI 49211145474 success, 4/4.
- [x] OPT-24: CI 49213469809 success, 4/4.
- [x] OPT-25: накопленные изменения подтверждены полным CI 49228886303 success (4/4).
- [x] OPT-26: накопленные изменения подтверждены полным CI 49228886303 success (4/4).
- [x] OPT-27: накопленные изменения подтверждены полным CI 49228886303 success (4/4).
- [x] OPT-28: CI 49232528533 success, 4/4.
- [x] OPT-29: CI 49238807250 success, 4/4.
- [x] OPT-30: CI 49241495615 success, 4/4; отчёт скачан и проверен.
- [x] OPT-31: полный CI staging ELF, физических сценариев и импортов — [49244238812](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49244238812), 4/4; publish-stable skipped.
- [x] OPT-32: merge OPT-31 and S14, equipment refresh stability; [combined CI 49282438243](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49282438243) 4/4; main fast-forwarded to 670f1fe.
- [x] OPT-33: gameplay/convoy dialog extraction; [CI 49285665246](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49285665246) 4/4; main fast-forward 1c2c62c.
- [x] OPT-34: editor browser/dialog extraction and cached search; [CI 49292513778](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49292513778) 4/4; main fast-forward 237381f.
- [x] OPT-35: trial history presentation/model; [CI 49306523185](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49306523185) 4/4; main fast-forward 2421215.
- [x] OPT-36: exact library snapshots and guarded deletion; [CI 49343044709](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49343044709) 4/4; main fast-forward 54f4c34.
- [ ] OPT-37: bounded local library streaming and canonical readback; full CI.
- [ ] Дальнейшая декомпозиция Activity: LAN, replay UI, крупные редакторские диалоги, сохранение ownership GL/worker/UI; оставшиеся тестовые монолиты.
- [ ] Перед продвижением main повторно сравнить все актуальные ветки/PR, подтвердить отсутствие потерянных изменений, не форсировать push.
- [ ] Сверить размеры сырых APK/серверов, фактические зависимости и лицензии, профили сборки.
- [ ] Реальная Android/LAN приёмка, одинаковые сценарии CPU/GPU/RAM/FPS/потребления; не выдавать зелёный CI за результаты на устройстве.
- [ ] После интеграционного CI возобновить задачи CV-SUS и ROADMAP; публикация только по разрешению.

## Проверенные артефакты OPT-31
Все пять ZIP доступны, expired=false. Кандидат [16731720967](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49244238812/artifacts/16731720967) 14,263,419 B (OPT-30 24,258,807 B); preview ZIP 5,196,499 B; Android server ZIP 3,962,649 B; Linux ZIP 2,738,902 B; Windows ZIP 2,438,875 B. Это метаданные ZIP, не измерения сырых APK/RAM. На момент интеграции OPT-31 является потомком SUS-04B (+31/-0), S13 main (+47/-0). S14 (+1/-0 от S13) меняет три непересекающихся с OPT-31 файла. Открытых PR нет. S14 отдельный CI ещё выполняется; комбинированная ветка сохраняет обе линии как родителей, основной ref не продвигается до полного зелёного CI. Физическая приёмка не проводилась.

## OPT-32 integration confirmed
S14 CI 49281812129 and combined CI 49282438243 both passed all four required jobs. At integration 77 branch tips checked: 76 in first 300 commits, remaining feature/native-engine compare +329/-0. No open PR. Main fast-forwarded from 44ffdd3 to 670f1fe without force; repeat main CI 49285438309 running at inspection. Candidate artifact [16750940016](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49282438243/artifacts/16750940016), ZIP 14,263,629 B, all five artifacts present and non-expired. No release or physical acceptance.

OPT-33 integration: all 78 branch tips confirmed ancestors or identical (62 found in 100 recent commits, 16 verified by compare), no open PR at inspection. Main advanced without force, no publication. Physical acceptance pending.

OPT-34 integration: all 79 branch tips confirmed (63 in 100 recent commits, 16 compare), no open PR; main advanced without force. [Candidate 16754770907](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49292513778/artifacts/16754770907) ZIP 14,265,472 B; all five artifacts present and non-expired. No physical acceptance.

OPT-35 integration: all 80 branch tips confirmed (64 in 100 recent commits, 16 compare), no open PR; main advanced without force. [Candidate 16763007484](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49306523185/artifacts/16763007484) ZIP 14,267,069 B; all five artifacts present and non-expired. No physical acceptance.

OPT-36 integration: all 81 branch tips confirmed (65 in 100 recent commits, 16 compare), no open PR; main advanced without force. [Candidate 16785683273](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49343044709/artifacts/16785683273) ZIP 14,267,320 B; all five artifacts present and non-expired. No physical acceptance.

OPT-37 integrated by fast-forward d40090c after CI 49349657283 (4/4). OPT-38 SAF streaming pending CI.

OPT-38 integrated at 300fd02 after CI 49375859686 (4/4). All 83 branch tips included (67 in recent commits, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49375859686/artifacts/16801934622) 14,269,896 B; five artifacts present. OPT-39 pending CI.

OPT-39 integrated at 2e8bf17 after CI 49467899628 (4/4). All 84 branch tips included (68 in recent commits, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49467899628/artifacts/16846321073) 14,270,682 B; five artifacts present. OPT-40 pending CI.

OPT-41 prepared on OPT-40 c76ce59; OPT-40 CI 49474976489 still running, main 2e8bf17. Do not fast-forward until required jobs succeed and branch ancestry checked. OPT-41 full CI pending.

OPT-40/41 integrated at 8309fd7 after CI 49474976489 and 49476121941 (4/4 each). All 86 branch tips included (70 recent, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49476121941/artifacts/16848968342) 14,271,920 B, five non-expired artifacts. OPT-42 pending CI.

OPT-42 integrated at 74427a7 after CI 49488139715 (4/4). All 87 branch tips included (71 recent, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49488139715/artifacts/16855640637) 14,271,268 B; five non-expired artifacts. OPT-43 pending CI.

OPT-43 integrated at 48403a8 after CI 49493222506 (4/4). All 88 branch tips included (72 recent, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49493222506/artifacts/16857645736) 14,271,873 B; five non-expired artifacts. OPT-44 pending CI.

Parallel OPT-44 301a9c8 discovered before publishing overlapping work; CI 49498797443 running. OPT-45 is a direct descendant, no duplicate branch published. Main remains green OPT-43 until mandatory exact-SHA checks and ancestry review. OPT-45 pending CI.

OPT-44/45 integrated at d506b8e after CI 49498797443 and 49499017784 (4/4 each). All 90 branch tips included (74 recent, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49499017784/artifacts/16859726977) 14,273,227 B, five non-expired artifacts. OPT-46 pending CI.

OPT-46 integrated at 32cfb98 after CI 49511108447 (4/4). All 91 branch tips included (75 recent, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49511108447/artifacts/16864572961) 14,273,355 B; five non-expired artifacts. OPT-47 pending CI.

OPT-47 integrated at e8efb73 after CI 49526131938 (4/4). All 92 branch tips included (76 recent, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49526131938/artifacts/16870963709) 14,280,653 B; five non-expired artifacts. OPT-48 pending CI.

OPT-48 integrated at 9167952 after CI 49539653349 (4/4). All 93 branch tips included (77 recent, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49539653349/artifacts/16878214630) 14,283,896 B; five non-expired artifacts. OPT-49 pending CI.

OPT-49 integrated at 192ae50 after CI 49544718488 (4/4). All 94 branch tips included (78 recent, 16 compare), no open PR; non-force fast-forward. [Candidate](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49544718488/artifacts/16882327574) 14,272,573 B; five non-expired artifacts. OPT-50 pending CI.
