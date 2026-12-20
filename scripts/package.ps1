# Slimdown release package: build, stage (Qt, VC runtime, ffmpeg, licenses),
# optionally sign, and compile the installer.
#
#   pwsh scripts\package.ps1                # x64
#   pwsh scripts\package.ps1 -Arch arm64    # ARM64 (on Windows ARM64)
#   $env:SLIMDOWN_SIGN_THUMBPRINT = '<thumbprint>'; pwsh scripts\package.ps1   # signed
#
# Signing needs SimplySign Desktop to be logged in (the key is in the cloud).
[CmdletBinding()]
param(
    [ValidateSet('x64', 'arm64')][string]$Arch = 'x64',
    [string]$QtRoot = $(if ($env:QT_ROOT) { $env:QT_ROOT } elseif ($Arch -eq 'arm64') { 'C:\Qt-oss\6.8.3\msvc2022_arm64' } else { 'C:\Qt-oss\6.8.3\msvc2022_64' })
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

# --- version from CMakeLists.txt
$version = (Select-String -Path CMakeLists.txt -Pattern 'project\(Slimdown VERSION ([0-9.]+)').Matches[0].Groups[1].Value
Write-Host "Slimdown $version ($Arch)"
$build = Join-Path $root "build-$Arch"
$env:QT_ROOT = $QtRoot

# --- build
cmd /c "scripts\build.cmd $Arch"
if ($LASTEXITCODE) { throw 'build failed' }

# --- ffmpeg
$ffDir = Join-Path $root "third_party\ffmpeg$(if ($Arch -eq 'arm64') { '\arm64' })"
$ffmpeg = Join-Path $ffDir 'ffmpeg.exe'
if (-not (Test-Path $ffmpeg)) { throw "missing $ffmpeg (see third_party\ffmpeg\README.md)" }

# --- stage
$stage = Join-Path $build 'package\Slimdown'
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item (Join-Path $build 'Slimdown.exe') $stage
& "$QtRoot\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw `
    --no-compiler-runtime --skip-plugin-types generic,networkinformation,tls,iconengines --exclude-plugins qpdf,qgif,qjpeg,qtga,qtiff,qwbmp,qwebp,qicns --no-network `
    (Join-Path $stage 'Slimdown.exe') | Out-Null
if ($LASTEXITCODE) { throw 'windeployqt failed' }

# App-local VC++ runtime (no separate redistributable install needed).
# From the same Visual Studio that scripts\build.cmd uses.
$component = if ($Arch -eq 'arm64') { 'Microsoft.VisualStudio.Component.VC.Tools.ARM64' } else { 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64' }
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires $component -property installationPath
$crt = Get-ChildItem "$vs\VC\Redist\MSVC\*\$Arch\Microsoft.VC14*.CRT" -Directory |
    Sort-Object FullName -Descending | Select-Object -First 1
if (-not $crt) { throw 'VC runtime redist folder not found' }
foreach ($dll in 'msvcp140.dll', 'msvcp140_1.dll', 'msvcp140_2.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') {
    Copy-Item (Join-Path $crt.FullName $dll) $stage
}

Copy-Item $ffmpeg $stage

# --- licenses
$lic = Join-Path $stage 'licenses'
New-Item -ItemType Directory -Force $lic | Out-Null
Copy-Item LICENSE (Join-Path $lic 'Slimdown-LICENSE-GPL-3.0.txt')
Copy-Item THIRD-PARTY-NOTICES.md $lic
Copy-Item -Recurse licenses\qt (Join-Path $lic 'qt')
# Licenses of everything inside ffmpeg.exe, written by build-ffmpeg.sh.
$ffLic = Join-Path $ffDir 'licenses'
if (-not (Test-Path (Join-Path $ffLic 'BUILD-INFO.txt'))) { throw "missing $ffLic (run third_party\ffmpeg\build-ffmpeg.sh)" }
Copy-Item -Recurse $ffLic (Join-Path $lic 'ffmpeg')
Copy-Item third_party\ffmpeg\README.md (Join-Path $lic 'ffmpeg\SOURCE.md')
Copy-Item third_party\ffmpeg\sources.txt (Join-Path $lic 'ffmpeg\sources.txt')
Copy-Item third_party\ffmpeg\build-ffmpeg.sh (Join-Path $lic 'ffmpeg\build-ffmpeg.sh')
Copy-Item -Recurse third_party\ffmpeg\patches (Join-Path $lic 'ffmpeg\patches')
@"
Slimdown $version ($Arch)
Source: https://github.com/toshiyaaa/Slimdown/tree/v$version
Built:  $(Get-Date -Format 'yyyy-MM-dd HH:mm')
Qt:     $(Split-Path -Leaf (Split-Path -Parent $QtRoot))
"@ | Out-File -Encoding utf8 (Join-Path $lic 'BUILD-INFO.txt')

# --- sign (optional)
$thumb = $env:SLIMDOWN_SIGN_THUMBPRINT
$signtool = Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin\10.*\x64\signtool.exe' |
    Sort-Object FullName -Descending | Select-Object -First 1
$isccArgs = @("/DAppVersion=$version", "/DStageDir=$stage", "/DOutputDir=$(Join-Path $build 'installer')")
$suffix = ''
if ($Arch -eq 'arm64') { $isccArgs += '/DArm64'; $suffix = '-arm64' }
if ($thumb) {
    if (-not $signtool) { throw 'signtool.exe not found' }
    # Sign every unsigned exe/dll so Smart App Control and SmartScreen trust them.
    $unsigned = Get-ChildItem $stage -Recurse -Include *.exe, *.dll |
        Where-Object { (Get-AuthenticodeSignature $_.FullName).Status -ne 'Valid' }
    foreach ($f in $unsigned) {
        & $signtool.FullName sign /sha1 $thumb /fd sha256 /tr http://time.certum.pl /td sha256 /d Slimdown $f.FullName | Out-Null
        if ($LASTEXITCODE) { throw "signing failed: $($f.FullName)" }
    }
    Write-Host "signed $($unsigned.Count) file(s)"
    $isccArgs += '/DSign'
    $isccArgs += "/Sslimdownsign=`$q$($signtool.FullName)`$q sign /sha1 $thumb /fd sha256 /tr http://time.certum.pl /td sha256 /d `$qSlimdown`$q `$f"
} else {
    Write-Warning 'SLIMDOWN_SIGN_THUMBPRINT is not set: building an UNSIGNED installer'
}

# --- installer
$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe") |
    Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'ISCC.exe (Inno Setup 6) not found' }
& $iscc /Q @isccArgs installer\Slimdown.iss
if ($LASTEXITCODE) { throw 'ISCC failed' }

$setup = Join-Path $build "installer\Slimdown-$version$suffix-Setup.exe"
if ($thumb) {
    & $signtool.FullName verify /pa $setup | Out-Null
    if ($LASTEXITCODE) { throw 'installer signature does not verify' }
}
$size = '{0:N1} MB' -f ((Get-Item $setup).Length / 1MB)
Write-Host "OK: $setup ($size, $((Get-Item $setup).Length) bytes)"
Write-Host "SHA-256: $((Get-FileHash $setup -Algorithm SHA256).Hash)"
