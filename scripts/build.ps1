param(
    [string]$Ndk = "",
    [string]$Cmake = "",
    [string]$Ninja = "",
    [ValidateSet("Release", "Debug")]
    [string]$BuildType = "Release",
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0

$projectDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$manifestPath = Join-Path $projectDir "manifest.json"
$bridgeDex = Join-Path $projectDir "resources\attack_bridge.dex"
$bridgeSource = Join-Path $projectDir "tools\AttackBridge.java"
$iconPath = Join-Path $projectDir "icon.png"
$configDir = Join-Path $projectDir "config"

function Find-Ndk([string]$Explicit) {
    $candidates = @()
    if (-not [string]::IsNullOrWhiteSpace($Explicit)) { $candidates += $Explicit }
    foreach ($name in @("ANDROID_NDK_HOME", "ANDROID_NDK_ROOT")) {
        $value = [Environment]::GetEnvironmentVariable($name)
        if (-not [string]::IsNullOrWhiteSpace($value)) { $candidates += $value }
    }
    foreach ($name in @("ANDROID_HOME", "ANDROID_SDK_ROOT")) {
        $sdkRoot = [Environment]::GetEnvironmentVariable($name)
        if ([string]::IsNullOrWhiteSpace($sdkRoot)) { continue }
        $ndkRoot = Join-Path $sdkRoot "ndk"
        if (Test-Path -LiteralPath $ndkRoot) {
            Get-ChildItem -LiteralPath $ndkRoot -Directory |
                Sort-Object Name -Descending |
                ForEach-Object { $candidates += $_.FullName }
        }
    }

    foreach ($candidate in $candidates) {
        $toolchain = Join-Path $candidate "build\cmake\android.toolchain.cmake"
        if (Test-Path -LiteralPath $toolchain) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }
    throw "Android NDK not found. Pass -Ndk or set ANDROID_NDK_HOME / ANDROID_HOME."
}

function Resolve-Tool([string]$Explicit, [string]$CommandName, [string]$DisplayName) {
    if (-not [string]::IsNullOrWhiteSpace($Explicit)) {
        if (-not (Test-Path -LiteralPath $Explicit -PathType Leaf)) {
            throw "$DisplayName not found at $Explicit"
        }
        return (Resolve-Path -LiteralPath $Explicit).Path
    }
    $command = Get-Command $CommandName -ErrorAction SilentlyContinue
    if (-not $command) {
        throw "$DisplayName not found. Add it to PATH or pass its path explicitly."
    }
    return $command.Source
}

$ndkPath = Find-Ndk $Ndk
$cmakePath = Resolve-Tool $Cmake "cmake" "CMake"
$ninjaPath = Resolve-Tool $Ninja "ninja" "Ninja"

# These source files are shipped with the project. If the Java bridge source is
# newer than the DEX, rebuild it when javac and Android build-tools are present.
if ((Test-Path -LiteralPath $bridgeSource) -and
    (-not (Test-Path -LiteralPath $bridgeDex) -or
     (Get-Item -LiteralPath $bridgeSource).LastWriteTimeUtc -gt (Get-Item -LiteralPath $bridgeDex).LastWriteTimeUtc)) {
    $bridgeScript = Join-Path $PSScriptRoot "build-bridge.ps1"
    if (Get-Command javac -ErrorAction SilentlyContinue) {
        Write-Host "AttackBridge.java changed; rebuilding resources/attack_bridge.dex..."
        & $bridgeScript
        if ($LASTEXITCODE -ne 0) { throw "DEX bridge build failed." }
    } else {
        Write-Warning "AttackBridge.java is newer than attack_bridge.dex, but javac was not found; using the existing DEX."
    }
}

foreach ($required in @($manifestPath, $bridgeDex, $iconPath, (Join-Path $configDir "config.json"),
                        (Join-Path $configDir "config.schema.json"))) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Required project file is missing: $required"
    }
}

$buildDir = Join-Path $projectDir "build\android-arm64"
if ($Clean -and (Test-Path -LiteralPath $buildDir)) {
    $resolvedBuild = (Resolve-Path -LiteralPath $buildDir).Path
    $expectedBuild = [System.IO.Path]::GetFullPath($buildDir)
    if ($resolvedBuild -ne $expectedBuild) { throw "Unexpected build path: $resolvedBuild" }
    Remove-Item -LiteralPath $resolvedBuild -Recurse -Force
}

