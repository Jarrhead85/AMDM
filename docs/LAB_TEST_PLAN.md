# Combat Lab — реестр приёмки

| ID | Проверка | Текущий результат |
|---|---|---|
| T01 | 4/8 секторов; 100 повторов на 30/60/120 порциях синтетического ввода | PASS portable; PASS UE Automation; отдельный ручной P2 не подтверждён |
| T02 | пустой/короткий жест, 3 амплитуды, неверная конфигурация, invalid delta | PASS portable + UE amplitude tests; тайминги Short/Medium/Long проверены |
| T03 | эксклюзивный контекст, меню, focus loss | PASS portable; PASS UE Automation; PIE меню без отложенной атаки; ранее подтверждено владельцем |
| T04 | windup/commit/cancel, active/recovery, obstacle event, дробление времени | PASS portable + observer events; PASS UE Automation; непрерывный preview, дуги и 120 Гц подшаги проверены |
| T05 | DGS симметрия и границы, 10 односторонних встреч, 4 смешанных | PASS portable |
| T06 | повтор ID, forced/empty/spam, snapshot, резкая смена, Harmony hybrid only | PASS portable; агрегирование и SaveGame NOT RUN |
| T07 | чистая сборка UE, запуск карты и два режима камеры | PASS: Development Editor `-clean` и полная сборка; P0/P1 подтверждены владельцем |
| T08 | реальные контакты, 100 проходов стены, дедупликация на двух клинках | PARTIAL: один клинок, B/C, угловой sweep, окна, дедупликация и 30/60/120 pose+contact PASS; два клинка и мебель NOT RUN |
| T09 | 4 профиля, независимость кампании, unlock ledger | NOT RUN |
| T10 | распознавание двух магических фигур, time dilation, пауза, ошибки | NOT RUN |
| T11 | NPC и читаемость, ручные плейтесты, packaged build | NOT RUN |

18.12.2026, UE 5.8.4: чистая сборка `AMDMEditor Win64 Development` — PASS; общий Automation — **14/14 Success**, `TEST COMPLETE. EXIT CODE: 0`; portable CMake/CTest — **1/1 PASS**.

Дополнительно выполнен OS-ввод в PIE: активное окно, IK и завершение атаки без отложенной атаки после меню подтверждены. В standalone-прогонах: B — `Contact`, `Targets=1`; C — `Obstacle`, `Targets=0`. Это не заменяет ручную приёмку владельцем.

PASS portable относится только к `lab/tests/core_tests.cpp`, не к игровой реализации. T01–T06 объединены в один CTest executable. T07–T11 — ворота UE/интеграции. Не заменять интеграционные проверки unit-тестами.
