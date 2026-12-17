[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Mod,
    [string]$Branch = '',
    [string]$ParentBranch = '',
    [switch]$StageOnly,
    [string]$OutDir = '',
    [switch]$SkipScan
)

$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path

$aliasMap = @{
    'clock'                  = 'clock'
    'sokolovds.clock'        = 'clock'
    'rh-clock'               = 'clock'
    'gun-pack'               = 'gun-pack'
    'sokolovds.gun-pack'     = 'gun-pack'
    'guns'                   = 'gun-pack'
    'hassle-guns'            = 'gun-pack'
    'skin-changer'           = 'skin-changer'
    'sokolovds.skin-changer' = 'skin-changer'
    'hassle-skin-changer'    = 'skin-changer'
    'old-cars'               = 'old-cars'
    'sokolovds.old-cars'     = 'old-cars'
    'hassle-old-cars'        = 'old-cars'
    'car-utils'              = 'car-utils'
    'sokolovds.car-utils'    = 'car-utils'
    'auto-belt'              = 'car-utils'
    'hassle-auto-belt'       = 'car-utils'
    'minigames'              = 'minigames'
    'sokolovds.minigames'    = 'minigames'
    'hassle-minigames'       = 'minigames'
    'speedometers'           = 'speedometers'
    'sokolovds.speedometers' = 'speedometers'
    'weapon-wheel'           = 'weapon-wheel'
    'sokolovds.weapon-wheel' = 'weapon-wheel'
}

$modKey = $Mod.Trim().ToLowerInvariant()
if ($aliasMap.ContainsKey($modKey)) {
    $modFolder = $aliasMap[$modKey]
} else {
    $modFolder = $Mod.Trim()
}

$modDir = Join-Path $repoRoot "mods\$modFolder"
$manifestPath = Join-Path $modDir 'config.json'
if (-not (Test-Path $manifestPath)) {
    throw "Не найден config.json в $modDir"
}

$manifest = Get-Content -Raw -Encoding UTF8 $manifestPath | ConvertFrom-Json
$pluginId = [string]$manifest.id
$pluginVer = [string]$manifest.version
if (-not $pluginId -or -not $pluginVer) {
    throw "В $manifestPath должны быть указаны id и version"
}

if (-not $Branch) {
    $Branch = "release/$pluginId/$pluginVer"
}

$cleanupStage = $false
if ($StageOnly) {
    if (-not $OutDir) {
        $OutDir = Join-Path $repoRoot "build\stage\$modFolder"
    }
    $stageDir = $OutDir
} else {
    $stageDir = Join-Path ([System.IO.Path]::GetTempPath()) ("hpm-ws-stage-" + [System.Guid]::NewGuid().ToString('N'))
    $cleanupStage = $true
}

