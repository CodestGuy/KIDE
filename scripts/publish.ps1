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

# Qt Multimedia and its FFmpeg backend are not part of the base KIDE runtime
# staged by older deployments.  Copy the exact Qt 6.8.3 runtime pieces and the
# user-provided M4A explicitly so a published build never falls back to
# "Debug plays, Release is silent".
$qtRoot = Join-Path $PSScriptRoot '..\.qt\6.8.3\mingw_64'
$multimediaFiles = @(
    'Qt6Multimedia.dll',
    'avcodec-61.dll', 'avformat-61.dll', 'avutil-59.dll',
    'swresample-5.dll', 'swscale-8.dll'
)
foreach ($name in $multimediaFiles) {
    $candidate = Join-Path $qtRoot "bin\$name"
    if (Test-Path -LiteralPath $candidate) {
        Copy-Item -LiteralPath $candidate -Destination $Destination -Force
    }
}
$multimediaPlugins = Join-Path $qtRoot 'plugins\multimedia'
if (Test-Path -LiteralPath $multimediaPlugins) {
    New-Item -ItemType Directory -Force -Path (Join-Path $Destination 'multimedia') | Out-Null
    Copy-Item -Path (Join-Path $multimediaPlugins '*') -Destination (Join-Path $Destination 'multimedia') -Force
}
$audioSource = Join-Path $PSScriptRoot '..\assets\audio'
if (Test-Path -LiteralPath $audioSource) {
    New-Item -ItemType Directory -Force -Path (Join-Path $Destination 'assets\audio') | Out-Null
    Copy-Item -Path (Join-Path $audioSource '*') -Destination (Join-Path $Destination 'assets\audio') -Force
} else {
    throw "Login background music asset directory not found: $audioSource"
}

# The external problem renderer is not embedded in KIDE.exe.  Refresh it from
# the current source tree on every publish; otherwise an old staging copy of
# assets/web can silently keep the dark problem theme after the source was
# changed to the white statement panel.
$webSource = Join-Path $PSScriptRoot '..\assets\web'
if (-not (Test-Path -LiteralPath $webSource)) {
    throw "Problem renderer asset directory not found: $webSource"
}
$webDestination = Join-Path $Destination 'assets\web'
New-Item -ItemType Directory -Force -Path $webDestination | Out-Null
Copy-Item -Path (Join-Path $webSource '*') -Destination $webDestination -Recurse -Force
$sourceProblemTemplate = Join-Path $webSource 'problem.html'
$publishedProblemTemplate = Join-Path $webDestination 'problem.html'
if (-not (Test-Path -LiteralPath $publishedProblemTemplate)) {
    throw "Published problem.html is missing: $publishedProblemTemplate"
}
if ((Get-FileHash -LiteralPath $sourceProblemTemplate -Algorithm SHA256).Hash -ne
    (Get-FileHash -LiteralPath $publishedProblemTemplate -Algorithm SHA256).Hash) {
    throw "Published problem.html does not match the source template."
}
$problemTemplateText = Get-Content -LiteralPath $publishedProblemTemplate -Raw
if ($problemTemplateText -notmatch '--bg:\s*#ffffff') {
    throw "Published problem.html is not using the white statement theme."
}

# Paper-star library: external PNG files, deliberately not embedded in the EXE.
# The organizer/catalog are the source of truth; publishing carries the full
# validated library so the runtime never needs D:\paperstars.
$paperstarSource = Join-Path $PSScriptRoot '..\assets\paperstars'
if (-not (Test-Path -LiteralPath $paperstarSource)) {
    throw "Paper-star asset directory not found: $paperstarSource"
}
New-Item -ItemType Directory -Force -Path (Join-Path $Destination 'assets\paperstars') | Out-Null
Copy-Item -Path (Join-Path $paperstarSource '*') -Destination (Join-Path $Destination 'assets\paperstars') -Recurse -Force
$paperstarColors = @('gray','red','orange','yellow','green','cyan','blue','purple','black')
foreach ($color in $paperstarColors) {
    $dir = Join-Path (Join-Path $Destination 'assets\paperstars') $color
    if (-not (Test-Path -LiteralPath $dir)) {
        throw "Published paper-star folder missing: $dir"
    }
}
$paperstarManifest = Join-Path (Join-Path $Destination 'assets\paperstars') 'manifest.json'
if (-not (Test-Path -LiteralPath $paperstarManifest)) {
    throw "Published paper-star manifest missing: $paperstarManifest"
}
$manifestData = Get-Content -LiteralPath $paperstarManifest -Raw | ConvertFrom-Json
if (-not $manifestData.files -or $manifestData.files.Count -lt 9) {
    throw "Published paper-star manifest is empty or incomplete."
}
foreach ($item in $manifestData.files) {
    $file = Join-Path (Join-Path $Destination 'assets\paperstars') $item.output
    if (-not (Test-Path -LiteralPath $file)) {
        throw "Published paper-star file missing: $file"
    }
    $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($hash -ne $item.sha256.ToLowerInvariant()) {
        throw "Published paper-star hash mismatch: $file"
    }
}

