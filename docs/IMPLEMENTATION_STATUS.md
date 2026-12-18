# Состояние реализации — v0.9 / стабилизация P3

Последняя проверка: 18.12.2026. Решения D01–D25 не изменялись. Новые плагины, RPG frameworks, runtime-зависимости, сеть и API наружу не добавлялись. P4 и последующие этапы не начинались.

## Фактическое состояние

| Область | Состояние | Подтверждение |
|---|---|---|
| Portable core | **PASS** | CMake/MSVC Release: 1/1 тест |
| UE | **VERIFIED** | UE 5.8.4, changelist `58902052`, `C:\Program Files\Epic Games\UE_5.8` |
| Чистая сборка `AMDMEditor` | **PASS** | `-clean` и последующая полная сборка `Win64 Development`, `Result: Succeeded` |
| UE Automation | **PASS: 14/14** | `TEST COMPLETE. EXIT CODE: 0` |
| P0 / P1 | **PASS** | Сохранены прежние ручные подтверждения владельца |
| P2 | **IMPLEMENTED / AUTOMATION PASS** | 8 секторов, 3 амплитуды, коррекция ±15°, непрерывный preview; отдельный ручной P2 не подтверждён |
| P3, один клинок | **FUNCTIONAL VERIFIED** | B даёт `Contact`, C даёт `Obstacle` и `Targets=0`; дедупликация и угловой sweep проверены |
| P3, два клинка и мебель | **NOT STARTED** | Ворота T08 для этих случаев остаются открытыми |
| P4–P9 | **NOT STARTED** | Не начинать до полной приёмки P3 |

DGS не изменялась. Урона, HP, XP и новых игровых систем не добавлено. `CanApplyDamage()` по-прежнему открывает только лабораторное окно контактов в `Active`; это не система нанесения урона.

## Среда

- Windows `10.0.26300.10251`; Ryzen 5 PRO 5675U, 15.4 ГиБ RAM, интегрированная Radeon Graphics.
- Visual Studio Community 2026 `18.9.2`; MSVC `19.51.36256` (toolset `14.51.36231`); Windows SDK `10.0.26100.0`.
- UBT предупреждает, что MSVC новее preferred `14.50.35717`; сборка завершается успешно.
- CMake/CTest `4.5.1`; Git `2.56.0.windows.4`; Git LFS `3.8.1`.
- `Content/Combat/Animation/ABP_CombatLab.uasset` создан Editor API и хранится через Git LFS. Промежуточные файлы, `Binaries`, `Intermediate`, `Saved` и DDC не коммитятся.

## Изменения по этапам

### 1. Диагностика ввода

- Добавлен `UCombatTelemetryComponent`: raw `Mouse2D`, нормализованная дельта, накопленный жест, контекст, `PreviewYaw`, амплитуда, целевой и фактический transform клинка, фаза и прогресс, FPS и frame time.
- OS-диагностика показала, что события не теряются: 30 движений дали `Raw=(0.70,0)`, каждое событие `0.0017`, накопление `0.0525`, контекст `Attack`. Фиксация не происходила, поскольку порог был `0.12`.
- Статическая proxy-модель без движения рук и жёсткое насыщение позы подтверждены как причины неподвижности на малой амплитуде.

### 2. Математическая модель

- Убрано насыщение `Clamp(GestureLength / 0.45, 0, 1)`: теперь используется экспоненциальный отклик без плоского участка.
- `PreviewYaw` сжимается к нейтральной позе около нуля. Классификация сектора остаётся отдельной и применяется только при фиксации.
- Добавлены разные дуги и тайминги:
  - Short: дуга 80°, `Release=0.10`, `Active=0.12`, `Recovery=0.22`.
  - Medium: дуга 130°, `Release=0.12`, `Active=0.18`, `Recovery=0.30`.
  - Long: дуга 180°, `Release=0.15`, `Active=0.24`, `Recovery=0.40`.
- Сохранены 8 направлений и коррекция только в `Release` с пределом ±15°. Повторного умножения mouse delta на `DeltaTime` нет.

### 3. Анимационный слой

- Добавлены `UGlaiveWeaponComponent` и `UCombatLabAnimInstance`.
- `ABP_CombatLab` — копия шаблонного `ABP_Unarmed`, к которой добавлены:
  - `ModifyBone(spine_02)` с additive-поворотом корпуса;
  - `TwoBoneIK(hand_r)` и `TwoBoneIK(hand_l)` с двумя точками хвата;
  - ограничение цели 55 см от плеча; направление локтя берётся из `lowerarm_*` текущего base pose.
- Исходный `ABP_Unarmed` не изменяется. Генератор идемпотентен и проверен повторным запуском.
- `ACombatLabCharacter` больше не вращает только proxy-статик-имеш: оружие и руки движутся совместно через IK.

### 4. Контакты

- `CombatStateComponent` делит время на шаги до `1/120 с` и вызывает `OnSimulationStep`.
- `GlaiveWeaponComponent` сначала обновляет фактическую позу, затем `WeaponContactComponent` выполняет sweep. Перед выходом из `Active` обрабатывается финальный кадр `progress=1`.
- Учитываются центр и обе крайние точки клинка, линейное и угловое перемещение. Число промежуточных шагов зависит от расстояния и угла.
- Добавлен канал `ECC_GameTraceChannel1` (`AMDM_Combat`) вместо `ECC_Visibility`.
- Препятствия проверяются в `Release` и `Active`; попадание по цели учитывается только в `Active`.
- Сохранены дедупликация `(AttackId, TargetId)`, сортировка по времени контакта и остановка на первом препятствии.

### 5. Архитектура и жизненный цикл

