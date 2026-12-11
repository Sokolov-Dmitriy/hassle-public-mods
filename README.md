# Настоящие марки авто (`sokolovds.old-cars`)

Мод для **Hassle Workshop** (`sdk_abi = 1`), возвращающий реальные названия, логотипы и 3D-шильдики автомобилей. Правки DOM ограничены только окнами из `ui_modify` (`config.json`) через `window.getInterface(...).$el` и цепочечный `window.__wsHook` без глобального перехвата DOM-прототипов:

- **Названия марок и моделей** в объявленных окнах интерфейса (с автообучением по `CarsShop` и диалогам с ID моделей, не затрагивая чат, телефон, репорт и поля ввода).
- **2D-логотипы марок** (`166` оригинальных SVG).
- **3D-шильдики (`badge_*`)** на моделях автомобилей через `vehicle_badge_set` (`166` текстур из оригинального клиента RADMIR CRMP).

## Сборка

Из корня `hassle-public-mods`:

```powershell
.\scripts\build-dev.ps1 -Mod old-cars -Test -Deploy
```

## Обновление ассетов из CRMP

Из корня `hassle-public-mods` (или из `mods/old-cars`):

```powershell
python mods/old-cars/tools/extract_crmp_assets.py
```

Скрипт извлекает `assets/ui_logos.zip`, `assets/badges_p*.zip` и `assets/manifest.json` из локально установленного клиента `RADMIR CRMP` в `mods/old-cars/assets/`.
