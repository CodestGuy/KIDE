#requires -Version 5.1
<#
.SYNOPSIS
    Builds the local KIDE test app, copies it to the canonical test directory,
    and signs it with the machine-local test certificate.

.DESCRIPTION
    LOCAL TESTING ONLY.

    This is the one-command workflow for local test builds. It never touches
    installer/build-release.ps1, publish.ps1, or any release output. The signing
    certificate is created and trusted only for the current Windows user by
    scripts/sign-local-test.ps1.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\scripts\build-local-test.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$canonicalApp = Join-Path $repoRoot 'release\KIDE-1.0.0\app'
$canonicalExe = Join-Path $canonicalApp 'KIDE.exe'
$buildExe = Join-Path $repoRoot 'build-release\KIDE.exe'

$env:TMP = Join-Path $repoRoot 'build-tmp-test'
$env:TEMP = $env:TMP
New-Item -ItemType Directory -Force -Path $env:TMP | Out-Null
$env:PATH = (Join-Path $repoRoot '.qt\6.8.3\mingw_64\bin') + ';' +
    (Join-Path $repoRoot '.qt\Tools\mingw1310_64\bin') + ';' + $env:PATH

$cmake = Join-Path $repoRoot '.tools\python\cmake\data\bin\cmake.exe'
if (-not (Test-Path -LiteralPath $cmake -PathType Leaf)) {
    throw "CMake not found: $cmake"
}

Write-Host 'Building the release target for local testing...'
& $cmake --build (Join-Path $repoRoot 'build-release') --parallel 8
if ($LASTEXITCODE -ne 0) {
    throw "Release build failed with exit code $LASTEXITCODE."
}
if (-not (Test-Path -LiteralPath $buildExe -PathType Leaf)) {
    throw "Release build did not produce: $buildExe"
}

if (-not (Test-Path -LiteralPath $canonicalApp -PathType Container)) {
    throw "Canonical local test directory not found: $canonicalApp"
}

Copy-Item -LiteralPath $buildExe -Destination $canonicalExe -Force
Write-Host "Updated local test app: $canonicalExe"

& (Join-Path $PSScriptRoot 'sign-local-test.ps1') -Path $canonicalExe
if ($LASTEXITCODE -ne 0) {
    throw "Local test signing failed with exit code $LASTEXITCODE."
}

Write-Host ''
Write-Host 'Local test build ready and signed:'
Write-Host "  $canonicalExe"
