param(
    [switch]$Jni,
    [switch]$Test
)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

$ucrt = "C:\msys64\ucrt64\bin"
if (Test-Path $ucrt) {
    $env:PATH = "$ucrt;$env:PATH"
}

if (-not (Test-Path "third_party\cubiomes\noise.c")) {
    git submodule update --init --recursive
}

$gcc = "C:/msys64/ucrt64/bin/gcc.exe"
$gxx = "C:/msys64/ucrt64/bin/g++.exe"
$gen = @()
if (Test-Path $gcc) {
    $gen = @("-DCMAKE_C_COMPILER=$gcc", "-DCMAKE_CXX_COMPILER=$gxx")
}

$args = @(
    "-S", ".", "-B", "build", "-G", "Ninja",
    "-DCMAKE_BUILD_TYPE=Release",
    "-DDUNGEON_BUILD_CLI=ON"
) + $gen

if ($Jni) {
    $args += "-DDUNGEON_BUILD_JNI=ON"
}

cmake @args
cmake --build build --parallel
Write-Host "OK: build\dungeon-finder.exe"
