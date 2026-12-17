# Состояние реализации — v0.9

Последняя проверка: 14.12.2026. Утверждённые решения D01–D25 не изменялись; сторонние runtime-зависимости и RPG frameworks не добавлялись. Текущий этап — P3 с одним клинком, до полной приёмки P4 не начинать.

## Фактическое состояние

| Область | Состояние | Подтверждение |
|---|---|---|
| Portable core | `GestureAccumulator`, `InputArbiter`, `AttackMachine`, `GiftBalance` | Observer переходов сохраняет все фазы при большом `dt` |
| Portable build/test на Windows/MSVC | **PASS** | CMake/CTest: 1/1 тест |
| UE5 | **INSTALLED / VERIFIED** | UE `5.8.4`, changelist `58902052`, `C:\Program Files\Epic Games\UE_5.8` |
| UE-проект / `L_CombatLab` | **CREATED** | Один runtime-модуль, Manny, Enhanced Input; бинарная карта сохранена Editor API |
| Development Editor build | **PASS** | `AMDMEditor Win64 Development`, успешное завершение UnrealBuildTool |
| UE Automation | **PASS: 10/10** | P0 3/3, P1 3/3, P2 2/2, P3 2/2; `TEST COMPLETE. EXIT CODE: 0` |
| P0 | **PASS** | Владелец подтвердил движение, камеру, четыре жеста, Q, Escape/menu и focus loss |
| P1 | **PASS** | Владелец подтвердил фазы и proxy-глефу |
| P2 | **IMPLEMENTED / AUTOMATION PASS** | 8 направлений, 3 амплитуды, коррекция ±15° в Release; физический плейтест P2 отдельно не подтверждён |
| P3, один клинок | **IN PROGRESS** | Sweep, порядок контактов, стена и дедупликация реализованы; Automation PASS, реальные контакты ожидают PIE владельца |
| P3, два клинка и мебель | **NOT STARTED** | Не входят в текущую одноклинковую проверку |
| P4–P9 | **NOT STARTED** | Переход только после ворот P3 |

PASS portable и UE Automation не заменяют PIE. Независимость реального боя от FPS не заявляется. Урона и HP пока нет: `CanApplyDamage()` открывает только окно контактов в Active, результат контакта записывается в ledger и лог.

## Среда и репозиторий

- Windows: `10.0.26300.9974`; Ryzen 5 PRO 5675U, 15.4 ГиБ RAM, интегрированная Radeon Graphics.
- Visual Studio Community 2026: `18.9.2`; MSVC `19.51.36256` (toolset `14.51.36231`); Windows SDK `10.0.26100.0`.
- UBT предупреждает, что MSVC `14.51.36256` новее preferred `14.50.35717`; сборка завершилась успешно.
- CMake/CTest: `4.5.1`; Git `2.56.0.windows.4`; Git LFS `3.8.1`.
- Репозиторий инициализирован локально, LFS настроен для `.uasset`/`.umap`. Коммитов и push не было; все исходные файлы остаются untracked до явно запрошенного коммита.
- `.gitignore` исключает `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/` и build-артефакты.
- Использованы только ресурсы установленного Third Person template Epic. Input Actions/Mapping Context создаются C++.

## Реализация P0–P2

- `Source/AMDM/Input/CombatInputComponent.h/.cpp` — адаптер portable ввода: удержание/фиксация/отмена, приоритет Menu > Magic > Guard/Attack > Camera, сброс меню/focus loss, 8 секторов и 3 амплитуды.
- `Source/AMDM/Combat/CombatLabCharacter.h/.cpp` — WASD, близкая камера, Manny, Enhanced Input, Tab; mouse delta не умножается повторно на `dt`. Одноклинковая proxy-глефа на `hand_r`, поворот по направлению.
- `Source/AMDM/Combat/CombatLabPlayerController.h/.cpp` — Escape/pause и обработка потери фокуса.
- `Source/AMDM/Combat/CombatStateComponent.h/.cpp` — Windup → Release → Active → Recovery → Idle, события фаз, коррекция yaw только в Release с суммарным пределом ±15°. После фиксации Q не отменяет атаку; `Obstacle()` переводит Active в Recovery.
- `Source/AMDM/Tests/CombatInputTests.cpp` и `CombatStateTests.cpp` — автоматические проверки P0–P2 и фаз.
- `lab/include/amdm/CombatCore.hpp`, `lab/tests/core_tests.cpp` — observer промежуточных переходов и portable regression test.

