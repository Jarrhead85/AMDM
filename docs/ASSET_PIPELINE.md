# Интеграция сторонних ресурсов и зависимостей — 0.8.0

**ПРОЕКТ, не утверждённый стек.** Предлагаемый baseline — стабильная ветка UE 5.8.x, Windows, Third Person C++. UE 5.8 выпущен 23.06.2026 ([Epic](https://www.unrealengine.com/news/unreal-engine-5-8-is-now-available)); [5.9 Preview](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes) не использовать как baseline без отдельного решения. D23 остаётся открытым до выбора конкретного патча, проверки toolchain и сборки. Версия VS/SDK/MSVC определяется документацией выбранного патча.

## 1. Build vs reuse

Ни один готовый RPG-фреймворк не заменяет GCS, DGS, MPS, CNS, knowledge-based dialogue, канонические блокировки или progression оружия D24. Начать с одного модуля и чистого проекта. Epic samples держать в отдельных проектах; мигрировать только конкретные разрешённые ресурсы со всеми зависимостями. Не сливать Lyra, ALS и GASP в один framework. GAS (GameplayAbilities, GameplayTags, GameplayTasks), Enhanced Input, UMG, IK Rig/Retargeter, Control Rig, Sequencer и Niagara используются по необходимости. Для AI сначала StateTree + AI Perception + NavMesh; EQS при доказанной необходимости. Для региона: Landscape, PCG, World Partition и Data Layers после VS, без experimental Nanite Foliage в baseline. Источники: [Epic AI](https://dev.epicgames.com/documentation/en-us/unreal-engine/artificial-intelligence-in-unreal-engine), [AI Perception](https://dev.epicgames.com/documentation/en-us/unreal-engine/ai-perception-in-unreal-engine), [PCG/World Partition](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-pcg-with-world-partition-in-unreal-engine).

## 2. Технические эксперименты

| Spike | Вход / задача | Критерий допуска | Резерв |
|---|---|---|---|
| S01 / P0 | E01 + E02: отдельный проект GASP; Manny; 2 камеры | сборка Development Editor и packaged build; одинаковое намерение ввода; locomotion не меняет боевой root motion | Third Person + собственные слои анимации |
| S02 / P3 | G01 vs native sweep; 4 профиля и препятствие | одинаковые события контакта на 30/60/120 FPS в повторяемом тесте; стены не пропускают контакт; уникальный AttackID/TargetID; зона клинка; порядок контактов | собственный backend; G02 только если G01 не прошёл |
| S03 / P6 | G13: нормализация жеста, template matcher | не спутать круг с неправильной фигурой; минимум 5 тестеров или явная пометка отсутствия плейтеста; dataset правильных/ошибочных жестов; reject неизвестный жест; нет автоматического каста | собственные directional templates |
| S04 / VS | G05: 3 подхода, facts и NPC memory | одинаковый XP; новые реплики только при facts; сохранение/загрузка в допустимых границах; русская локализация | собственный Data Asset dialogue graph |
| S05 / VS | G06: 1 квест с отложенным последствием | stable IDs, один authoritative QuestSubsystem; идемпотентный reward; состояние после load не зависит от editor graph pointers | собственная квестовая state machine |
| S06 / VS | G09: освещённость против authored light volumes | понятная разница свет/тень, ночь/день; замер CPU; никакого GPU readback каждый кадр без профилирования | простые световые объёмы + LoS/шум |
| S07 / ART | A15 + clothing; лицо и body LOD | оригинальный канонический silhouette, head/body/cloth retarget, 1 сцена с диалогом, замер GPU/VRAM | собственный rigged персонаж Blender |

### S02: границы MeleeTrace

Внешний плагин может быть только провайдером геометрических контактов. `IWeaponContactProvider` (предложенное имя) возвращает HitResult, WeaponZoneId, AttackInstanceId, порядок/время контакта. Собственный CombatResolver проверяет фазы, блок, стену, политику повторного попадания; collision mesh не источник урона сам по себе. Прокси: стартовая глефа — один клинок; меч — один; парные мечи — независимые mesh/zone IDs; двуклинковая — два конца одного оружия. Лаборатория тестирует четыре профиля до производства контента, но D24 сохраняет сюжетные открытия. Плагин не гарантирует swept blocking, точный continuous contact или независимость от FPS; это критерии проверки, не заявленные результаты.

### S03: магические жесты

$1 Recognizer — 2D сопоставление одноштриховых шаблонов, не ML runtime. В C++ портировать псевдокод или адаптировать BSD-реализацию с notices. Сохранять ориентацию/направление, если символы различаются ими; нормализовать число точек, перенос и масштаб. Порог уверенности на основе тестового набора. Многосоставные символы — отдельная задача. Направление глефы вычислять отдельно из mouse delta и combat state. Ни один плагин не получает право менять утверждённое управление или DGS.

### S04–S05: сценарий

DlgSystem/FlowGraph — инструменты авторинга, не два новых источника истины. Проектные адаптеры `IDialogueFactProvider`, `IQuestEventSink`; граф читает facts и инициирует idempotent команды. Истина — CharacterRecord, QuestSubsystem, world state, reward ledger. Canon locks и необратимые события валидирует CNS. Не начислять XP прямо из graph callback. Не записывать состояние диалога в несериализуемые ссылки.

## 3. Asset pipeline

1. Получить право на каждый файл. Сохранить карточку, дату, автора, ID/URL, лицензию, AI restrictions, версию, source checksum или build/entitlement reference, назначение и статус. Публичное наличие не равно праву на скачивание/распространение.
2. Импортировать в отдельный staging проект той же версии UE; убедиться, что нет незапрошенных плагинов/Blueprint runtime logic, отсутствующих ссылок, Editor-only зависимостей.
3. Проверить единицы (UE cm), pivot, skeleton, root motion, материалы, LOD, collision, UV, texture memory, draw calls. Для оружия — отдельные zone sockets, масштаб, grip IK, wall collision. Для зданий — проходы для камеры/навигации и коллизии, не использовать видимые mesh как единственный источник правил.
4. Мигрировать выбранные файлы, не весь демо-проект. Не редактировать vendor originals напрямую: wrappers/material instances/derived assets в `/Game/AMDM/`. Стабильные source IDs в реестре. Проверить redirectors после перемещения.
5. Smoke build и packaged build; нагрузочный тест целевого ПК. Не обещать FPS, пока нет оборудования и профилей.

### Предлагаемая структура

```text
Content/AMDM/Characters/
Content/AMDM/Weapons/
Content/AMDM/Animation/
Content/AMDM/World/
Content/AMDM/FX/
Content/AMDM/UI/
Content/AMDM/Audio/
Content/ThirdParty/<Publisher>/<Pack>/
Plugins/ThirdParty/
ThirdParty/Notices/
```

Это целевая схема, не созданные каталоги UE. Если исходный asset path жёстко зафиксирован, сохранить его и документировать исключение. Private repo + LFS и доступ только лицензированным участникам; публичный repo — собственный код/документы, разрешённые открытые зависимости и manifest без закрытого контента. Не публиковать raw Fab/Mixamo/Sonniss assets даже с LFS. Пакетирование — согласно условиям каждого источника.

## 4. Лицензии и ИИ

- MIT/BSD: сохранять copyright/license notices при копировании; не распространять сторонние демо-ассеты под лицензией кода без проверки. Нет лицензии — не заимствовать исходники или ассеты. GPL/AGPL и иные потенциально несовместимые лицензии не вводить в UE runtime без отдельной правовой проверки.
- Fab Standard: коммерческое использование в составе проекта допускается по [условиям Fab](https://www.fab.com/eula); standalone redistribution запрещено. Проверить Standard/CC BY/legacy marketplace, Personal/Professional/Reference Only, UE-only, цену в своём аккаунте. [Документация лицензий](https://dev.epicgames.com/documentation/fab/licenses-and-pricing-in-fab). Сохранять именно условия на дату получения.
- NoAI: обычный ручной импорт и использование в игре не тождественны обучению/вводу в генеративную систему. По консервативному правилу проекта не передавать NoAI или неясные сторонние модели, скриншоты, текстуры, звук и извлечённые данные внешним генеративным сервисам; агенты работают с собственным кодом, разрешёнными API, метаданными и техническими описаниями. Отдельно проверить контракт для каждого AI workflow.
- CC0: допускает широкое повторное использование; вести provenance даже без требования атрибуции. CC BY 3.0: автор, источник, лицензия, изменения, где применимо. Sonniss — media production, AI/ML training запрещено.
- Права на адаптацию книг остаются D22, независимо от прав на отдельные модели и код.

## 5. Реестр приобретений и фиксация зависимостей

[ASSET_CATALOG.md](ASSET_CATALOG.md) — исследование, не подтверждение приобретения. [DEPENDENCY_LOCK.json](DEPENDENCY_LOCK.json) — стартовый пустой реестр фактически принятых зависимостей. Агент не заполняет SHA/версию/лицензию по догадке. После одобрения владельцем: tag + полный commit SHA; LICENSE snapshot, checksum, дата, источник, тесты, scope, способ удаления, AI restrictions. Для Fab — entitlement/version и доступная история, не выдумывать SHA vendor download. Проверить чистую сборку с закреплённой версией. Обновления только отдельным PR с changelog и regression tests.

## 6. План получения

P0: Third Person, GASP отдельно; P1: модель одноклинковой глефы из простых геометрических proxy, меч proxy; P3: MeleeTrace spike; P5: тестовые NPC; P6: $1 и Niagara; P9: Combat Lab; VS: деревня A01, подземелье A02, 2 дерева, DlgSystem/FlowGraph и один содержательный квест. Не импортировать Project Titan, все Megascans, всех Paragon-героев или сотни GB аудио сразу.
