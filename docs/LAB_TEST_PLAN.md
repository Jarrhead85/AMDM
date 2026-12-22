# Combat Lab — реестр приёмки

| ID | Проверка | Текущий результат |
|---|---|---|
| T01 | 4/8 секторов; 100 повторов на 30/60/120 порциях синтетического ввода | PASS portable; PASS UE Automation (28/28); отдельный ручной P2 не подтверждён |
| T02 | пустой/короткий жест, 3 амплитуды, неверная конфигурация, invalid delta | PASS portable + UE amplitude tests; тайминги Short/Medium/Long проверены |
| T03 | эксклюзивный контекст, меню, focus loss, MenuAction на паузе, снятие делегатов | PASS portable; PASS UE Automation (`MenuAndDelegateLifecycle`); ручная PIE-проверка меню не заменяется |
| T04 | windup/commit/cancel, active/recovery, obstacle event, дробление времени, границы фаз | PASS portable + observer events; PASS UE Automation: `SubstepsSplitAtPhaseBoundaries`, `AllPhaseEventsOnLargeDelta`, `NaturalSegmentBeforeRecovery` |
| T05 | DGS симметрия и границы, 10 односторонних встреч, 4 смешанных | PASS portable |
| T06 | повтор ID, forced/empty/spam, snapshot, резкая смена, Harmony hybrid only | PASS portable; агрегирование и SaveGame NOT RUN |
| T07 | чистая сборка UE, запуск карты и два режима камеры | PASS: Development Editor `-clean` и полная сборка (20.12.2026); P0/P1 подтверждены владельцем |
| T08 | реальные контакты, 100 проходов стены, дедупликация, поза после стены, поздний Active, угловой sweep, 30/60/120, задержки кадров, **две зоны двуклинкового proxy, твёрдость мебели, проём/поворот/повторный контакт, данные карты** | **AUTOMATION PASS (28/28)**: один клинок — как прежде; две зоны — `TwoBladeZonesShareDedup`, `TwoBladeProxyBuildsAndContacts`; мебель — `FurnitureHardnessCategories`; проём/поворот/повтор/узкий проём — `DoorwayTurnAndRepeatContact`; карта — `LabSectorCContactData`. Ручная приёмка владельцем не проведена |
| T09 | 4 профиля, независимость кампании, unlock ledger | NOT RUN |
| T10 | распознавание двух магических фигур, time dilation, пауза, ошибки | NOT RUN |
| T11 | NPC и читаемость, ручные плейтесты, packaged build | NOT RUN |

21.12.2026, UE 5.8.4: инкрементальная сборка `AMDMEditor Win64 Development` — PASS; общий Automation — **28/28 Success**, `TEST COMPLETE. EXIT CODE: 0`; portable CMake/CTest — **1/1 PASS** (lab/ не менялся).

Дополнительно:

- Две зоны двуклинкового proxy (D16: два клинка, один короткий) ведут один общий `AttackId` и один леджер: обе зоны, попавшие в одну цель, дают один контакт; повторный проход и поворот на месте не дублируют; препятствие из любой зоны останавливает атаку и блокирует более поздний контакт другой зоны (проверено в обе стороны по времени).
- Твёрдость: без тега — остановка как у стены; тег `AMDM.Hardness.Light` — контакт логируется/дедуплицируется, движение не прерывается, завершение остаётся `TimeElapsed`; декор с профилем `AMDM_Decor` канал `AMDM_Combat` не отвечает вовсе.
- По-канальные отклики коллизии, выставленные Python-скриптом в commandlet, не переживают сохранение/загрузку .umap (проверено: профиль `Custom` сохраняется, отклик теряется); для декора используется именованный профиль `AMDM_Decor` из `DefaultEngine.ini`.
- Тест `LabSectorCContactData` проверяет данные **размещённой карты** (не spawn-proxy): теги, отклики канала, геометрию проёма и позиции целей за препятствиями.
- Замер стоимости sweep на кадр 50 ед.: одна зона ≈ 0.012 мс, две зоны ≈ 0.020 мс (nullrhi automation, ориентир, не perf-факт).

PASS portable относится только к `lab/tests/core_tests.cpp`, не к игровой реализации. T01–T06 объединены в один CTest executable. T07–T11 — ворота UE/интеграции. Не заменять интеграционные проверки unit-тестами. P3 не считается закрытым без ручной приёмки владельцем (PIE: метки сектора C, `amdm.Lab.TwoBladeProxy 1`, HUD `Zones`/`Light`, телеметрия `HandsGap`).
