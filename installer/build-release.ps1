param(
    [string]$ProjectRoot = "D:\KIDE",
    [string]$QtRoot = "D:\KIDE\.qt\6.8.3\mingw_64",
    [string]$ToolchainRoot = "D:\KIDE\.qt\Tools\mingw1310_64"
)

$ErrorActionPreference = "Stop"
$cmake = Join-Path $ProjectRoot ".tools\python\cmake\data\bin\cmake.exe"
$ctest = Join-Path $ProjectRoot ".tools\python\cmake\data\bin\ctest.exe"
$build = Join-Path $ProjectRoot "build-release"
$installerScript = Join-Path $ProjectRoot "installer\KIDE.iss"
$releaseRoot = Join-Path $ProjectRoot "release"

if (-not (Test-Path $cmake)) { throw "CMake not found: $cmake" }
if (-not (Test-Path $QtRoot)) { throw "Qt not found: $QtRoot" }
if (-not (Test-Path $ToolchainRoot)) { throw "Toolchain not found: $ToolchainRoot" }

$version = ([regex]::Match((Get-Content (Join-Path $ProjectRoot "CMakeLists.txt") -Raw),
    'project\(KIDE\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)')).Groups[1].Value
if (-not $version) { throw "Cannot read KIDE version from CMakeLists.txt" }

$stageRoot = Join-Path $releaseRoot "KIDE-$version"
$app = Join-Path $stageRoot "app"
if (Test-Path $stageRoot) { Remove-Item $stageRoot -Recurse -Force }
New-Item -ItemType Directory -Path $app -Force | Out-Null

$env:TMP = Join-Path $ProjectRoot ".tmp"
$env:TEMP = $env:TMP
$env:PATH = "$QtRoot\bin;$ToolchainRoot\bin;$env:PATH"

& $cmake --build $build --parallel 8
if ($LASTEXITCODE -ne 0) { throw "Release build failed" }
& $ctest --test-dir $build --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "Release tests failed" }

Copy-Item (Join-Path $build "KIDE.exe") $app -Force
Copy-Item (Join-Path $build "WebView2Loader.dll") $app -Force
Copy-Item (Join-Path $build "assets") $app -Recurse -Force

$qtDlls = @(
    "Qt6Core.dll", "Qt6Gui.dll", "Qt6Network.dll", "Qt6Qml.dll",
    "Qt6QmlMeta.dll", "Qt6QmlModels.dll", "Qt6QmlWorkerScript.dll",
    "Qt6Quick.dll", "Qt6QuickControls2.dll", "Qt6QuickControls2Basic.dll",
    "Qt6QuickControls2BasicStyleImpl.dll", "Qt6QuickControls2FluentWinUI3StyleImpl.dll",
    "Qt6QuickControls2Fusion.dll", "Qt6QuickControls2FusionStyleImpl.dll",
    "Qt6QuickControls2Imagine.dll", "Qt6QuickControls2ImagineStyleImpl.dll",
    "Qt6QuickControls2Impl.dll", "Qt6QuickControls2Material.dll",
    "Qt6QuickControls2MaterialStyleImpl.dll", "Qt6QuickControls2Universal.dll",
    "Qt6QuickControls2UniversalStyleImpl.dll", "Qt6QuickControls2WindowsStyleImpl.dll",
    "Qt6QuickDialogs2.dll", "Qt6QuickDialogs2QuickImpl.dll", "Qt6QuickDialogs2Utils.dll",
    "Qt6QuickEffects.dll", "Qt6QuickLayouts.dll", "Qt6QuickShapes.dll",
    "Qt6QuickTemplates2.dll", "Qt6LabsFolderListModel.dll", "Qt6OpenGL.dll",
    "Qt6Svg.dll", "Qt6Multimedia.dll"
)
foreach ($name in $qtDlls) {
    $source = Join-Path $QtRoot "bin\$name"
    if (-not (Test-Path $source)) { throw "Missing Qt runtime: $source" }
    Copy-Item $source $app -Force
}
# Qt Multimedia's FFmpeg backend loads these private runtime DLLs lazily at
# playback time.  Qt6Multimedia.dll alone is not enough: without them the login
# music fails to open the AAC/M4A source and no audio is produced.
$ffmpegDlls = @(
    "avcodec-61.dll", "avformat-61.dll", "avutil-59.dll",
    "swresample-5.dll", "swscale-8.dll"
)
foreach ($name in $ffmpegDlls) {
    $source = Join-Path $QtRoot "bin\$name"
    if (-not (Test-Path $source)) { throw "Missing Qt Multimedia FFmpeg runtime: $source" }
    Copy-Item $source $app -Force
}
foreach ($name in @("d3dcompiler_47.dll", "opengl32sw.dll", "libgcc_s_seh-1.dll",
                    "libstdc++-6.dll", "libwinpthread-1.dll")) {
    $source = Join-Path $QtRoot "bin\$name"
    if (Test-Path $source) { Copy-Item $source $app -Force }
}
Copy-Item (Join-Path $QtRoot "qml") (Join-Path $app "qml") -Recurse -Force
Copy-Item (Join-Path $QtRoot "plugins") (Join-Path $app "plugins") -Recurse -Force
$translations = Join-Path $app "translations"
New-Item -ItemType Directory -Path $translations -Force | Out-Null
Get-ChildItem (Join-Path $QtRoot "translations") -Filter "*_zh_CN.qm" |
    Copy-Item -Destination $translations -Force
