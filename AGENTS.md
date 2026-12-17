# Hassle Public Mods — правила репозитория `hassle-public-mods`

## Общие ограничения

- **Не делать `git commit` / `push` / `merge` / `rebase` / `checkout` / `stash` / `reset`** и не трогать git-индекс без явной просьбы владельца.
- **Секреты не добавлять**: в публичный репозиторий не должны попадать токены, приватные ключи, логи игроков и внутренние документы.
- **Запреты SDK и CI**: запрещены прямые WinAPI-сети/потоки/инъекции/запуск процессов (в т.ч. `std::thread`, `CreateThread`), самообновление, удалённый JS (`fetch`, `eval`, `MutationObserver`), а также бинарные/скриптовые файлы внутри `mods/*/src/`, `mods/*/tests/`, `mods/*/ui/`. Обязательные тесты и сборка должны оставаться зелёными.

## Структура

- `v1/rh_workshop_sdk.h`, `v1/rh_workshop_sdk.hpp` — каноническая копия SDK v1 (синхронизируется с [`Sokolov-Dmitriy/hassle-workshop-sdk`](https://github.com/Sokolov-Dmitriy/hassle-workshop-sdk)).
- `deps/deps.json` — общий манифест allowlist-зависимостей для всех модулей.
- `cmake/workshop_plugin.cmake` — общая CMake-функция сборки всех модов из `mods/` (с изолированной папкой `generated/<target>` для `build.embed` и строгими флагами `/we4715 /we4172 /we4700 /we4789` для MSVC, `-Werror=...` для `clang-cl`).
- `cmake/standalone_CMakeLists.txt` и `cmake/standalone_CMakePresets.json` — шаблоны для автономного экспорта в релизные ветки (с тем же набором строгих флагов компилятора).
- `mods/`:
  - `clock` (`sokolovds.clock`) — часы с миллисекундами на экране.
  - `gun-pack` (`sokolovds.gun-pack`) — каталог прицелов и 3D-скинов оружия (`/guns`).
  - `skin-changer` (`sokolovds.skin-changer`) — локальная смена скина персонажа (`/skin_change`, `/skin_return`).
  - `old-cars` (`sokolovds.old-cars`) — реальные названия авто, 2D-логотипы и 3D-шильдики.
  - `car-utils` (`sokolovds.car-utils`) — авторемень, двери, двигатель и автозаправка на АЗС.
  - `minigames` (`sokolovds.minigames`) — Google Динозаврик на экране очереди подключения.
  - `speedometers` (`sokolovds.speedometers`) — приборные панели (Standard, BMW M, Mercedes-AMG, VAG) с автопереключением по марке авто и встроенным радаром.
  - `weapon-wheel` (`sokolovds.weapon-wheel`) — радиальное колесо выбора оружия в стиле GTA 5 и компактный оружейный HUD.
- `scripts/build-dev.ps1` — сборка, тесты и деплой всех или выбранных дев-плагинов.
- `scripts/export-release-branch.ps1` — сборка автономного дерева одного мода (без `assets/` и `tools/`) и создание коммита в `release/<id>/<version>`.
- `scripts/ci_check.py` — локальная и CI-проверка контракта `config.json`, стиля `rh_workshop_sdk.hpp`, PE32+ заголовков DLL (`/MT`, `WorkshopPluginInit`), `clang-tidy`, покрытия `llvm-cov` и сверки SHA-256 SDK с `Sokolov-Dmitriy/hassle-workshop-sdk`.
- `.github/workflows/ci.yml` — публичный GitHub Actions CI (`lint`, `build-msvc` + автономная сборка staged-веток всех 8 модов, `build-clang` + `llvm-cov` + `clang-tidy`, `publish-badge`).

## Требования ревью и гигиены модов

- **Раскладка файлов**: каждый мод разделён на `src/core/` (чистый домен и HTML/JS-генераторы), `src/runtime/` (файловый кэш, очереди/HTTP — при наличии), `src/plugin/` (класс `*Plugin`, связывающий `ws::Host` + `ws::Scope`), `src/main.cpp` (~20–30 строк с точками входа `WorkshopPluginInit`/`WorkshopPluginShutdown`) и `tests/` (`test_main.cpp`, автономный `fake_host.hpp`, тесты `core/` и интеграционные тесты `plugin/`).
- **Только `rh_workshop_sdk.hpp`**: весь код модов использует C++17 обёртку (`ws::Host`, `ws::Scope`, `ws::Subscription`, `ws::Notification`, `ws::CrosshairSpec`, `ws::JsEscape`), без прямых `#include "rh_workshop_sdk.h"`, `WS_HOST_HAS`, ручных `WsHandle`/`unsubscribe` и WinAPI-потоков.
- **Декларация API и команд (`requires_api` / `send_commands`)**: каждый вызов `host->*` должен быть покрыт capability в `requires_api` / `optional_api` или спецполями манифеста, а вызовы `host->send_command` обязаны декларировать разрешённые команды в `"send_commands"` в `config.json` и дублировать белый список команд в коде.
- **Правки игрового UI (`ui_modify` / `data-ws-mod` / `__wsHook`)**: все окна, которые меняет JS-рантайм, перечисляются в `ui_modify` (или `ui_replace`); добавляемые `<style>` и DOM-узлы изолируются и очищаются при выгрузке без утечек таймеров/обработчиков.
- **Ассеты и загрузка по сети**: URL в `mods/gun-pack/src/core/catalog.hpp` и `mods/old-cars/src/runtime/asset_sync.hpp` указывают на `https://raw.githubusercontent.com/Sokolov-Dmitriy/hassle-public-mods/master/mods/<mod>/assets/` и используют `network_allowlist: ["raw.githubusercontent.com"]`.

## Проверка после правок

1. Проверить контракты, стиль SDK и синхронизацию с эталонным SDK:
   `python .\scripts\ci_check.py --check-repo` (и опционально `--check-sdk-sync` для сверки с `Sokolov-Dmitriy/hassle-workshop-sdk`).
2. Запустить сборку и все юнит-тесты:
   `powershell -ExecutionPolicy Bypass -File .\scripts\build-dev.ps1 -Test`
3. Проверить PE32+ заголовки и статический `/MT` у собранных DLL:
   `python .\scripts\ci_check.py --check-dlls .\build\release\plugins`
4. Для затронутых модов проверить staging-экспорт:
   `powershell -ExecutionPolicy Bypass -File .\scripts\export-release-branch.ps1 -Mod <mod> -StageOnly`
5. При закрытой игре задеплоить дев-плагины в `Documents\Hassle Online\Workshop\dev\`:
   `powershell -ExecutionPolicy Bypass -File .\scripts\build-dev.ps1 -Deploy`
