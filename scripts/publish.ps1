# Publish ContestIDE outside the low-integrity workspace and create a Desktop shortcut.
#
# Why this exists: in this managed Windows workspace, D:\KIDE carries a Low
# mandatory-integrity label.  Executables built there inherit that label and
# Windows starts them at Low integrity, which prevents writing to the Desktop
# and Documents even for a normal user.  Copying the deployment to a directory
# without that label (D:\ContestIDE here) produces Medium-integrity files and
# lets ContestIDE save normally without administrator rights.
param(
    [string]$Source = (Join-Path $PSScriptRoot '..\dist'),
    [string]$Destination = 'D:\ContestIDE'
)

$ErrorActionPreference = 'Stop'

$sourcePath = (Resolve-Path -LiteralPath $Source).Path
$sourceExe = Join-Path $sourcePath 'ContestIDE.exe'
if (-not (Test-Path -LiteralPath $sourceExe)) {
    throw "ContestIDE.exe not found in $sourcePath. Build and deploy first."
}

New-Item -ItemType Directory -Force -Path $Destination | Out-Null
Copy-Item -Path (Join-Path $sourcePath '*') -Destination $Destination -Recurse -Force

# Re-create the executable as a fresh file so it does not carry the source
# file's Low mandatory label, even when overwriting an existing deployment.
$destinationExe = Join-Path $Destination 'ContestIDE.exe'
$bytes = [System.IO.File]::ReadAllBytes($destinationExe)
Remove-Item -LiteralPath $destinationExe -Force
[System.IO.File]::WriteAllBytes($destinationExe, $bytes)

$desktop = [Environment]::GetFolderPath('Desktop')
$shortcutPath = Join-Path $desktop 'ContestIDE.lnk'
$shell = New-Object -ComObject WScript.Shell
$shortcut = $shell.CreateShortcut($shortcutPath)
$shortcut.TargetPath = $destinationExe
$shortcut.WorkingDirectory = $Destination
$shortcut.Description = 'ContestIDE - C++ contest IDE'
$shortcut.Save()

# Keep Windows "Open with ContestIDE" pointed at this Medium-integrity,
# self-contained deployment rather than a low-integrity copy under the
# Harness workspace (whose bundled GCC cannot write the normal TEMP folder).
$applicationKey = 'HKCU:\Software\Classes\Applications\ContestIDE.exe'
New-Item -Path (Join-Path $applicationKey 'shell\open\command') -Force | Out-Null
Set-Item -Path (Join-Path $applicationKey 'shell\open\command') -Value ('"' + $destinationExe + '" "%1"')
New-ItemProperty -Path $applicationKey -Name 'FriendlyAppName' -Value 'ContestIDE' -PropertyType String -Force | Out-Null
New-Item -Path (Join-Path $applicationKey 'DefaultIcon') -Force | Out-Null
Set-Item -Path (Join-Path $applicationKey 'DefaultIcon') -Value ($destinationExe + ',0')

Write-Host "Deployed: $destinationExe"
Write-Host "Shortcut: $shortcutPath"
Write-Host "Launch ContestIDE from the Desktop shortcut so it runs at Medium integrity."
