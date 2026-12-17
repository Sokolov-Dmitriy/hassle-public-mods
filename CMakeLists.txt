cmake_minimum_required(VERSION 3.20)
project(HasslePublicMods LANGUAGES C CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Требуется MSVC x64 на Windows")
endif()

if(NOT DEFINED WS_SDK_DIR)
    set(WS_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/v1" CACHE PATH "Папка с rh_workshop_sdk.h")
endif()
if(NOT DEFINED WS_DEPS_DIR)
    set(WS_DEPS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.workshop-deps" CACHE PATH "Общий кэш зависимостей")
endif()
if(NOT DEFINED WS_DEPS_MANIFEST)
    set(WS_DEPS_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/deps/deps.json" CACHE FILEPATH "Путь к deps.json")
endif()
if(NOT DEFINED WS_DEV_DIR)
    file(TO_CMAKE_PATH "$ENV{USERPROFILE}/Documents/Hassle Online/Workshop/dev" _DEFAULT_DEV_DIR)
    set(WS_DEV_DIR "${_DEFAULT_DEV_DIR}" CACHE PATH "Папка dev плагинов игры")
endif()

enable_testing()
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/workshop_plugin.cmake")

ws_add_workshop_plugin("mods/clock"        mod_clock)
ws_add_workshop_plugin("mods/gun-pack"     mod_gun_pack)
ws_add_workshop_plugin("mods/skin-changer" mod_skin_changer)
ws_add_workshop_plugin("mods/old-cars"     mod_old_cars)
ws_add_workshop_plugin("mods/car-utils"    mod_car_utils)
ws_add_workshop_plugin("mods/minigames"    mod_minigames)
ws_add_workshop_plugin("mods/speedometers" mod_speedometers)
ws_add_workshop_plugin("mods/weapon-wheel" mod_weapon_wheel)

add_custom_target(build-all
    DEPENDS
        mod_clock
        mod_gun_pack
        mod_skin_changer
        mod_old_cars
        mod_car_utils
        mod_minigames
        mod_speedometers
        mod_weapon_wheel
    COMMENT "Built all Hassle Public Mods plugins")

add_custom_target(deploy-dev
    DEPENDS
        mod_clock_deploy
        mod_gun_pack_deploy
        mod_skin_changer_deploy
        mod_old_cars_deploy
        mod_car_utils_deploy
        mod_minigames_deploy
        mod_speedometers_deploy
        mod_weapon_wheel_deploy
    COMMENT "Deploying all Hassle Public Mods dev plugins to ${WS_DEV_DIR}")
