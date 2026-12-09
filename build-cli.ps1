param(
    [switch]$Clean,
    [switch]$Amalgamate,
    [switch]$NoRun,
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$CliArgs
)

$ErrorActionPreference = "Stop"
$ProjectRoot = $PSScriptRoot
$BuildDir = "$ProjectRoot\build"

if ($Amalgamate) {
    Write-Host "[Amalgamate] Regenerating single_include/bitsmap.hpp..." -ForegroundColor Cyan
    python "$ProjectRoot\tools\amalgamate.py"
    if ($LASTEXITCODE -ne 0) { throw "Amalgamation failed." }
}

if ($Clean) {
    Write-Host "[Clean] Removing $BuildDir..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $BuildDir -ErrorAction SilentlyContinue
}

Write-Host "[Build] Configuring & building bitsmap-cli..." -ForegroundColor Cyan
$ExtraArgs = @()
if (-not (Test-Path "$BuildDir\CMakeCache.txt")) {
    foreach ($glfwCand in @(
        "C:\git\eatstrace\build\_deps\glfw-src",
        "C:\git\snessfxr\build\_deps\glfw-src"
    )) {
        if (Test-Path "$glfwCand\CMakeLists.txt") {
            $ExtraArgs += "-DFETCHCONTENT_SOURCE_DIR_GLFW=$($glfwCand -replace '\\','/')"
            break
        }
    }
}

cmake -S $ProjectRoot -B $BuildDir -DCMAKE_BUILD_TYPE=Release @ExtraArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

cmake --build $BuildDir --config Release --target bitsmap-cli
if ($LASTEXITCODE -ne 0) { throw "CMake build failed." }

Write-Host "[Build] CLI build complete!" -ForegroundColor Green

$ExePath = if (Test-Path "$BuildDir\Release\bitsmap-cli.exe") {
    "$BuildDir\Release\bitsmap-cli.exe"
} elseif (Test-Path "$BuildDir\bitsmap-cli.exe") {
    "$BuildDir\bitsmap-cli.exe"
} else {
    "$BuildDir\bitsmap-cli"
}

if (Test-Path $ExePath) {
    $Item = Get-Item $ExePath
    $SizeKB = [math]::Round($Item.Length / 1KB, 2)

    Write-Host ""
    Write-Host "==================== Build Artifacts ====================" -ForegroundColor Yellow
    Write-Host ("  {0,-24} : {1,10:N0} bytes ({2} KB)" -f $Item.Name, $Item.Length, $SizeKB) -ForegroundColor White
    Write-Host "  Dependencies             : Zero (100% Standalone Console Executable)" -ForegroundColor Green
    Write-Host "=========================================================" -ForegroundColor Yellow
    Write-Host ""

    if (-not $NoRun) {
        if ($CliArgs -and $CliArgs.Count -gt 0) {
            Write-Host "[Run] Executing: $ExePath $($CliArgs -join ' ')" -ForegroundColor Cyan
            & $ExePath @CliArgs
        } else {
            Write-Host "[Run] Running --help (pass arguments after script flags to process files)..." -ForegroundColor Cyan
            & $ExePath --help
        }
    }
} else {
    Write-Error "Could not locate compiled binary at $ExePath"
}
