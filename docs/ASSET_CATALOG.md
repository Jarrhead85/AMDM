# Каталог бесплатных ресурсов и открытых зависимостей — 0.8.0

**Дата проверки публичных страниц:** 03.12.2026. **Статус:** ПРОЕКТ; ни один внешний ресурс не скачан, не установлен и не проверен сборкой UE. Бесплатность — наблюдение по публичной карточке/README, а не гарантия получения или коммерческих прав. Каталог не является lockfile. Действующие условия фиксируются владельцем при получении.

## Как пользоваться

BASE/PRIORITY — первоочередной кандидат; SPIKE — ограниченный эксперимент; ALT — запасной; REF — изучать отдельно; PROXY — временный прототип; HOLD — не импортировать до снятия блокера. P0–P9 — этапы ROADMAP, VS — vertical slice, ART — художественное производство. Все Fab-позиции ниже показывали бесплатное получение или прямо описывались поставщиком как бесплатные. Если поле лицензии не показано, требуется принять и сохранить точные условия; не приравнивать Fab к MIT/CC0.

## Реестр

### GitHub

| ID / ресурс | Версия / формат | Статус | Применение | Лицензия / ограничения |
|---|---|---|---|---|
| G01 [MeleeTrace](https://github.com/rlewicki/MeleeTrace) | UE5; 5.8 не подтверждена | SPIKE P3 | Сравнить socket sweeps с собственным backend; обе зоны, стены, дедупликация | MIT: https://github.com/rlewicki/MeleeTrace/blob/master/LICENSE; Лицензия исходников; анимации из демонстраций не входят автоматически |
| G02 [WeaponTrace-Unreal](https://github.com/getnamo/WeaponTrace-Unreal) | 5.8 не подтверждена | ALT P3 | Альтернатива G01, не подключать одновременно | MIT по репозиторию; Проверить tag/commit, LICENSE и пакетирование |
| G03 [ALS Refactored](https://github.com/Sixze/ALS-Refactored) | 4.17 → 5.7; 4.16 → 5.6 | ALT P0 | Резерв locomotion; не смешивать с GASP без обоснования | MIT: https://github.com/Sixze/ALS-Refactored/blob/main/LICENSE.md; Отдельно проверить права на бинарный контент; 5.8 не заявлена |
| G04 [Target System Plugin](https://github.com/mklabs/ue4-targetsystemplugin) | 5.1–5.3 по README | REF P0 | Идеи target scoring, переключения; собственный lock-on с арбитром жестов | MIT по README; Старые версии; не считать совместимым с 5.8 |
| G05 [DlgSystem](https://github.com/NotYetGames/DlgSystem) | 5.6–5.8 по README | SPIKE VS | Редактор диалогов; адаптер к Knowledge/CNS; UI/save собственные | MIT по репозиторию; Исходники бесплатны; marketplace binaries могут быть платными |
| G06 [FlowGraph](https://github.com/MothCocoon/FlowGraph) | 5.6/5.7/5.8: проверить release https://github.com/MothCocoon/FlowGraph/releases | SPIKE VS | Визуальный flow; собственные условия и события | MIT по репозиторию; Не вводить второй источник состояния квеста |
| G07 [GASDocumentation](https://github.com/tranek/GASDocumentation) | 5.3 по README | REF P6 | Паттерны GAS; не переносить multiplayer архитектуру целиком | LICENSE в репозитории; проверка при заимствовании; Документация не заменяет актуальные UE API |
| G08 [ActionRPGV5](https://github.com/dahlgrenmartin/ActionRPGV5) | 5.5 | REF P6 | Инвентарь/способности; не наследовать RPG уровни | MIT заявлена; исходный Epic content отдельно; Не импортировать Content из стороннего форка без прав |
| G09 [LightAwareness](https://github.com/cem-akkaya/LightAwareness) | UE5; 5.8 не подтверждена | SPIKE VS | Кандидат оценки освещённости для скрытности; шум и маскировка собственные | MIT по README; Проверить свет, Lumen, ночь, производительность |
| G10 [CoreInventoryPlugin](https://github.com/MrDrElliot/CoreInventoryPlugin) | 5.8 не подтверждена | REF/ALT VS | Модель предметов; предпочтительно свой компактный инвентарь | MIT по README; Автор предупреждает об ограниченном сопровождении |
| G11 [InventoryPluginUE5](https://github.com/alessandrobelli/InventoryPluginUE5) | 5.6+ по README | ALT VS | Резерв для inventory; не брать лишний grid/multiplayer | MIT по README; Мало данных о зрелости; проверить single-player, save |
| G12 [BlenderTools](https://github.com/EpicGames/BlenderTools) | Текущие Blender/UE проверить | SPIKE ART | Send to Unreal / UE to Rigify, ручной FBX fallback | MIT по репозиторию; Editor/DCC only; не нужен в runtime |

### Алгоритм

| ID / ресурс | Версия / формат | Статус | Применение | Лицензия / ограничения |
|---|---|---|---|---|
| G13 [$1 Unistroke Recognizer](https://depts.washington.edu/acelab/proj/dollar/index.html) | JS/C# и псевдокод; C++ порт собственный | SPIKE P6 | Шаблонное распознавание жестов магии; не для направления атаки | New BSD по авторской странице; Не использовать rotation invariance без проверки семантики символов |

### Epic

| ID / ресурс | Версия / формат | Статус | Применение | Лицензия / ограничения |
|---|---|---|---|---|
| E01 [Third Person template](https://dev.epicgames.com/documentation/en-us/unreal-engine/third-person-template-in-unreal-engine) | 5.8: проверить выбранный шаблон локально | BASE P0 | Чистый C++ Third Person, Manny/Quinn, ввод, камера | UE EULA / условия контента; Combat variant только референс |
| E03 [Lyra](https://dev.epicgames.com/documentation/en-us/unreal-engine/lyra-sample-game-in-unreal-engine) | Версия из Launcher должна совпадать | REF P6 | GAS, input, tags, UI архитектура | Epic sample; UE-only проверить в карточке; Не импортировать целый framework; оригинальная копия из Fab |
| A15 [MetaHuman Creator](https://dev.epicgames.com/documentation/en-us/metahuman/metahuman-creator) | Встроенный Creator 5.6+ | SPIKE ART | Фесс, Клара, Император и другие люди; оригинальная внешность | UE/MetaHuman terms проверить перед использованием; Права на внешность, AI и ограничения отдельно; GPU/LOD |

### Fab

| ID / ресурс | Версия / формат | Статус | Применение | Лицензия / ограничения |
|---|---|---|---|---|
| E02 [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016) | 5.8: https://www.unrealengine.com/tech-blog/download-the-latest-game-animation-sample-project-now-updated-for-ue-5-8 | P0/P1 PRIORITY | 500+ анимаций, locomotion, retargeting; перенос выборочно | Fab/Epic; условия при Add to Library; Не считать готовыми анимациями глефы; AI policy проверить |
| E04 [Content Examples](https://www.fab.com/listings/4d251261-d98c-48e2-baee-8f4e47c67091) | Версия Launcher | REF P0–VS | Материалы, IK, физика, UI; отдельный учебный проект | Epic; UE-only; В карточке Allows usage with AI: No |
| E05 [Electric Dreams Env](https://www.fab.com/listings/d79688f5-29be-4fb2-a650-2d4a813f5306) | Проверить 5.8 | REF VS | PCG, природные сцены | Fab/Epic; условия при получении; Не переносить всю карту; проверить права/NoAI |
| E06 [Project Titan](https://www.fab.com/listings/c05aac82-4c1a-4e42-96b3-be668dc40fca) | Проверить 5.8 | REF VS | Пример большого мира, не стартовый проект | Fab/Epic; условия компонентов проверить; Крупный проект, проверить отдельные ассеты |
| E07 [Slay Animation Sample](https://www.fab.com/listings/ef920974-4e1d-4ca9-afe2-277f5adcfe53) | Проверить 5.8 | REF ART | Sequencer, постановка; не копировать сцену/героев | Epic; UE-only в карточке; Allows usage with AI: No |
| E08 [Niagara Examples Pack](https://www.fab.com/listings/0e188eca-4e54-4fb2-a9ed-d8b8a565e600) | Проверить 5.8 | PRIORITY P6 | База визуальных эффектов и материалов | Fab/Epic; при получении; Условия ассетов отдельно |
| A01 [Medieval Village Megascans Sample](https://www.fab.com/listings/2e11a225-a6ea-4781-a3e1-fe975b461894) | Проверить 5.8 | PRIORITY VS | Архитектура деревни, модульное окружение | Fab/Quixel; карточка Free; Проверить NoAI/конкретную лицензию каждого компонента |
| A02 [Medieval Dungeon / Infuse Studio](https://www.fab.com/listings/c13bd0dc-ac4d-4595-b284-f81386b2e6ef) | Старый набор; migration test | PRIORITY VS | Крипта, темница, коридор для проверки коллизий | Fab; карточка Free, точная лицензия при получении; Allows usage with AI: Yes в карточке; не равно универсальной лицензии |
| A03 [Soul: Cave](https://www.fab.com/listings/75f42402-40bb-4a1b-b557-18e2c9604273) | Legacy; проверить материалы UE5 | ALT VS | Скалы, пещеры, вода | Epic free pack; условия при получении; Проверить права на компоненты |
| A04 [Maridalen Ruins](https://www.fab.com/listings/1bb299e1-fc4c-4115-b39a-dde723288d17) | Проверить 5.8 | REF VS | Руины, референс фотограмметрии | Карточка free project; лицензия при получении; PCG placeholders не весь контент; проверить зависимости |
| A05 [European Black Alder](https://www.fab.com/listings/9de7ce19-5813-42d2-a5f0-5e6447006f72) | Проверить 5.8 | PRIORITY VS | 22 варианта деревьев; ветер/сезонность | Fab/Quixel; карточка Free; Allows usage with AI: No |
| A06 [European Hornbeam](https://www.fab.com/listings/c6f917b6-ffcb-4b86-9d9f-5274ba7f6a8e) | Проверить 5.8 | PRIORITY VS | Леса и дороги, LOD/ветер | Fab/Quixel; карточка Free; Allows usage with AI: No |
| A07 [Open World Demo Collection](https://www.fab.com/listings/3262ab8f-f64a-4124-8efd-82cb19df6249) | Legacy; проверка 5.8 | ALT VS | Запасные природные ассеты | Epic; карточка Free; Проверить качество foliage/материалов |
| A10 [Medieval weapon axe and shield Set](https://www.fab.com/listings/0842eb1b-c49a-4d3c-9a57-a081944427b6) | UE format; 5.8 проверить | ALT P1 | Игровой реквизит, мечи/щиты NPC; четыре профиля Фесса моделировать отдельно | Карточка Free; точная лицензия при получении; Нет подтверждения канонического оружия; AI flag Yes |
| A12 [Paragon: Greystone](https://www.fab.com/listings/122fd7bf-6f12-4304-a930-cccbbacdaebc) | Проверить 5.8 и skeleton | REF P1 | Временный анимационный референс для NPC, ретаргетинг | Epic free UE content; ограничения бренда проверить; Не использовать как Фесса; не рекламировать игру через Paragon |
| A13 [Lowpoly Modular Armors - Free](https://www.fab.com/listings/d32023d6-cc7c-4a6b-bbc6-b0821c3d3391) | UE5 skeleton; нет анимаций | PROXY P5 | Тестовые группы NPC | Карточка Free; при получении; Allows usage with AI: No; стилистически не подходит для финала |
| A16 [Light Sampler: 14 Free Spell VFX](https://www.fab.com/listings/f8e4b97c-bc01-4437-b509-bbfaee336901) | 5.4–5.8 по описанию | ALT P6 | 14 Niagara эффектов; собственная магическая логика | Карточка Free; точная лицензия при получении; Allows usage with AI: No |
| A17 [Free Magic Niagara](https://www.fab.com/listings/d0fe50c4-6ebe-40d5-b78a-56960832f49e) | Проверить 5.8 | ALT P6 | Магические визуальные эффекты | Карточка Free; точная лицензия при получении; Allows usage with AI: No |

### Web

| ID / ресурс | Версия / формат | Статус | Применение | Лицензия / ограничения |
|---|---|---|---|---|
| A08 [Poly Haven](https://polyhaven.com/) | FBX/glTF/текстуры; импорт | PRIORITY ART | PBR материалы, HDRI, модели | CC0: https://polyhaven.com/license; Условия сайта/API отдельно; не считать весь веб-контент CC0 |
| A09 [ambientCG](https://ambientcg.com/) | PBR; импорт | PRIORITY ART | Камень, дерево, металл, ткань, земля | CC0: https://docs.ambientcg.com/license/; Проверять выбранный файл и формат normal |
| A14 [Mixamo](https://www.mixamo.com/) | FBX; ретаргетинг | ALT P1 | Второстепенные humanoid-анимации; не обещать глефу | Adobe FAQ: https://helpx.adobe.com/creative-cloud/faq/mixamo-faq.html; Нужен Adobe ID; доступ из региона проверить; raw redistribution не разрешать без сверки |
| A18 [Sonniss GDC 2026](https://gdc.sonniss.com/) | WAV, UE import | PRIORITY VS | 7.47+ GB, 347+ файлов; звуки отбирать по track list | Custom: https://sonniss.com/gdc-bundle-license/; AI/ML training запрещено; без standalone redistribution |
| A19 [Sonniss archive 2015–2024](https://sonniss.com/gameaudiogdc/) | WAV, UE import | ALT ART | Foley, ambience, удары, шаги, ветер по track list | Custom: https://sonniss.com/gdc-bundle-license/; AI/ML training запрещено; не скачивать всё сразу |
| A20 [Game-icons.net](https://game-icons.net/) | SVG/PNG; импорт | PROXY UX | Иконки 30 навыков, инвентаря и магии; финальный арт унифицировать | CC BY 3.0 / часть CC0: https://github.com/game-icons/icons/blob/master/license.txt; Обязательна атрибуция CC BY; указывать изменения |

### itch.io

| ID / ресурс | Версия / формат | Статус | Применение | Лицензия / ограничения |
|---|---|---|---|---|
| A11 [Medieval Armoury – Weapons Pack](https://isthmusgames.itch.io/medieval-armoury) | Автор заявляет UE 5.8.3 / Blender 5.2.2 | HOLD ART | 7 статических игровых моделей; только после проверки лицензии | Name your price; лицензия внутри ZIP НЕ прочитана; AI output заявлен; коммерческое право не подтверждено |

## Приоритеты по игровым областям

| Область | Первый выбор | Что остаётся нашим |
|---|---|---|
| Перемещение | E01, E02; G03 только запасной | Камера, combat locomotion, input arbiter |
| Бой | G01 против собственного sweep backend | GCS, фазы, инерция, четырёхпрофильное оружие, разрешение попаданий |
| Магия | G13, E08 | жесты, стоимость, канон, GAS эффекты, DGS |
| Диалоги и квесты | G05, G06 | факты, CNS, XP ledger, сохранения |
| Скрытность | AI Perception + G09 spike | свет, шум, погода, маскировка, розыск |
| Деревня/коридор | A01, A02 | планировка, логика заданий, стиль Мельина |
| Природа | A05, A06, A08, A09 | биомы, дороги, PCG правила, переходы |
| Люди | A15 и A13 (proxy) | лица и одежда по канону; Danu/гномы — собственные варианты rig/mesh |
| Звук | A18, A19 | музыка, озвучка, аудиорежиссура |

## Нерешённые задачи

- Нет подтверждённого бесплатного полного набора анимаций для одноклинковой и двуклинковой глефы, парных мечей и всех восьми направлений. Авторские анимации/Control Rig и ручная доводка неизбежны.
- Не найден подходящий проверенный бесплатный production-ready комплект лошади с ездой и посадкой. Оставить сюжетную езду на более поздний этап. Не подменять её неанимированной моделью.
- Не выбран финальный набор реалистичных костюмов, существ, расчленения, уникальных Мечей и глеф Фесса. Не выдавать low-poly за утверждённый стиль.
- Нет подтверждения на скачивание из региона владельца или наличие Epic/Adobe-аккаунта. Fab может менять стоимость, доступность и лицензии.
- Условия для использования стороннего контента ИИ-агентами требуют отдельной проверки; запрет на генеративное использование не запрещает обычный импорт человеком при наличии лицензии.

Машиночитаемый реестр: [ASSET_CATALOG.tsv](ASSET_CATALOG.tsv). Интеграция и лицензии: [ASSET_PIPELINE.md](ASSET_PIPELINE.md).