$toolchainPath = Join-Path $ndkPath "build\cmake\android.toolchain.cmake"
Write-Host "Configuring autoclick (arm64-v8a, android-28, $BuildType)..."
& $cmakePath -S $projectDir -B $buildDir -G Ninja `
    "-DCMAKE_MAKE_PROGRAM=$ninjaPath" `
    "-DCMAKE_TOOLCHAIN_FILE=$toolchainPath" `
    "-DANDROID_ABI=arm64-v8a" `
    "-DANDROID_PLATFORM=android-28" `
    "-DANDROID_STL=c++_shared" `
    "-DCMAKE_BUILD_TYPE=$BuildType"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed with exit code $LASTEXITCODE" }

Write-Host "Compiling libautoclick.so..."
& $cmakePath --build $buildDir --target autoclick --parallel
if ($LASTEXITCODE -ne 0) { throw "CMake build failed with exit code $LASTEXITCODE" }

$libraryPath = Join-Path $buildDir "libautoclick.so"
if (-not (Test-Path -LiteralPath $libraryPath -PathType Leaf)) {
    throw "Native build did not produce $libraryPath"
}

$manifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
$version = [string]$manifest.version
$mcVersions = @($manifest.minecraft_versions | ForEach-Object { [string]$_ })
$allVersions = ($mcVersions.Count -eq 0) -or ($mcVersions -contains "*")
if ($allVersions) {
    $mcTag = "all"
    $mcLabel = "all Minecraft versions"
} else {
    $mcTag = "mc$($mcVersions[0])"
    $mcLabel = "Minecraft $($mcVersions -join ', ')"
}
$archiveName = "autoclick-$version-$mcTag-arm64-v8a.levipack"
$distDir = Join-Path $projectDir "dist"
$archivePath = Join-Path $distDir $archiveName
$stageRoot = Join-Path $buildDir "package"
$stageMod = Join-Path $stageRoot "autoclick"

if (Test-Path -LiteralPath $stageRoot) {
    $resolvedStage = (Resolve-Path -LiteralPath $stageRoot).Path
    if ($resolvedStage -ne [System.IO.Path]::GetFullPath($stageRoot)) {
        throw "Unexpected staging path: $resolvedStage"
    }
    Remove-Item -LiteralPath $resolvedStage -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stageMod | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $stageMod "resources") | Out-Null
New-Item -ItemType Directory -Force -Path $distDir | Out-Null

Copy-Item -LiteralPath $manifestPath -Destination (Join-Path $stageMod "manifest.json")
Copy-Item -LiteralPath $libraryPath -Destination (Join-Path $stageMod "libautoclick.so")
Copy-Item -LiteralPath $bridgeDex -Destination (Join-Path $stageMod "resources\attack_bridge.dex")
Copy-Item -LiteralPath $iconPath -Destination (Join-Path $stageMod "icon.png")
Copy-Item -LiteralPath $configDir -Destination (Join-Path $stageMod "config") -Recurse

if (Test-Path -LiteralPath $archivePath) {
    Remove-Item -LiteralPath $archivePath -Force
}
$tempZip = Join-Path $distDir ($archiveName + ".zip")
if (Test-Path -LiteralPath $tempZip) {
    Remove-Item -LiteralPath $tempZip -Force
}
# Build the ZIP entries with explicit forward-slash names. Windows PowerShell's
# Compress-Archive writes backslashes on some versions, which would hide the
# config/ and resources/ directories from Android's ZipInputStream.
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$stagePrefix = (Resolve-Path -LiteralPath $stageRoot).Path.TrimEnd("\") + "\"
$zipStream = [System.IO.Compression.ZipFile]::Open(
    $tempZip, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($file in (Get-ChildItem -LiteralPath $stageMod -Recurse -File)) {
        $entryName = $file.FullName.Substring($stagePrefix.Length).Replace("\", "/")
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $zipStream, $file.FullName, $entryName,
            [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
} finally {
    $zipStream.Dispose()
}
Move-Item -LiteralPath $tempZip -Destination $archivePath -Force

Write-Host ""
Write-Host "Built package: $archivePath"
Write-Host "Staged files:  $stageMod"
Write-Host "Target:        $mcLabel, Android arm64-v8a"
