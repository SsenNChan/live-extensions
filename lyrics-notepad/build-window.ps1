param([string]$VisualStudio)

$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot 'build/windows'
$sdk = Join-Path $build 'max-sdk-base'
$revision = 'c03a2922a2a8ff149165a1e2ea134e9321d6e202'

if (-not $VisualStudio) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    $VisualStudio = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $VisualStudio) { throw 'Install the Visual Studio C++ x64 tools and Windows SDK.' }
}

New-Item -ItemType Directory -Force -Path $build | Out-Null
if (-not (Test-Path -LiteralPath $sdk)) {
    & git clone https://github.com/Cycling74/max-sdk-base.git $sdk
    if ($LASTEXITCODE) { throw 'Could not retrieve the Cycling ''74 Max SDK.' }
}
& git -C $sdk checkout --quiet $revision
if ($LASTEXITCODE) { throw 'Could not select the required Cycling ''74 Max SDK revision.' }

$developerPrompt = Join-Path $VisualStudio 'VC/Auxiliary/Build/vcvars64.bat'
$headers = Join-Path $sdk 'c74support/max-includes'
$library = Join-Path $headers 'x64/MaxAPI.lib'
$source = Join-Path $PSScriptRoot 'lyrics-notepad-window.cpp'
$external = 'lyrics-notepad-window-v7.mxe64'
$line = 'call "{0}" && cl /nologo /LD /O2 /MT /EHsc /std:c++17 /W4 /utf-8 /I"{1}" "{2}" /link /OUT:{4} "{3}" user32.lib gdi32.lib d2d1.lib dwrite.lib dwmapi.lib' -f $developerPrompt, $headers, $source, $library, $external
Push-Location -LiteralPath $build
try {
    $line | & cmd.exe /d /q
    if ($LASTEXITCODE -or -not (Test-Path -LiteralPath $external)) {
        throw 'Could not build the Lyrics Notepad window.'
    }
} finally {
    Pop-Location
}