- `ACombatLabCharacter` сохраняет движение, камеру и маршрутизацию ввода; оружие, анимация и телеметрия вынесены в отдельные компоненты.
- Меню прерывает только подготовку. После фиксации атака не отменяется и не запускается повторно после закрытия меню.
- Контроллер выполняет полный tick на паузе; при закрытии меню и потере фокуса нажатые клавиши сбрасываются. При открытии меню используется `GameAndUI`, при закрытии — `GameOnly`.

## Фактические команды и результаты

### Portable core

```sh
export PATH="/c/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.51.36231/bin/Hostx64/x64:$PATH"
cmake -S lab -B lab/build
cmake --build lab/build --config Release
ctest --test-dir lab/build -C Release --output-on-failure
```

Результат: `100% Built target amdm_core_tests`, `1/1 Test #1 ... Passed`, `100% tests passed out of 1`.

### Чистая сборка

```sh
"/c/Program Files/Epic Games/UE_5.8/Engine/Build/BatchFiles/Build.bat" AMDMEditor Win64 Development "-Project=C:\Users\jarrh\source\AMDM\AMDM.uproject" -WaitMutex -clean
"/c/Program Files/Epic Games/UE_5.8/Engine/Build/BatchFiles/Build.bat" AMDMEditor Win64 Development "-Project=C:\Users\jarrh\source\AMDM\AMDM.uproject" -WaitMutex
```

Первая команда очищает target. Вторая выполняет полную сборку: `Result: Succeeded`.

### UE Automation

```sh
MSYS2_ARG_CONV_EXCL='*' "/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "C:\Users\jarrh\source\AMDM\AMDM.uproject" /Game/Maps/L_CombatLab -unattended -nop4 -nullrhi -stdout -FullStdOutLogOutput -ExecCmds="Automation RunTests AMDM.; Quit"
```

Результат: 14/14 `Result={Success}`, `TEST COMPLETE. EXIT CODE: 0`, ошибок `Result={Fail}` нет.

Проверены контекст, отмена, 4 и 8 направлений, неверный ввод, 3 амплитуды, коррекция, генератор анимации, непрерывность траектории, тайминги, фазовые события, 100 проходов стены, дедупликация, окна препятствий, угловой sweep и разбиение 30/60/120 FPS.

### PIE и функциональные контакты

Запуск выполнялся через `UnrealEditor.exe ... /Game/Maps/L_CombatLab -pie -windowed`. Ввод подавался на уровне ОС в PIE-viewport. На снимке видны `Phase: Active 18%`, `AttackId:1`, IK кистей на хвате и фактические transforms. В логе:

- `Active window opened: AttackId=1`;
- `Contact window closed: AttackId=1 SweepSteps=90 Hits=0 Targets=0`;
- фаза завершается `Recovery → Idle`; после меню новых атак нет.

Отдельные standalone-прогоны карты подтвердили:

- сектор B: `Contact: AttackId=1`, `Targets=1`, `SweepSteps=89`, `Hits=6`;
- сектор C: `Obstacle: AttackId=2`, `Targets=0`, `SweepSteps=66`, `Hits=4`.

Это проверка OS-вводом, а не ручная приёмка владельцем.

## Изменённые и добавленные файлы

- `Source/AMDM/Combat/CombatTelemetryComponent.h/.cpp` — диагностическая телеметрия.
- `Source/AMDM/Combat/GlaiveWeaponComponent.h/.cpp` — владение оружием, подшаги и позы.
- `Source/AMDM/Combat/CombatLabAnimInstance.h/.cpp` — IK-цели, сглаживание, идемпотентный генератор ABP.
- `Content/Combat/Animation/ABP_CombatLab.uasset` — бинарный Anim Blueprint.
- `Source/AMDM/Combat/GlaiveMotion.h/.cpp` — непрерывная модель, амплитуды и общий base grip.
- `Source/AMDM/Combat/CombatStateComponent.h/.cpp` — тайминги и 120 Гц подшаги.
- `Source/AMDM/Combat/WeaponContactComponent.h/.cpp` — канал, sweep, окна и диагностика.
- `Source/AMDM/Input/CombatInputComponent.h/.cpp` — preview и жизненный цикл ввода.
- `Source/AMDM/Combat/CombatLabCharacter.h/.cpp` — маршрутизация ввода и камера без дублирования оружия.
- `Source/AMDM/Combat/CombatLabPlayerController.cpp` — меню, пауза и фокус.
- `Source/AMDM/AMDM.Build.cs`, `Config/DefaultEngine.ini` — editor-only зависимости генератора и канал `AMDM_Combat`.
- `Source/AMDM/Tests/CombatAnimationTests.cpp`, `CombatInputTests.cpp`, `CombatStateTests.cpp` — новые и обновлённые проверки.

## Оставшиеся ограничения и следующий шаг

1. Владельцу нужно вручную проверить в PIE плавность, естественность IK, удобство трёх амплитуд и физические контакты. Это не заменено OS-прогоном.
2. Для T08 ещё не реализованы два клинка и мебель. До их ворот P3 не считается полностью закрытым.
3. Независимость FPS подтверждена для проверенного эталонного жеста: финальные позиция, поворот и число контактов совпадают при 30/60/120 FPS. Общая независимость всех боевых случаев не заявляется.
4. Диагностические `Active window`, `Sweep sample` и `Contact window` в `LogAMDMCombat` оставлены для ревью P3; после ручной приёмки их можно сократить.

Следующая задача — ручная приёмка одноклинкового P3, затем отдельная реализация двух клинков и мебели. P4, профили кампании, мир и сюжет не начинать.