Get-ChildItem (Join-Path $QtRoot "translations") -Filter "*_zh_TW.qm" |
    Copy-Item -Destination $translations -Force
foreach ($unused in @("plugins\designer", "plugins\help", "plugins\qmllint",
                      "plugins\qmlls", "plugins\qmltooling", "plugins\sqldrivers",
                      "qml\QtQuick\Designer")) {
    $path = Join-Path $app $unused
    if (Test-Path $path) { Remove-Item $path -Recurse -Force }
}

$toolchain = Join-Path $app "toolchain"
New-Item -ItemType Directory -Path $toolchain -Force | Out-Null
foreach ($dir in @("bin", "include", "lib", "libexec", "x86_64-w64-mingw32", "licenses")) {
    $source = Join-Path $ToolchainRoot $dir
    if (Test-Path $source) {
        robocopy $source (Join-Path $toolchain $dir) /E /NFL /NDL /NJH /NJS /NP | Out-Null
        if ($LASTEXITCODE -ge 8) { throw "robocopy failed for $dir" }
    }
}
# KIDE only invokes the C++ compiler.  Debugger and LTO dump executables are
# ~40 MB of dead payload for this product.
foreach ($unused in @("bin\lto-dump.exe", "bin\gdb.exe", "bin\gdborig.exe",
                      "bin\gdbserver.exe", "bin\gdb-add-index")) {
    $path = Join-Path $toolchain $unused
    if (Test-Path $path) { Remove-Item $path -Force }
}
if (-not (Test-Path (Join-Path $toolchain "bin\g++.exe"))) {
    throw "Bundled g++.exe missing"
}

# Fail the release build instead of shipping a directory that looks complete
# but is missing the renderer, multimedia backend, or offline compiler.
$requiredStageFiles = @(
    (Join-Path $app "assets\web\problem.html"),
    (Join-Path $app "assets\audio\login_bgm.m4a"),
    (Join-Path $app "assets\paperstars"),
    (Join-Path $app "assets\kstars\catalog.json"),
    (Join-Path $app "assets\topics"),
    (Join-Path $app "plugins\multimedia\ffmpegmediaplugin.dll"),
    (Join-Path $app "avcodec-61.dll"),
    (Join-Path $app "avformat-61.dll"),
    (Join-Path $app "avutil-59.dll"),
    (Join-Path $app "swresample-5.dll"),
    (Join-Path $app "swscale-8.dll"),
    (Join-Path $app "toolchain\bin\g++.exe")
)
foreach ($required in $requiredStageFiles) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Release stage is missing required file: $required"
    }
}

Copy-Item (Join-Path $ProjectRoot "installer\licenses") (Join-Path $app "licenses") -Recurse -Force

# A direct/dirty stage must never package local browser cookies, saved code or
# the portable OJ session marker.
foreach ($unsafe in @("webview2-data", "saved", "kide-oj.ini")) {
    if (Test-Path (Join-Path $app $unsafe)) {
        throw "Refusing to package user data from release stage: $unsafe"
    }
}

$isccCandidates = @(
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"),
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe"
)
$iscc = $isccCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "Inno Setup ISCC.exe not found" }

& $iscc "/DMyAppVersion=$version" "/DMySourceDir=$stageRoot" $installerScript
if ($LASTEXITCODE -ne 0) { throw "Inno Setup compile failed" }

$setup = Join-Path $releaseRoot "KIDE-Setup-x64-$version.exe"
if (-not (Test-Path $setup)) { throw "Installer was not produced: $setup" }
Get-FileHash $setup -Algorithm SHA256 | Format-List
Get-Item $setup | Format-List FullName, Length, LastWriteTime
