param(
    [switch]$Run,
    [switch]$Test,
    [switch]$Smoke,
    [switch]$Debug,
    [string[]]$AppArgs = @()
)
# Build script for the Mesa Adventure C++17 / raylib port.
#   .\build.ps1            build the game  (build\mesa_adventure.exe)
#   .\build.ps1 -Test      build + run the headless core tests (no raylib headers or libs linked)
#   .\build.ps1 -Run       build + launch the game
#   .\build.ps1 -Smoke     build + run the game for a few scripted seconds and save a screenshot
$ErrorActionPreference = "Continue"
$Root = $PSScriptRoot
$SharedTc = Join-Path (Split-Path $Root -Parent) ".toolchain"
$LocalTc = Join-Path $Root ".toolchain"
$TcDir = if (Test-Path (Join-Path $LocalTc "w64devkit\bin\g++.exe")) { $LocalTc } else { $SharedTc }
$Gxx = Join-Path $TcDir "w64devkit\bin\g++.exe"
$RlDir = Join-Path $TcDir "raylib-6.2_win64_mingw-w64"

if (-not (Test-Path $Gxx)) {
    Write-Host "Bootstrapping portable w64devkit (GCC C++17) into $TcDir..." -ForegroundColor Yellow
    New-Item -ItemType Directory -Force -Path $TcDir | Out-Null
    $w64Exe = Join-Path $TcDir "w64devkit.7z.exe"
    Invoke-WebRequest -Uri "https://github.com/skeeto/w64devkit/releases/download/v2.12.0/w64devkit-x64-2.12.0.7z.exe" -OutFile $w64Exe
    & $w64Exe -y "-o$TcDir" | Out-Null
    Remove-Item $w64Exe -Force
}
if (-not (Test-Path (Join-Path $RlDir "include\raylib.h"))) {
    Write-Host "Bootstrapping portable raylib 6.2 (MinGW-w64) into $TcDir..." -ForegroundColor Yellow
    New-Item -ItemType Directory -Force -Path $TcDir | Out-Null
    $rlZip = Join-Path $TcDir "raylib.zip"
    Invoke-WebRequest -Uri "https://github.com/raysan5/raylib/releases/download/6.2/raylib-6.2_win64_mingw-w64.zip" -OutFile $rlZip
    Expand-Archive -Path $rlZip -DestinationPath $TcDir -Force
    Remove-Item $rlZip -Force
}

$BuildDir = Join-Path $Root "build"
$ObjDir = Join-Path $BuildDir "obj"
New-Item -ItemType Directory -Force -Path $ObjDir | Out-Null
$env:PATH = "$(Join-Path $TcDir 'w64devkit\bin');$env:PATH"
$Opt = if ($Debug) { @("-O0", "-g") } else { @("-O2") }
$Common = @("-std=c++17") + $Opt + @("-Wall", "-Wextra", "-Wno-missing-field-initializers", "-I", (Join-Path $Root "src"))

$CoreSrc = Get-ChildItem (Join-Path $Root "src\core") -Filter *.cpp | ForEach-Object { $_.FullName }

function Compile-Objects([string[]]$Sources, [string[]]$ExtraFlags, [string]$Tag) {
    $objs = @()
    foreach ($src in $Sources) {
        $name = [IO.Path]::GetFileNameWithoutExtension($src)
        $obj = Join-Path $ObjDir "$Tag-$name.o"
        $needs = -not (Test-Path $obj)
        if (-not $needs) {
            $objTime = (Get-Item $obj).LastWriteTime
            if ((Get-Item $src).LastWriteTime -gt $objTime) { $needs = $true }
            else {
                # any header newer than the object -> rebuild (headers are few; keep it simple)
                $hdrs = Get-ChildItem (Join-Path $Root "src") -Recurse -Include *.hpp
                foreach ($h in $hdrs) { if ($h.LastWriteTime -gt $objTime) { $needs = $true; break } }
            }
        }
        if ($needs) {
            Write-Host "  compiling $name.cpp" -ForegroundColor DarkGray
            & $Gxx @Common @ExtraFlags -c $src -o $obj 2>&1 | Out-Host  # keep diagnostics out of the return value
            if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $src" }
        }
        $objs += $obj
    }
    return $objs
}

if ($Test) {
    Write-Host "Compiling headless core tests (zero raylib headers/libs)..." -ForegroundColor Cyan
    $coreObjs = @(Compile-Objects $CoreSrc @() "core")
    $testObjs = @(Compile-Objects @((Join-Path $Root "tests\test_core.cpp")) @() "test")
    $TestExe = Join-Path $BuildDir "test_core.exe"
    & $Gxx @coreObjs @testObjs -static-libgcc -static-libstdc++ -o $TestExe
    if ($LASTEXITCODE -ne 0) { throw "Test link failed" }
    Push-Location $Root
    & $TestExe
    $code = $LASTEXITCODE
    Pop-Location
    if ($code -ne 0) { throw "Headless tests failed ($code)" }
}

Write-Host "Compiling game (C++17 + raylib 6.2)..." -ForegroundColor Cyan
$RlFlags = @("-isystem", (Join-Path $RlDir "include"))
$coreObjs = @(Compile-Objects $CoreSrc @() "core")
$GameSrc = @()
$GameSrc += Get-ChildItem (Join-Path $Root "src\render") -Filter *.cpp | ForEach-Object { $_.FullName }
$GameSrc += Get-ChildItem (Join-Path $Root "src\ui") -Filter *.cpp -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName }
$GameSrc += Get-ChildItem (Join-Path $Root "src\app") -Filter *.cpp | ForEach-Object { $_.FullName }
$gameObjs = @(Compile-Objects $GameSrc $RlFlags "game")
$OutExe = Join-Path $BuildDir "mesa_adventure.exe"
& $Gxx @coreObjs @gameObjs -L (Join-Path $RlDir "lib") -lraylib -lopengl32 -lgdi32 -lwinmm -static-libgcc -static-libstdc++ -o $OutExe
if ($LASTEXITCODE -ne 0) { throw "Link failed" }
Write-Host "Built $OutExe" -ForegroundColor Green

if ($Smoke) {
    Push-Location $Root
    & $OutExe --smoke @AppArgs
    $code = $LASTEXITCODE
    Pop-Location
    if ($code -ne 0) { throw "Smoke run failed ($code)" }
}
if ($Run) {
    Push-Location $Root
    & $OutExe @AppArgs
    Pop-Location
}



