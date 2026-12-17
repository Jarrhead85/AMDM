# Combat Lab — реестр приёмки

| ID | Проверка | Текущий результат |
|---|---|---|
| T01 | 4/8 секторов; 100 повторов на 30/60/120 порциях синтетического ввода | PASS portable; PASS UE Automation 9/9; физический P2 PIE отдельно не подтверждён |
| T02 | пустой/короткий жест, 3 амплитуды, неверная конфигурация, invalid delta | PASS portable + UE amplitude tests |
| T03 | эксклюзивный контекст, меню, focus loss | PASS portable; PASS UE Automation 3/3; физический плейтест подтверждён владельцем |
| T04 | windup/commit/cancel, active/recovery, obstacle event, дробление времени | PASS portable + observer events; PASS UE Automation; continuity proxy и непрерывный отклик Windup на малый жест проверены; P1 PIE подтверждён владельцем; плавность новой траектории и obstacle из реального PIE sweep ожидаются |
| T05 | DGS симметрия и границы, 10 односторонних встреч, 4 смешанных | PASS portable |
| T06 | повтор ID, forced/empty/spam, snapshot, резкая смена, Harmony hybrid only | PASS portable; агрегирование и SaveGame NOT RUN |
| T07 | чистая сборка UE, запуск карты и два режима камеры | PASS: Development Editor, PIE и физический ввод подтверждены владельцем |
| T08 | реальные контакты, 100 проходов стены, дедупликация на двух клинках | PARTIAL: один клинок, стена и дедупликация цели — Automation PASS; реальный PIE sweep NOT RUN; мебель и два клинка NOT RUN |
| T09 | 4 профиля, независимость кампании, unlock ledger | NOT RUN |
| T10 | распознавание двух магических фигур, time dilation, пауза, ошибки | NOT RUN |
| T11 | NPC и читаемость, ручные плейтесты, packaged build | NOT RUN |

12.12.2026, UE 5.8.4: Development Editor PASS; `AMDM.P3.Contacts.WallAndTargetDedup100` PASS, общий Automation 9/9, exit code 0. Тест использует `UWorld` и collision queries, но не заменяет PIE движущегося клинка.

PASS portable относится только к тестам `lab/tests/core_tests.cpp`, не к игровой реализации. T01–T06 объединены в один CTest executable. T07–T11 — ворота UE/интеграции. Не заменять интеграционные проверки unit-тестами.
