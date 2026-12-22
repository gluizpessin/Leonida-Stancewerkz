param(
    [Parameter(Mandatory=$true)][string]$GameDirectory,
    [Parameter(Mandatory=$true)][string]$ModsDirectory,
    [Parameter(Mandatory=$true)][string]$ViceRpf,
    [ValidateSet('vodka','larp')][string]$Layer='vodka',
    [switch]$PrepareOnly
)
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    $game=(Resolve-Path -LiteralPath $GameDirectory).Path
    $mods=(Resolve-Path -LiteralPath $ModsDirectory).Path
    $tool=(Resolve-Path -LiteralPath $ViceRpf).Path
    $exe=Join-Path $game 'game_scarlett_master.exe'
    if (!(Test-Path -LiteralPath $exe)) { throw 'The selected title directory does not contain the expected executable.' }
    if (!(Test-Path -LiteralPath (Join-Path $mods 'vicerpf_mods.dll'))) { throw 'Install the vicerpf mod loader into the selected mods directory first.' }
    function Invoke-Rpf { & $tool @args; if ($LASTEXITCODE -ne 0) { throw 'vicerpf command failed.' } }
    $inputs=Join-Path $PSScriptRoot 'local-inputs'
    New-Item -ItemType Directory -Path $inputs -Force | Out-Null
    Invoke-Rpf extract "$game/pack/story000/story000_script.rpf/6f50e302767e8a04.rpf/973ba46b8bfc304b.zscript" --exe $exe -o $inputs
    foreach($entry in @('5d9e90b6d1695111','78e15e94a3da6455')) {
        Invoke-Rpf convert "$game/data.rpf/8410e9bb60b98d7e.rpf/$entry.zldbmt" --exe $exe -o $inputs
    }
    python .\stance-dev\prepare_labels.py
    if ($LASTEXITCODE -ne 0) { throw 'Label preparation failure.' }
    python .\stance-dev\build_stance_free_commit.py
    if ($LASTEXITCODE -ne 0) { throw 'Script preparation failure.' }
    foreach($folder in @('stance-label-mod-staging','stance-camera-mod-staging')) {
        Invoke-Rpf mod check $game (Join-Path $PSScriptRoot $folder) --layer $Layer --mods $mods
    }
    if (!$PrepareOnly) {
        foreach($folder in @('stance-label-mod-staging','stance-camera-mod-staging')) {
            Invoke-Rpf mod install $game (Join-Path $PSScriptRoot $folder) --layer $Layer --mods $mods
        }
    }
} finally { Pop-Location }
