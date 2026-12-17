# Hassle Public Mods (`sokolovds.*`)

[![CI](https://github.com/Sokolov-Dmitriy/hassle-public-mods/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/Sokolov-Dmitriy/hassle-public-mods/actions/workflows/ci.yml)
[![Coverage](https://img.shields.io/endpoint?url=https://raw.githubusercontent.com/Sokolov-Dmitriy/hassle-public-mods/badges/coverage.json)](https://github.com/Sokolov-Dmitriy/hassle-public-mods/actions/workflows/ci.yml)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![SDK ABI v1](https://img.shields.io/badge/Hassle%20Workshop-SDK%20v1-0EA5E9)
![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6?logo=windows&logoColor=white)
![Mods](https://img.shields.io/badge/Mods-8-16A34A)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

Единый монорепозиторий публичных модов **`sokolovds.*`** для **Hassle Workshop** (SDK ABI v1).
Вся разработка ведётся в основной ветке (`master`), а каждый релиз конкретного мода выгружается в отдельную автономную ветку (`release/<id>/<version>`).

## Модули в `mods/`

| Папка | ID | Версия | Назначение |
|---|---|---|---|
| `mods/clock` | `sokolovds.clock` | `0.1.1` | Часы с миллисекундами на экране (3 стиля, расположение внизу по центру или под картой) |
| `mods/gun-pack` | `sokolovds.gun-pack` | `0.1.0` | Каталог из 520 обычных и 12 снайперских прицелов и 24 универсальных 3D-скинов оружия (`/guns`) |
| `mods/skin-changer` | `sokolovds.skin-changer` | `0.1.0` | Локальная смена скина персонажа на время сессии (`/skin_change`, `/skin_return`) |
| `mods/old-cars` | `sokolovds.old-cars` | `1.0.0` | Реальные названия марок и моделей авто в интерфейсах, 2D-логотипы в `CarsShop` и 3D-шильдики (`vehicle_badge_set`) |
| `mods/car-utils` | `sokolovds.car-utils` | `0.1.0` | Авторемень, автозакрытие дверей, автозапуск двигателя и автозаправка на АЗС |
| `mods/minigames` | `sokolovds.minigames` | `0.1.0` | Классический Google Динозаврик на экране очереди подключения |
| `mods/speedometers` | `sokolovds.speedometers` | `0.1.0` | Приборные панели (Standard, BMW M, Mercedes-AMG W222, VAG Active Info) со встроенным радаром и автопереключением по марке авто |
| `mods/weapon-wheel` | `sokolovds.weapon-wheel` | `1.0.0` | Радиальное колесо выбора оружия в стиле GTA 5 (колёсико мыши и клавиша) и компактный счётчик патронов вместо стандартного селектора |

> **Ассеты (`assets/`):** каталоги `mods/gun-pack/assets/` и `mods/old-cars/assets/` хостятся в ветке `master` (плагины докачивают их в рантайме с `raw.githubusercontent.com`) и **не** включаются в релизные ветки `release/<id>/<version>` при экспорте для Workshop CI.

## Архитектура модов

Каждый мод в `mods/<mod>/` организован единообразно поверх C++17 обёртки `v1/rh_workshop_sdk.hpp` (`ws::Host`, `ws::Scope`, `ws::Subscription`):
- `src/main.cpp` — минимальная точка входа (`WorkshopPluginInit` / `WorkshopPluginShutdown`);
- `src/core/` — чистая кроссплатформенная доменная логика и генераторы HTML/JS;
- `src/runtime/` — кэш, HTTP-загрузка и очереди скриптов (в модах с сетью/кэшем);
- `src/plugin/` — класс `*Plugin`, управляющий жизненным циклом и подписками в `ws::Scope`;
- `tests/` — юнит-тесты `core/` и интеграционные тесты `plugin/` / `runtime/` через локальный `fake_host.hpp`.

## Сборка и деплой всех дев-плагинов сразу (Windows x64)

### Вариант 1: PowerShell-скрипт (из любого окна PowerShell)

```powershell
# Собрать все 8 DLL + прогнать все юнит-тесты
.\scripts\build-dev.ps1 -Test

# Собрать и задеплоить все 8 дев-плагинов в %USERPROFILE%\Documents\Hassle Online\Workshop\dev\
.\scripts\build-dev.ps1 -Deploy

# Собрать + прогнать тесты + задеплоить (все сразу или выбранные моды)
.\scripts\build-dev.ps1 -Test -Deploy
.\scripts\build-dev.ps1 -Mod clock,gun-pack -Test -Deploy
```

### Вариант 2: CMake Presets (из `Developer PowerShell for VS`)

```powershell
cmake --preset x64-release
cmake --build --preset release      # все 8 DLL + все тестовые бинарники
ctest --preset release-tests        # все юнит-тесты
cmake --build --preset deploy-dev   # сборка + деплой всех 8 дев-плагинов
```

Собранные DLL складываются в `build\release\plugins\`.

## Выпуск релизной ветки для Workshop CI

Для каждого релиза мода `config.json` должен лежать в корне ветки. Скрипт `export-release-branch.ps1` собирает автономное дерево выбранного мода (включая `v1/`, `deps/deps.json` и `CMakeLists.txt`, без `assets/` и `tools/`), проверяет его через `scan_sources.py` и создаёт коммит в ветке `release/<id>/<version>` с сохранением истории от предыдущего релиза этого мода:

```powershell
# Сформировать/обновить ветку release/sokolovds.clock/0.1.0
.\scripts\export-release-branch.ps1 -Mod clock

# Только собрать папку для локальной проверки без git-операций
.\scripts\export-release-branch.ps1 -Mod clock -StageOnly
```

## CI и локальные проверки

На `push` и `pull_request` в GitHub Actions ([.github/workflows/ci.yml](.github/workflows/ci.yml)) запускаются три джобы:
1. **`lint` (`ubuntu-latest`)** — проверяет манифесты `config.json`, пути, отсутствие запрещённых паттернов, стиль SDK (`rh_workshop_sdk.hpp` без прямого `rh_workshop_sdk.h` и `WS_HOST_HAS`), UTF-8 BOM у `.ps1` и (как предупреждение с `continue-on-error: true`) совпадение `v1/` и `deps/deps.json` с `Sokolov-Dmitriy/hassle-workshop-sdk`.
2. **`build-msvc` (`windows-latest`)** — собирает все 8 модов (Release x64, `/W4 /we4715 /we4172 /we4700 /we4789`), прогоняет `ctest`, инспектирует PE32+ заголовки DLL (AMD64, `WorkshopPluginInit`, статический `/MT`) и проверяет автономную сборку + `ctest` каждого мода после `export-release-branch.ps1 -StageOnly`.
3. **`build-clang` (`windows-latest`)** — собирает все 8 модов через `clang-cl` с жёсткими `-Werror=...` флагами, прогоняет `ctest` со сбором покрытия тестами (`WS_ENABLE_COVERAGE=ON` + `llvm-cov`, сводка по модам пишется в Job Summary), инспекцию DLL и `clang-tidy` с профилем из `workshop-ci`.
4. **`publish-badge` (`ubuntu-latest`, только `push` в `master`/`main`)** — публикует `coverage.json` для значка покрытия в отдельную orphan-ветку `badges`.

Те же проверки можно прогнать локально из корня репозитория:

```powershell
# Проверка контрактов, стиля SDK и синхронизации с hassle-workshop-sdk
python .\scripts\ci_check.py --check-repo --check-sdk-sync

# Проверка собранных DLL в build\release\plugins
python .\scripts\ci_check.py --check-dlls .\build\release\plugins
```