## Реализация P3: один клинок

- `Source/AMDM/Combat/WeaponContactComponent.h/.cpp` получает реальный transform `DebugGlaiveBlade` и выполняет box-sweep только в Active.
- Между предыдущим и текущим кадром выполняются 1–64 сегментов с интерполяцией позиции и поворота. `SweepMultiByChannel` использует `ECC_Visibility`; blocking hits сортируются по `Time`.
- `BeginAttack()` при Release увеличивает `AttackId` и очищает набор целей. Повторный контакт того же актёра с `CombatTarget` в пределах атаки не создаёт вторую запись.
- Первое нецелевое blocking-препятствие вызывает `Obstacle()` и Recovery; цель за стеной не обрабатывается после остановки.
- P3 HUD показывает `AttackId`, число уникальных целей и gate. Контакты и препятствия пишутся в `LogAMDMCombat` с `AttackId`, `TargetId`/именем препятствия и `Time`.
- `AMDM.P3.Contacts.WallAndTargetDedup100` использует настоящие `UWorld`, `UBoxComponent` и collision queries: 100 проходов стены, затем цель без стены, повторный sweep и новый AttackId.
- `Content/Maps/L_CombatLab.umap` получил сектор C: стена `(-700, 0, 100)`, цель `(-950, 0, 100)`. Сектор B со свободной целью `(650, 0, 100)` сохранён.
- `Scripts/create_combat_lab.py` теперь загружает существующую карту и обновляет её по именам актёров без дублей; новая карта создаётся только при отсутствии ассета.

## Фактические команды и результаты

### Portable core

После инициализации `vcvars64.bat` и добавления CMake в `PATH`:

```sh
cmake -S lab -B lab/build
cmake --build lab/build --config Release
ctest --test-dir lab/build -C Release --output-on-failure
```

Результат: `100% Built target amdm_core_tests`, `1/1 Test #1 ... Passed`, `100% tests passed out of 1`.

### Development Editor

```sh
"/c/Program Files/Epic Games/UE_5.8/Engine/Build/BatchFiles/Build.bat" AMDMEditor Win64 Development "-Project=C:\Users\jarrh\source\AMDM\AMDM.uproject" -WaitMutex
```

Результат P3: успешная сборка `AMDMEditor`, exit code 0.

### Обновление карты

```sh
"/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "C:\Users\jarrh\source\AMDM\AMDM.uproject" -run=pythonscript -script="C:\Users\jarrh\source\AMDM\Scripts\create_combat_lab.py" -unattended -nop4 -nullrhi -stdout -FullStdOutLogOutput
```

Первый повторный запуск завершился exit code 1: старый скрипт пытался создать уже существующий ассет и не сохранил карту. После исправления на загрузку существующего уровня: `Moving ... to .../Content/Maps/L_CombatLab.umap`, `AMDM: L_CombatLab updated and saved`, `Python script executed successfully`, exit code 0. Предупреждения относятся к deprecated `EditorLevelLibrary` UE 5.8.

### UE Automation

```sh
"/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "C:\Users\jarrh\source\AMDM\AMDM.uproject" /Game/Maps/L_CombatLab -unattended -nop4 -nullrhi -stdout -FullStdOutLogOutput -ExecCmds="Automation RunTests AMDM.; Quit"
```

Финальный результат P3: 9/9 `Result={Success}`, включая `AMDM.P3.Contacts.WallAndTargetDedup100`; `TEST COMPLETE. EXIT CODE: 0`. Проверены collision queries и ledger, но не движение прикреплённого клинка в PIE.

### PIE

```sh
"/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "C:\Users\jarrh\source\AMDM\AMDM.uproject" /Game/Maps/L_CombatLab -pie -stdout -FullStdOutLogOutput
```

P0/P1 подтверждены владельцем. P3 PIE запущен для ручной проверки; результат пока **NOT RUN**. Аудиоустройство может заменяться null audio, к контактам это не относится.

## Ручная проверка P3

