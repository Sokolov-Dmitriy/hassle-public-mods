# Настоящие марки авто (`sokolovds.old-cars`)

Мод для **Hassle Workshop** (`sdk_abi = 1`), возвращающий реальные названия, логотипы и 3D-шильдики автомобилей:

- **Названия марок и моделей** во всех интерфейсах игры (кроме чата, телефона, репорта и полей ввода) с автообучением по `CarsShop` и диалогам с ID моделей.
- **2D-логотипы марок в `CarsShop`** (`166` оригинальных SVG).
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

## TODO
- **По итогам ревью `1.0.0` (`UI_POLICY`)**: собрать и учесть в `ui_modify` (`config.json`) все штатные окна игры, где отображаются названия и логотипы авто (помимо текущих `CarsShop`, `MainMenu`, `InventoryNew`, `Stall`, `TradeItems` — например диалоги `/cars`, гараж, тюнинг, рынок и т.п.).
- **По итогам ревью `1.0.0` (`UI_POLICY`)**: сузить область работы `ui/old_cars_rt.js` до заявленных в `ui_modify` окон (убрать глобальный обход всего `document.body` и глобальное переопределение прототипов `Element.prototype.setAttribute`, `HTMLImageElement.prototype.src`, `Node.prototype.*`, `CharacterData.prototype.data` для незаявленных окон).
