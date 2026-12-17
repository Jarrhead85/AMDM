# Technical Design — UE5

**ПРОЕКТ:** архитектура для одиночной игры. Конкретная версия UE5 и зависимости фиксируются после проверки совместимости с ассетами и инструментами; не предполагается, что прототип уже собран. C++ — детерминированное ядро; Blueprints — контент и настройка; без внешних LLM в игровом runtime.

## Модульные границы

| Логическая подсистема | Ответственность | Не делает |
|---|---|---|
| Input | Enhanced Input, контексты и жесты | не вычисляет урон |
| Combat | состояние, траектории, контакты | не начисляет XP напрямую |
| Abilities | GAS, эффекты, ресурсы и теги | не определяет сюжет |
| Progression | XP, навыки, условия, практика | не управляет анимацией |
| GiftBalance | события практики, форма и гармония | не меняет ввод |
| Narrative | квесты, факты, последствия, диалоги | не читает UI |
| World | время, погода, расписания, переходы | не изменяет канон произвольно |
| Persistence | DTO, миграции, сохранения | не сохраняет указатели Actor |
| Presentation | UMG, камера, звук, анимация | не источник истины |

Начать с одного runtime-модуля с логическими папками и тестами; выделять плагины по мере стабилизации границ, не строить десятки модулей сразу. `UGiftBalanceComponent`, `UMasteryComponent`, `UExperienceComponent`, `UKnowledgeComponent`, `UQuestSubsystem`, `USkillDefinition`, `UGiftBalanceSettings` — предлагаемые собственные имена; GAS `UAbilitySystemComponent`, `USaveGame` — движковые классы. Время жизни состояния героя не должно зависеть от Pawn: долгоживущий character record хранится в игровом состоянии/сервисе и привязывается при possession. World events через явные интерфейсы и gameplay tags; не создавать глобальную шину для любой мелочи.

## Data-driven контракты

| Запись | Минимальные поля |
|---|---|
| AttackDefinition | ID, направление, хват, амплитуда, монтаж, окна фаз, collision profile, стоимость |
| SpellDefinition | ID, GestureId, теги, стоимость, эффект, ограничения, ссылка на канон/оригинал |
| SkillDefinition | ID, ветвь, ступень, XP, prerequisites, knowledge/practice gates, grant |
| QuestDefinition | ID, actor POV, nodes, условия, бюджет XP, outcomes, canon lock |
| RewardEvent | EventId, source, recipient, amount, applied flag |
| GiftPracticeEvent | ID, encounter, actor, type, weights, meaningful flag |
| CharacterRecord | ID, resources, skills, XP, gift balance, gear, facts, relationships |
| SaveEnvelope | schema version, build version, world state, character records, quest ledger, reward ledger, RNG state |

Primary Data Assets / Gameplay Tags для контента; Data Tables допустимы для простых параметров. Стабильные IDs, валидация уникальности, отсутствующих зависимостей, циклов навыков, недостижимых квестов. Не хранить локализованные имена как ключи. UMG только отображает state и отправляет команды. Combat sweeps и fixed-step/интерполяция для контактов, Animation Montage, Control Rig, IK, Motion Warping ограниченно, Niagara и MetaSounds по мере необходимости. AI: StateTree или Behavior Tree после выбора одного решения на прототипе; восприятие и локальные состояния.

## Сохранения

Свободно вне боя, автосохранение на стабильных границах. Снимок транзакционно включает XP, покупки, квесты и ledger событий; никакого повторного начисления при загрузке. Запись во временный файл/слот и подтверждение после успешной сериализации; резервная предыдущая версия; проверка и миграция схемы. Не сохранять ссылки на временные Actors; восстанавливать по ID. Проверить восстановление состояния каждого героя, времени мира, закрытых квестов и DGS. RNG seed для отложенных событий сохраняется. Включить graceful error при несовместимом/повреждённом сохранении. Не обещать атомарность файловой операции без проверки платформы.

## Контроль качества

Automation tests: чистая математика жестов и DGS, prerequisite graph, XP idempotency, квестовые переходы и миграции. Functional tests: столкновения на 30/60/120 FPS, camera clipping, lock-on, конфликт контекстов, смена героя, проверка сохранений. Editor validation для Data Assets. CI: сборка Development Editor, smoke тесты на машине с UE, логи, reproducible build; GPU/ассеты требуют подходящего runner. Unreal binary assets через Git LFS, `.uasset`/`.umap` с дисциплиной блокировок, не коммитить DerivedDataCache, Intermediate, Saved, Binaries; плагины/лицензии отдельно. Приоритет контрольной сборки над красивыми скриншотами. До прототипа никакие FPS/качество анимаций не подтверждены.

## Контракт вооружения (ПРОЕКТ, D24)
`WeaponProfileDefinition`: стабильный WeaponProfileId, AttackDefinition IDs, grip/animation set, collision zones, compatible skill tags, input mapping, unlock event ID. `CharacterRecord`: unlocked profile IDs, equipped profile ID, inventory and gear state. `StoryWeaponUnlockEvent`: EventId, CharacterId, ProfileId; идемпотентное открытие без XP, сохраняется вместе с квестом. Один gesture interpreter, state machine, damage resolver и DGS для всех профилей. Доступ к профилям в Combat Lab не изменяет состояние кампании. Проверки: смена героя и загрузка, отсутствие преждевременного открытия, сохранение навыков, столкновения и дедупликация для всех профилей.

## Внешние зависимости (ПРОЕКТ, D25)
Кандидат UE 5.8.x stable + Third Person C++, GASP отдельно. Не использовать Lyra/ALS как обязательный framework. MeleeTrace только после проверки контактов и через собственный адаптер; G05 DlgSystem и G06 FlowGraph — authoring, не authoritative state. GAS/Input/AI/PCG — штатные механизмы. Сначала чистая сборка, затем отдельные spikes; см. [ASSET_PIPELINE](ASSET_PIPELINE.md) и [DEPENDENCY_LOCK](DEPENDENCY_LOCK.json). Ни одна зависимость не принята автоматически.

## Portable spike v0.9
См. [lab](../lab/README.md) и [Combat Lab](GLAIVE_COMBAT_LAB.md). Переносимое ядро C++17 проверено отдельно; интеграция через UE-адаптеры и Automation tests. Не считать реальные столкновения реализованными.
