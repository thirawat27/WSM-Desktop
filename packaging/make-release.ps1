# Makes the files of a release in dist\: the installer, a zip of the same files and their checksums.
#   packaging\make-release.ps1 -BinDir <folder with the programs CI built>
# The release workflow runs it too, so a release made by hand has the same contents.
#
# QEMU, reims-ctl and the GPU kexts aren't built here. They are taken, unchanged, from an earlier
# package of this edition. That package also has the patches and notices which belong to exactly
# these binaries; packaging\patches describes the newer ones of WSM 0.2.8.
param([Parameter(Mandatory = $true)][string]$BinDir, [string]$Iscc = 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root 'dist'
$baseVersion = '1.1.0'
$baseSha256 = 'ba1508a7002f101f3be47de9eba9f07ae8ba6e0b22798bfa66220d515e84e3f9'

$header = Get-Content -Raw (Join-Path $root 'src\wsm-runtime\include\wsm\version.hpp')
if ($header -notmatch 'kWsmVersion = "([0-9]+\.[0-9]+\.[0-9]+)"') { throw 'no version in version.hpp' }
$version = $Matches[1]
if (-not (Test-Path (Join-Path $root "docs\RELEASE-$version.md"))) { throw "docs\RELEASE-$version.md is missing" }
$wsmd = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path $BinDir 'wsmd.exe')))
if (-not $wsmd.Contains($version)) { throw "wsmd.exe in $BinDir isn't version $version" }

New-Item -ItemType Directory -Force $dist | Out-Null
$baseZip = Join-Path $dist "WSM-Desktop-$baseVersion-win64.zip"
if (-not (Test-Path $baseZip)) {
    Invoke-WebRequest "https://github.com/thirawat27/WSM-Desktop/releases/download/v$baseVersion/WSM-Desktop-$baseVersion-win64.zip" -OutFile $baseZip
}
if ((Get-FileHash $baseZip).Hash -ne $baseSha256) { throw "$baseZip isn't the published package" }
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'
$work = Join-Path ([IO.Path]::GetTempPath()) ('wsm-release-' + [guid]::NewGuid())
New-Item -ItemType Directory $work | Out-Null
try {
    & $tar -xf $baseZip -C $work
    if ($LASTEXITCODE) { throw 'could not unpack the earlier package' }
    $base = Join-Path $work "WSM-$baseVersion-win64"
    $stage = Join-Path $dist "WSM-$version-win64"
    & (Join-Path $PSScriptRoot 'build-release.ps1') -Version $version -BinDir $BinDir -RuntimeRoot $base -NoZip
    Remove-Item "$stage\licenses\qemu-patches" -Recurse -Force
    Copy-Item "$base\licenses\qemu-patches" "$stage\licenses\qemu-patches" -Recurse
    Copy-Item "$base\THIRD_PARTY_NOTICES.md" "$stage\THIRD_PARTY_NOTICES.md" -Force
} finally { Remove-Item $work -Recurse -Force }

$names = "WSM-Desktop-Setup-$version.exe", "WSM-Desktop-$version-win64.zip"
& $tar -a -cf (Join-Path $dist $names[1]) -C $dist "WSM-$version-win64"
if ($LASTEXITCODE) { throw 'zip failed' }
& $Iscc /Qp "/DMyAppVersion=$version" (Join-Path $PSScriptRoot 'wsm-setup.iss')
if ($LASTEXITCODE) { throw 'installer failed' }
$sums = $names | ForEach-Object { (Get-FileHash (Join-Path $dist $_)).Hash.ToLower() + '  ' + $_ }
[IO.File]::WriteAllText((Join-Path $dist "SHA256SUMS-$version.txt"), ($sums -join "`n") + "`n")
$sums
