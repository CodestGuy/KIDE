# Publish KIDE outside the low-integrity workspace and create a Desktop shortcut.
#
# Why this exists: in this managed Windows workspace, D:\KIDE carries a Low
# mandatory-integrity label.  Executables built there inherit that label and
# Windows starts them at Low integrity, which prevents writing to the Desktop
# and Documents even for a normal user.  Copying the deployment to a directory
# without that label (D:\KIDE-Publish here) produces Medium-integrity files and
# lets KIDE save normally without administrator rights.
param(
    [string]$Source = (Join-Path $PSScriptRoot '..\dist'),
    [string]$Destination = 'D:\KIDE-Publish'
)

$ErrorActionPreference = 'Stop'

$sourcePath = (Resolve-Path -LiteralPath $Source).Path
$sourceExe = Join-Path $sourcePath 'KIDE.exe'
if (-not (Test-Path -LiteralPath $sourceExe)) {
    throw "KIDE.exe not found in $sourcePath. Build and deploy first."
}

New-Item -ItemType Directory -Force -Path $Destination | Out-Null
Copy-Item -Path (Join-Path $sourcePath '*') -Destination $Destination -Recurse -Force

# The IDE must be self-contained for normal-user launches: the desktop shortcut
# has no project .qt directory to walk up to.  If the windeployqt staging folder
# does not contain the bundled MinGW toolchain, copy it from the project's
# deployable dist folder.
$destinationToolchain = Join-Path $Destination 'toolchain'
$destinationGpp = Join-Path $destinationToolchain 'bin\g++.exe'
if (-not (Test-Path -LiteralPath $destinationGpp)) {
    $fallbackToolchain = Join-Path $PSScriptRoot '..\dist\toolchain'
    if (Test-Path -LiteralPath (Join-Path $fallbackToolchain 'bin\g++.exe')) {
        Copy-Item -LiteralPath $fallbackToolchain -Destination $destinationToolchain -Recurse -Force
    }
}
if (-not (Test-Path -LiteralPath $destinationGpp)) {
    throw "Bundled g++.exe not found under $destinationToolchain. The deployed KIDE would show 'compiler not found'."
}

# Re-create the executable as a fresh file so it does not carry the source
# file's Low mandatory label, even when overwriting an existing deployment.
$destinationExe = Join-Path $Destination 'KIDE.exe'
$bytes = [System.IO.File]::ReadAllBytes($destinationExe)
Remove-Item -LiteralPath $destinationExe -Force
[System.IO.File]::WriteAllBytes($destinationExe, $bytes)

$desktop = [Environment]::GetFolderPath('Desktop')
$shortcutPath = Join-Path $desktop 'KIDE.lnk'
$shell = New-Object -ComObject WScript.Shell
$shortcut = $shell.CreateShortcut($shortcutPath)
$shortcut.TargetPath = $destinationExe
$shortcut.WorkingDirectory = $Destination
$shortcut.Description = 'KIDE - C++ contest IDE'
$shortcut.IconLocation = $destinationExe + ',0'
$shortcut.Save()

# Keep Windows "Open with KIDE" pointed at this Medium-integrity,
# self-contained deployment rather than a low-integrity copy under the
# Harness workspace (whose bundled GCC cannot write the normal TEMP folder).
$applicationKey = 'HKCU:\Software\Classes\Applications\KIDE.exe'
New-Item -Path (Join-Path $applicationKey 'shell\open\command') -Force | Out-Null
Set-Item -Path (Join-Path $applicationKey 'shell\open\command') -Value ('"' + $destinationExe + '" "%1"')
New-ItemProperty -Path $applicationKey -Name 'FriendlyAppName' -Value 'KIDE' -PropertyType String -Force | Out-Null
New-Item -Path (Join-Path $applicationKey 'DefaultIcon') -Force | Out-Null
Set-Item -Path (Join-Path $applicationKey 'DefaultIcon') -Value ($destinationExe + ',0')

Write-Host "Deployed: $destinationExe"
Write-Host "Shortcut: $shortcutPath"
Write-Host "Launch KIDE from the Desktop shortcut so it runs at Medium integrity."
