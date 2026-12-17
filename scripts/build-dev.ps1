[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Config = 'Release',
    [string[]]$Mod = @(),
    [switch]$Test,
    [switch]$Deploy,
    [string]$DevDir = '',
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$configLower = $Config.ToLowerInvariant()
$buildDir = Join-Path $repoRoot "build\$configLower"

$modMap = @{
    'clock'               = 'mod_clock'
    'sokolovds.clock'     = 'mod_clock'
    'rh-clock'            = 'mod_clock'
    'gun-pack'            = 'mod_gun_pack'
    'sokolovds.gun-pack'  = 'mod_gun_pack'
    'guns'                = 'mod_gun_pack'
    'hassle-guns'         = 'mod_gun_pack'
    'skin-changer'        = 'mod_skin_changer'
    'sokolovds.skin-changer' = 'mod_skin_changer'
    'hassle-skin-changer' = 'mod_skin_changer'
    'old-cars'            = 'mod_old_cars'
    'sokolovds.old-cars'  = 'mod_old_cars'
    'hassle-old-cars'     = 'mod_old_cars'
    'car-utils'           = 'mod_car_utils'
    'sokolovds.car-utils' = 'mod_car_utils'
    'auto-belt'           = 'mod_car_utils'
    'hassle-auto-belt'    = 'mod_car_utils'
    'minigames'               = 'mod_minigames'
    'sokolovds.minigames'     = 'mod_minigames'
    'hassle-minigames'        = 'mod_minigames'
    'speedometers'            = 'mod_speedometers'
    'sokolovds.speedometers'  = 'mod_speedometers'
    'weapon-wheel'            = 'mod_weapon_wheel'
    'sokolovds.weapon-wheel'  = 'mod_weapon_wheel'
}

$selectedTargets = @()
foreach ($m in $Mod) {
    $key = $m.Trim().ToLowerInvariant()
    if (-not $modMap.ContainsKey($key)) {
        throw "Неизвестный модуль '$m'. Доступно: clock, gun-pack, skin-changer, old-cars, car-utils, minigames, speedometers, weapon-wheel"
    }
    $t = $modMap[$key]
    if ($selectedTargets -notcontains $t) {
        $selectedTargets += $t
    }
}

function Find-VcVars64 {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $inst = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($inst) {
            $cand = Join-Path $inst 'VC\Auxiliary\Build\vcvars64.bat'
            if (Test-Path $cand) { return $cand }
        }
    }
    $candidates = Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat' -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending
    if ($candidates) {
        return $candidates[0].FullName
    }
    throw 'Не найден vcvars64.bat (Visual Studio MSVC x64)'
}

$vcvars = Find-VcVars64

function Invoke-VsCmd([string]$CommandLine) {
    $wrapped = "call `"$vcvars`" >nul && $CommandLine"
    Write-Host "> $CommandLine" -ForegroundColor DarkGray
    & cmd.exe /c $wrapped
    if ($LASTEXITCODE -ne 0) {
        throw "Команда завершилась с кодом $LASTEXITCODE"
    }
}

$targetDev = if ($DevDir) { $DevDir } else { Join-Path $env:USERPROFILE 'Documents\Hassle Online\Workshop\dev' }
$cmakeDev = $targetDev.Replace('\', '/')

$cmakeArgs = @(
    "-S `"$repoRoot`"",
    "-B `"$buildDir`"",
    '-G Ninja',
    "-DCMAKE_BUILD_TYPE=$Config",
    "-DWS_DEV_DIR=`"$cmakeDev`""
)

Invoke-VsCmd ("cmake " + ($cmakeArgs -join ' '))

$buildTargets = @()
if ($selectedTargets.Count -eq 0) {
    if ($Deploy -and -not $Test) {
        $buildTargets = @('deploy-dev')
    } else {
        # Без --target собираются все DLL и все *_tests
        $buildTargets = @()
    }
} else {
    foreach ($t in $selectedTargets) {
        $buildTargets += $t
        if ($Test) {
            $buildTargets += "${t}_tests"
        }
        if ($Deploy -and -not $Test) {
            $buildTargets += "${t}_deploy"
        }
    }
}

$buildCmd = "cmake --build `"$buildDir`""
if ($Clean) {
    $buildCmd += ' --clean-first'
}
if ($buildTargets.Count -gt 0) {
    $buildCmd += ' --target ' + ($buildTargets -join ' ')
}
Invoke-VsCmd $buildCmd

if ($Test) {
    $ctestCmd = "ctest --test-dir `"$buildDir`" --output-on-failure"
    if ($selectedTargets.Count -gt 0) {
        $regex = '^(' + (($selectedTargets | ForEach-Object { "${_}_tests" }) -join '|') + ')$'
        $ctestCmd += " -R `"$regex`""
    }
    Invoke-VsCmd $ctestCmd
}

if ($Deploy -and $Test) {
    $deployTargets = if ($selectedTargets.Count -eq 0) {
        @('deploy-dev')
    } else {
        $selectedTargets | ForEach-Object { "${_}_deploy" }
    }
    Invoke-VsCmd ("cmake --build `"$buildDir`" --target " + ($deployTargets -join ' '))
}

Write-Host ''
Write-Host 'Готово.' -ForegroundColor Green
if ($Deploy) {
    Write-Host "Дев-плагины обновлены в: $targetDev" -ForegroundColor Cyan
} else {
    Write-Host "DLL: $(Join-Path $buildDir 'plugins')" -ForegroundColor Cyan
}