try {
    if (Test-Path $stageDir) {
        Remove-Item -Recurse -Force $stageDir
    }
    New-Item -ItemType Directory -Force -Path $stageDir | Out-Null

    # 1. Файлы самого мода (без assets/ и tools/ — ассеты хостятся в ветке master)
    foreach ($f in @('config.json', 'README.md')) {
        $fp = Join-Path $modDir $f
        if (Test-Path $fp) {
            Copy-Item -Force $fp (Join-Path $stageDir $f)
        }
    }
    foreach ($d in @('src', 'ui', 'tests')) {
        $dp = Join-Path $modDir $d
        if (Test-Path $dp) {
            Copy-Item -Recurse -Force $dp (Join-Path $stageDir $d)
        }
    }

    # 2. Канонический SDK v1, deps.json и автономные CMake-файлы
    $v1Dst = Join-Path $stageDir 'v1'
    New-Item -ItemType Directory -Force -Path $v1Dst | Out-Null
    Copy-Item -Force (Join-Path $repoRoot 'v1\rh_workshop_sdk.h') (Join-Path $v1Dst 'rh_workshop_sdk.h')
    Copy-Item -Force (Join-Path $repoRoot 'v1\rh_workshop_sdk.hpp') (Join-Path $v1Dst 'rh_workshop_sdk.hpp')

    $depsDst = Join-Path $stageDir 'deps'
    New-Item -ItemType Directory -Force -Path $depsDst | Out-Null
    Copy-Item -Force (Join-Path $repoRoot 'deps\deps.json') (Join-Path $depsDst 'deps.json')

    Copy-Item -Force (Join-Path $repoRoot 'cmake\standalone_CMakeLists.txt') (Join-Path $stageDir 'CMakeLists.txt')
    Copy-Item -Force (Join-Path $repoRoot 'cmake\standalone_CMakePresets.json') (Join-Path $stageDir 'CMakePresets.json')

    $gitignoreContent = @(
        'build/'
        'cmake-build-*/'
        '.workshop-deps/'
        '.idea/'
        '.vs/'
        'out/'
        '*.user'
        '*.suo'
    ) -join "`n"
    [System.IO.File]::WriteAllText((Join-Path $stageDir '.gitignore'), $gitignoreContent + "`n", [System.Text.UTF8Encoding]::new($false))

    # 3. Валидация через workshop-ci/scripts/scan_sources.py
    if (-not $SkipScan) {
        $scanScript = Join-Path (Split-Path (Split-Path $repoRoot -Parent) -Parent) 'workshop-ci\scripts\scan_sources.py'
        if (Test-Path $scanScript) {
            $pythonCmd = Get-Command python -ErrorAction SilentlyContinue
            if (-not $pythonCmd) {
                throw 'Python не найден для запуска scan_sources.py (используйте -SkipScan, если нужно пропустить)'
            }
            $scanOut = Join-Path ([System.IO.Path]::GetTempPath()) ("hpm-ws-scan-" + [System.Guid]::NewGuid().ToString('N') + '.json')
            try {
                & $pythonCmd.Source $scanScript --repo $stageDir --expected-id $pluginId --expected-version $pluginVer --out $scanOut
                if ($LASTEXITCODE -ne 0) {
                    throw "scan_sources.py вернул ошибку ($LASTEXITCODE) для $pluginId"
                }
            } finally {
                if (Test-Path $scanOut) { Remove-Item -Force $scanOut -ErrorAction SilentlyContinue }
            }
        } else {
            Write-Warning "scan_sources.py не найден по пути $scanScript — проверка пропущена"
        }
    }

    if ($StageOnly) {
        Write-Host "Собран автономный корень мода ${pluginId} (${pluginVer}): $stageDir" -ForegroundColor Green
        return
    }

    # 4. Формирование git-коммита в целевую ветку без изменения рабочего дерева и основного индекса
    $gitDirCheck = & git -C $repoRoot rev-parse --git-dir 2>$null
    if ($LASTEXITCODE -ne 0 -or -not $gitDirCheck) {
        throw "Папка $repoRoot не является git-репозиторием. Сначала инициализируйте git или используйте -StageOnly."
    }

    $parentCommit = ''
    if ($ParentBranch) {
        $resolved = (& git -C $repoRoot rev-parse --verify "$ParentBranch^{commit}" 2>$null)
        if ($LASTEXITCODE -ne 0 -or -not $resolved) {
            throw "Родительская ветка/коммит '$ParentBranch' не найден"
        }
        $parentCommit = $resolved.Trim()
    } else {
        $refs = & git -C $repoRoot for-each-ref --sort=-committerdate --format='%(refname:short) %(objectname)' "refs/heads/release/$pluginId" "refs/heads/release/$pluginId/*" 2>$null
        if ($LASTEXITCODE -eq 0 -and $refs) {
            $firstLine = ($refs | Select-Object -First 1).Trim()
            if ($firstLine) {
                $parts = $firstLine -split '\s+', 2
                if ($parts.Length -eq 2) {
                    $parentCommit = $parts[1]
                    Write-Host "Родительский релиз найден автоматически: $($parts[0]) ($parentCommit)" -ForegroundColor DarkGray
                }
            }
        }
    }

    $tmpIndex = Join-Path ([System.IO.Path]::GetTempPath()) ("hpm-ws-idx-" + [System.Guid]::NewGuid().ToString('N'))
    $prevIndex = $env:GIT_INDEX_FILE
    try {
        $env:GIT_INDEX_FILE = $tmpIndex
        & git --git-dir (Join-Path $repoRoot '.git') --work-tree $stageDir add --all
        if ($LASTEXITCODE -ne 0) { throw 'git add в временный индекс завершился с ошибкой' }

        $treeSha = (& git --git-dir (Join-Path $repoRoot '.git') write-tree).Trim()
        if ($LASTEXITCODE -ne 0 -or -not $treeSha) { throw 'git write-tree завершился с ошибкой' }

        $commitArgs = @('--git-dir', (Join-Path $repoRoot '.git'), 'commit-tree', $treeSha, '-m', "release($pluginId): $pluginVer")
        if ($parentCommit) {
            $commitArgs += @('-p', $parentCommit)
        }
        $newCommit = (& git @commitArgs).Trim()
        if ($LASTEXITCODE -ne 0 -or -not $newCommit) { throw 'git commit-tree завершился с ошибкой' }

        & git -C $repoRoot update-ref "refs/heads/$Branch" $newCommit
        if ($LASTEXITCODE -ne 0) { throw "git update-ref refs/heads/$Branch завершился с ошибкой" }

        Write-Host ''
        Write-Host "Ветка $Branch обновлена: $newCommit" -ForegroundColor Green
        if ($parentCommit) {
            Write-Host "Предыдущий коммит: $parentCommit" -ForegroundColor DarkGray
        }
        Write-Host "Дальше: git push origin $Branch" -ForegroundColor Cyan
    } finally {
        if ($null -eq $prevIndex) {
            Remove-Item Env:GIT_INDEX_FILE -ErrorAction SilentlyContinue
        } else {
            $env:GIT_INDEX_FILE = $prevIndex
        }
        if (Test-Path $tmpIndex) { Remove-Item -Force $tmpIndex -ErrorAction SilentlyContinue }
    }
} finally {
    if ($cleanupStage -and (Test-Path $stageDir)) {
        Remove-Item -Recurse -Force $stageDir -ErrorAction SilentlyContinue
    }
}
