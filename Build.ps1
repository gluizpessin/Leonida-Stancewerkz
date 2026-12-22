param([Parameter(Mandatory=$true)][string]$ViceHookLib)
$ErrorActionPreference='Stop'
$lib=(Resolve-Path -LiteralPath $ViceHookLib).Path
if (!(Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Run this from an x64 Native Tools command prompt for Visual Studio.' }
$names=@('GarageCosmetics','GarageKitStock','GarageNativeStance','GaragePaintFinish','GaragePaintRoute','GaragePaintStock','GarageRims','GarageStanceMenu','GarageStanceRegister','GarageWheelStock')
$dest=Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Path $dest -Force | Out-Null
Push-Location $PSScriptRoot
try {
    foreach($name in $names) {
        & cl.exe /nologo /O2 /std:c++17 /EHsc /LD "$name.cpp" "/Fo$dest\$name.obj" /link $lib "/OUT:$dest\$name.asi" "/IMPLIB:$dest\$name.lib"
        if ($LASTEXITCODE -ne 0) { throw "Compile failed: $name" }
    }
} finally { Pop-Location }