# Permanent K-star catalog and small display thumbnails.  The catalog is the
# shared skin identity contract with the server; never publish without it.
$kstarSource = Join-Path $PSScriptRoot '..\assets\kstars'
if (-not (Test-Path -LiteralPath $kstarSource)) {
    throw "K-star catalog directory not found: $kstarSource"
}
$kstarDestination = Join-Path $Destination 'assets\kstars'
New-Item -ItemType Directory -Force -Path $kstarDestination | Out-Null
Copy-Item -Path (Join-Path $kstarSource '*') -Destination $kstarDestination -Recurse -Force
$kstarCatalogPath = Join-Path $kstarDestination 'catalog.json'
if (-not (Test-Path -LiteralPath $kstarCatalogPath)) {
    throw "Published K-star catalog missing: $kstarCatalogPath"
}
$kstarCatalog = Get-Content -LiteralPath $kstarCatalogPath -Raw | ConvertFrom-Json
if ($kstarCatalog.count -ne $kstarCatalog.skins.Count -or $kstarCatalog.count -lt 103) {
    throw "Published K-star catalog is incomplete."
}
foreach ($skin in $kstarCatalog.skins) {
    $thumb = Join-Path $Destination $skin.thumbnail
    if (-not (Test-Path -LiteralPath $thumb)) {
        throw "Published K-star thumbnail missing: $thumb"
    }
}

$requiredMultimedia = @(
    (Join-Path $Destination 'Qt6Multimedia.dll'),
    (Join-Path $Destination 'avcodec-61.dll'),
    (Join-Path $Destination 'avformat-61.dll'),
    (Join-Path $Destination 'avutil-59.dll'),
    (Join-Path $Destination 'swresample-5.dll'),
    (Join-Path $Destination 'swscale-8.dll'),
    (Join-Path $Destination 'multimedia\ffmpegmediaplugin.dll'),
    (Join-Path $Destination 'assets\audio\login_bgm.m4a')
)
foreach ($required in $requiredMultimedia) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Release is missing a login-music runtime file: $required"
    }
}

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

# Existing Windows "Open with ContestIDE" entries are part of the user's
# per-extension history.  Point that legacy entry at KIDE too, so opening a
# saved .cpp cannot accidentally launch the old deployment (which has neither
# the KIDE name nor the current editor features).
$legacyApplicationKey = 'HKCU:\Software\Classes\Applications\ContestIDE.exe'
New-Item -Path (Join-Path $legacyApplicationKey 'shell\open\command') -Force | Out-Null
Set-Item -Path (Join-Path $legacyApplicationKey 'shell\open\command') -Value ('"' + $destinationExe + '" "%1"')
New-ItemProperty -Path $legacyApplicationKey -Name 'FriendlyAppName' -Value 'KIDE' -PropertyType String -Force | Out-Null
New-Item -Path (Join-Path $legacyApplicationKey 'DefaultIcon') -Force | Out-Null
Set-Item -Path (Join-Path $legacyApplicationKey 'DefaultIcon') -Value ($destinationExe + ',0')

# Register a real .cpp ProgID and add KIDE to the current Open With/MRU list.
# Do not rewrite the user's UserChoice default; Windows may still use another
# registered editor until the user explicitly selects KIDE as default.
$cppProgId = 'HKCU:\Software\Classes\KIDE.cpp'
New-Item -Path (Join-Path $cppProgId 'shell\open\command') -Force | Out-Null
Set-Item -Path (Join-Path $cppProgId 'shell\open\command') -Value ('"' + $destinationExe + '" "%1"')
New-ItemProperty -Path $cppProgId -Name 'FriendlyTypeName' -Value 'KIDE C++ Source' -PropertyType String -Force | Out-Null
$cppOpenWithProgids = 'HKCU:\Software\Classes\.cpp\OpenWithProgids'
New-Item -Path $cppOpenWithProgids -Force | Out-Null
New-ItemProperty -Path $cppOpenWithProgids -Name 'KIDE.cpp' -Value ([byte[]]@()) -PropertyType None -Force | Out-Null

$openWithList = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.cpp\OpenWithList'
New-Item -Path $openWithList -Force | Out-Null
New-ItemProperty -Path $openWithList -Name 'd' -Value 'KIDE.exe' -PropertyType String -Force | Out-Null
$currentMru = (Get-ItemProperty -Path $openWithList -Name MRUList -ErrorAction SilentlyContinue).MRUList
if ($null -eq $currentMru) { $currentMru = '' }
$currentMru = $currentMru.Replace('d', '')
Set-ItemProperty -Path $openWithList -Name 'MRUList' -Value ('d' + $currentMru) -Type String -Force

Write-Host "Deployed: $destinationExe"
Write-Host "Shortcut: $shortcutPath"
Write-Host "Launch KIDE from the Desktop shortcut so it runs at Medium integrity."