1. Подойти к свободной цели B справа от старта. Выполнить атаку так, чтобы клинок прошёл через куб. В Active `Targets` увеличивается не более чем на 1; повторные sweep той же атаки не добавляют записи. Следующая атак получает новый `AttackId` и может снова зарегистрировать цель.
2. Подойти к сектору C слева, держа стену между персонажем и целью. При контакте клинка со стеной фаза переходит Active → Recovery, в логе есть `Obstacle`, `Targets` остаётся 0.
3. Атаковать цель C, обойдя стену: допускается одна запись `Contact` на атаку.
4. Если клинок визуально не достаёт до куба или пересекает его вне Active, это фиксируется как дефект/ограничение proxy, а не как PASS.

## Настройка жеста после замечания владельца

Владелец сообщил о скачках preview и слишком большом ходе мыши. `CombatInputComponent::PreviewYaw()` теперь возвращает непрерывный `atan2` накопленного смещения; дискретный сектор по-прежнему определяется portable resolver при фиксации. `GestureSensitivity` уменьшен с `0.004` до `0.0025`: пороги Short/Medium/Long соответствуют примерно 48/180/340 raw mouse units вместо 30/113/213. Минимальный жест стал немного длиннее, средний и длинный — короче. Это первая калибровка, удобство ожидает физической проверки.

Повторная сборка `AMDMEditor Win64 Development`: PASS. UE Automation: 9/9 Success, exit code 0; `EightDirectionsAndThreeAmplitudes` дополнительно проверяет непрерывный угол без изменения сектора. После повторного замечания владельца лог подтвердил загрузку новой `UnrealEditor-AMDM.dll`. Добавлено `RInterpTo` отображаемой позы к целевому повороту со скоростью 18 и `DeltaSeconds`; физический sweep использует тот же сглаженный компонент клинка. Повторная сборка и Automation 9/9 PASS, PIE перезапущен; визуальная плавность ещё не подтверждена.

### Удалённая диагностика живого PIE

Через UE Python Remote Execution подключились к `CombatLabCharacter` и передали последовательные векторы через реальный обработчик `Look`. Подтверждены владение `Attack`, накопление смещения и последовательный поворот без скачков по секторам: в логе, например, pitch меняется `-12.032`, `-13.035`, `-14.037`, `-15.040`, а в другой серии `-83.222`, `-84.225`, `-85.227`, `-86.230`, `-87.233`. Следовательно, текущий `PreviewYaw` и `RInterpTo` вычисляют непрерывный угол; это не подтверждает плавность физической мыши у владельца.

В неактивном окне PIE обнаружен `dt=0.125` (3 FPS), что само даёт видимые рывки. В активном окне во время probe наблюдалось примерно 20–40 FPS; это не benchmark и не доказательство FPS-независимости. Временные `UFUNCTION`, `DebugLook` и настройка Remote Execution удалены, probe-скрипты и снимки очищены. Чистая Development Editor сборка: `Result: Succeeded`, exit code 0; UE Automation: 9/9 Success, `TEST COMPLETE. EXIT CODE: 0`. Чистый PIE запущен для повторной физической проверки. P3 остаётся **IN PROGRESS**.

### Процедурная траектория proxy

По повторному замечанию владельца реализован `Source/AMDM/Combat/GlaiveMotion.h/.cpp`: Windup следует за жестом, Release плавно переводит текущую позу в замах, Active проводит дугу 130° с перемещением и амплитудным вылетом, Recovery возвращает клинок из фактической позы в Idle. Это процедурная debug-анимация proxy, не authored skeletal montage или готовый боевой набор. Направление, восемь секторов, коррекция ±15° и сюжетные профили не изменялись.

`AttackMachine::PhaseProgress()` передаёт фактический прогресс фазы без дублирования формул таймера. В `BeginPlay` задан порядок `CombatState → Character/GlaiveMotion → WeaponContacts`, поэтому sweep читает новую позу видимого клинка. Урон по-прежнему не реализован, gate открывается только в Active.

