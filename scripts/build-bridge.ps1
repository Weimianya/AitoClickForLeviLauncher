param(
    [string]$AndroidHome = "",
    [string]$JdkHome = ""
)

$ErrorActionPreference = "Stop"

$projectDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$sourcePath = Join-Path $projectDir "tools\AttackBridge.java"

if ([string]::IsNullOrWhiteSpace($AndroidHome)) {
    if (-not [string]::IsNullOrWhiteSpace($env:ANDROID_HOME)) { $AndroidHome = $env:ANDROID_HOME }
    elseif (-not [string]::IsNullOrWhiteSpace($env:ANDROID_SDK_ROOT)) { $AndroidHome = $env:ANDROID_SDK_ROOT }
    else { $AndroidHome = Join-Path $env:LOCALAPPDATA "Android\Sdk" }
}
if (-not (Test-Path -LiteralPath $AndroidHome)) {
    throw "Android SDK not found at $AndroidHome. Pass -AndroidHome."
}

if ([string]::IsNullOrWhiteSpace($JdkHome)) {
    if (-not [string]::IsNullOrWhiteSpace($env:JAVA_HOME)) { $JdkHome = $env:JAVA_HOME }
}
$javac = if ($JdkHome -and (Test-Path -LiteralPath (Join-Path $JdkHome "bin\javac.exe"))) {
    Join-Path $JdkHome "bin\javac.exe"
} else {
    (Get-Command javac -ErrorAction Stop).Source
}

$platform = Get-ChildItem -LiteralPath (Join-Path $AndroidHome "platforms") -Directory |
    Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName "android.jar") } |
    Sort-Object Name -Descending |
    Select-Object -First 1
if (-not $platform) { throw "No Android platform/android.jar found under $AndroidHome\platforms." }
$androidJar = Join-Path $platform.FullName "android.jar"

$buildTools = Get-ChildItem -LiteralPath (Join-Path $AndroidHome "build-tools") -Directory |
    Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName "d8.bat") } |
    Sort-Object Name -Descending |
    Select-Object -First 1
if (-not $buildTools) { throw "No Android build-tools with d8.bat found under $AndroidHome\build-tools." }
$d8 = Join-Path $buildTools.FullName "d8.bat"

$bridgeBuild = Join-Path $projectDir "build\bridge"
$classesDir = Join-Path $bridgeBuild "classes"
$dexDir = Join-Path $bridgeBuild "dex"
if (Test-Path -LiteralPath $bridgeBuild) {
    $resolved = (Resolve-Path -LiteralPath $bridgeBuild).Path
    $expected = [System.IO.Path]::GetFullPath($bridgeBuild)
    if ($resolved -ne $expected) { throw "Unexpected bridge build path: $resolved" }
    Remove-Item -LiteralPath $resolved -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $classesDir, $dexDir | Out-Null

Write-Host "Compiling AttackBridge.java against $androidJar..."
& $javac -encoding UTF-8 -source 8 -target 8 -Xlint:-options -classpath $androidJar `
    -d $classesDir $sourcePath
if ($LASTEXITCODE -ne 0) { throw "javac failed with exit code $LASTEXITCODE" }

Write-Host "Converting AttackBridge to DEX (min API 28)..."
# Pass every generated .class (including AttackBridge$1, AttackBridge$2, ...).
# D8 does not pull in anonymous inner classes automatically when given only
# the outer .class file.
$classFiles = Get-ChildItem -LiteralPath (Join-Path $classesDir "org\autoclick") -Filter "*.class" |
    ForEach-Object { $_.FullName }
if (-not $classFiles) { throw "javac did not produce any AttackBridge class files." }
& $d8 --release --min-api 28 --lib $androidJar --output $dexDir @classFiles
if ($LASTEXITCODE -ne 0) { throw "d8 failed with exit code $LASTEXITCODE" }

$dex = Join-Path $dexDir "classes.dex"
$outputDir = Join-Path $projectDir "resources"
New-Item -ItemType Directory -Force -Path $outputDir | Out-Null
Copy-Item -LiteralPath $dex -Destination (Join-Path $outputDir "attack_bridge.dex") -Force
Write-Host "Wrote resources/attack_bridge.dex ($((Get-Item -LiteralPath (Join-Path $outputDir 'attack_bridge.dex')).Length) bytes)"
