param(
    [switch]$Run,
    [switch]$Test,
    [string[]]$AppArgs = @()
)

$ErrorActionPreference = "Stop"
$Root = $PSScriptRoot
$SharedTc = Join-Path (Split-Path $Root -Parent) ".toolchain"
$LocalTc  = Join-Path $Root ".toolchain"
$TcDir    = if (Test-Path (Join-Path $LocalTc "w64devkit\bin\g++.exe")) { $LocalTc } else { $SharedTc }

$Gxx   = Join-Path $TcDir "w64devkit\bin\g++.exe"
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
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
$env:PATH = "$(Join-Path $TcDir 'w64devkit\bin');$env:PATH"

if ($Test) {
    $TestExe = Join-Path $BuildDir "test_logic_headless.exe"
    Write-Host "Compiling headless logic test (zero raylib headers/libs)..." -ForegroundColor Cyan
    & $Gxx -std=c++17 -O2 -Wall -Wextra `
        -I (Join-Path $Root "src") `
        (Join-Path $Root "src\logic\tavern_data.cpp") `
        (Join-Path $Root "src\logic\player_physics.cpp") `
        (Join-Path $Root "tests\test_logic_headless.cpp") `
        -static-libgcc -static-libstdc++ `
        -o $TestExe
    if ($LASTEXITCODE -ne 0) {
        throw "Headless test compilation failed with exit code $LASTEXITCODE"
    }
    & $TestExe
    if ($LASTEXITCODE -ne 0) {
        throw "Headless test execution failed with exit code $LASTEXITCODE"
    }
}

$OutExe = Join-Path $BuildDir "mesa_inn_poc.exe"
$Sources = @(
    (Join-Path $Root "src\logic\tavern_data.cpp"),
    (Join-Path $Root "src\logic\player_physics.cpp"),
    (Join-Path $Root "src\render\box_batch.cpp"),
    (Join-Path $Root "src\render\tavern_renderer.cpp"),
    (Join-Path $Root "src\main.cpp")
)

Write-Host "Compiling C++17 Pinecrest Inn (2-Story) POC..." -ForegroundColor Cyan
& $Gxx -std=c++17 -O2 -Wall -Wextra `
    -I (Join-Path $Root "src") `
    -isystem (Join-Path $RlDir "include") `
    @Sources `
    -L (Join-Path $RlDir "lib") `
    -lraylib -lopengl32 -lgdi32 -lwinmm `
    -static-libgcc -static-libstdc++ `
    -o $OutExe

if ($LASTEXITCODE -ne 0) {
    throw "Compilation failed with exit code $LASTEXITCODE"
}

Write-Host "Built standalone binary: $OutExe ($(([math]::Round((Get-Item $OutExe).Length / 1KB, 1))) KB)" -ForegroundColor Green

if ($Run) {
    & $OutExe @AppArgs
}