`AMDM.P3.Motion.PhaseTrajectoryContinuity` проверяет восемь направлений, 60 выборок Active, конечные transform, стыки Release/Active и Active/Recovery и возврат в Idle. Development Editor: `Result: Succeeded`, exit code 0. Portable MSVC: 1/1 PASS. UE Automation: 10/10 Success, `TEST COMPLETE. EXIT CODE: 0`. PIE запущен с `MSYS2_ARG_CONV_EXCL=*`, чтобы Git Bash не преобразовывал `/Game/Maps/L_CombatLab` в локальный путь. После отсутствия видимых изменений Unreal Editor был полностью закрыт, повторно собран и перезапущен; HUD получил маркер `P3 MOTION`, лог подтверждает загрузку проектной `UnrealEditor-AMDM.dll`. Физическая плавность и контакты ещё не подтверждены; P3 остаётся **IN PROGRESS**.

### Непрерывный отклик Windup на малый жест

Повторный C++ probe показал, что `Move` работает во время Windup: персонаж развивал скорость 450 и остановился у `x=557.518` перед целью B около `x=650`; это столкновение, а не отказ движения. Прежний preview использовал только `atan2`, поэтому радиальное движение вдоль уже выбранного направления не меняло позу даже после dead zone. `PreviewYaw()` больше не ждёт resolver: угол вычисляется для любого конечного накопленного смещения. `FGlaiveMotion::Advance` дополнительно получает длину жеста и плавно отводит клинок в Windup. Resolver восьми секторов, минимальная длина фиксации `0.12`, амплитуды и ограничение коррекции ±15° не изменены. Чувствительность физической мыши повторно не изменялась.

Automation дополнен проверками видимого отклика до dead zone и невозможности commit коротким жестом. Portable CMake/MSVC build и CTest: **1/1 PASS**. Свежий PIE probe через настоящие C++ `Look`/gesture handlers с `-UseFixedTimeStep -FPS=60` подтвердил ненулевое перемещение pivot уже при `Gesture=0.01`, последовательные позы каждого кадра и прохождение Release → Active → Recovery. Это подтверждает кодовый путь и математическую непрерывность при фиксированном шаге, но не физическую плавность мыши и не независимость игры от FPS. Временные UFUNCTION, local Python Remote Execution и все созданные probe-файлы после замера удалены. Чистая Development Editor сборка после очистки: `Result: Succeeded`, exit code 0. Первый Automation выявил ошибку нового test expectation (`12` вместо четырёх ранее выполненных commit); константа исправлена без изменения runtime, повторный полный прогон: **10/10 Success**, `TEST COMPLETE. EXIT CODE: 0`. Обычный PIE без фиксированного timestep перезапущен; лог подтверждает загрузку проектной DLL и вход в `UEDPIE_0_L_CombatLab`. P3 остаётся **IN PROGRESS** до ручной проверки владельца и реальных контактов.

### Оси траектории и привязка хвата

Владелец подтвердил возросшую плавность, но обнаружил перепутанные плоскости движения и отрыв оружия от руки. Причина в коде: поза рассчитывалась в локальных осях `hand_r`, а смещение до 70 см применялось непосредственно к socket pivot. Теперь `FGlaiveMotion` рассчитывает вращение в осях персонажа, `ACombatLabCharacter` преобразует его в world rotation, а локальная позиция pivot всегда равна нулю. Горизонтальная компонента жеста задаёт горизонтальную дугу, вертикальная — подъём/опускание; размах применяется к соответствующим компонентам направления, а не к общему углу. Движение вычисляется для кончика клинка вокруг неподвижного хвата. Это по-прежнему процедурный proxy, не authored skeletal/IK animation.

`AMDM.P3.Motion.PhaseTrajectoryContinuity` дополнен проверками нулевого смещения хвата, движения blade tip, сохранения высоты при горизонтальном замахе, вертикальных ударов вверх/вниз без бокового поворота и малых жестов. Development Editor: `Result: Succeeded`. Первый прогон новой активной дуги остановился на чрезмерном ожидании разности высот восходящего удара; порог проверки уточнён по знаку подъёма, runtime не менялся. Повторный полный Automation: **10/10 Success**, `TEST COMPLETE. EXIT CODE: 0`. Физическое соответствие направлений и хвата ожидает повторной проверки владельца; P3 остаётся **IN PROGRESS**.

## Следующая задача

Получить физическое подтверждение одноклинкового P3. Затем отдельно расширить T08 на мебель и дедупликацию `(AttackId, TargetId)` двух клинков. До завершения этих ворот P4, профили кампании, производство мира и сюжета не начинать.
