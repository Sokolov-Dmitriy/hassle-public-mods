# Skin Changer (`sokolovds.skin-changer`)

Минималистичный плагин для **Hassle Workshop** для локальной замены скина персонажа только на время текущей игровой сессии (без меню, настроек и сохранения между сессиями).

## Команды в чате
- `/skin_change <id>` — локально заменить скин персонажа на скин с числовым ID из базы игры.
- `/skin_change` (без аргументов) — вернуть исходный скин персонажа.
- `/skin_return` — вернуть исходный скин персонажа.

## Сборка (Windows x64)

Из корня `hassle-public-mods`:

```powershell
.\scripts\build-dev.ps1 -Mod skin-changer -Test -Deploy
```
