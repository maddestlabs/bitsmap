param(
    [switch]$Clean,
    [switch]$Amalgamate,
    [switch]$NoRun,
    [switch]$Wait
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

Write-Host "[Build] Configuring & building bitsmap (Desktop GUI)..." -ForegroundColor Cyan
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

cmake --build $BuildDir --config Release --target bitsmap
if ($LASTEXITCODE -ne 0) { throw "CMake build failed." }

Write-Host "[Build] Desktop GUI build complete!" -ForegroundColor Green

$ExePath = if (Test-Path "$BuildDir\Release\bitsmap.exe") {
    "$BuildDir\Release\bitsmap.exe"
} elseif (Test-Path "$BuildDir\bitsmap.exe") {
    "$BuildDir\bitsmap.exe"
} else {
    "$BuildDir\bitsmap"
}

if (Test-Path $ExePath) {
    $Item = Get-Item $ExePath
    $SizeKB = [math]::Round($Item.Length / 1KB, 2)

    Write-Host ""
    Write-Host "==================== Build Artifacts ====================" -ForegroundColor Yellow
    Write-Host ("  {0,-24} : {1,10:N0} bytes ({2} KB)" -f $Item.Name, $Item.Length, $SizeKB) -ForegroundColor White
    Write-Host "  Stack                    : GLFW + OpenGL + Clay + 8x16 Font" -ForegroundColor Gray
    Write-Host "  Dependencies             : Zero (100% Standalone Static Executable)" -ForegroundColor Green
    Write-Host "=========================================================" -ForegroundColor Yellow
    Write-Host ""

    if (-not $NoRun) {
        Write-Host "[Run] Launching $ExePath..." -ForegroundColor Cyan
        if ($Wait) {
            Start-Process -FilePath $ExePath -Wait
        } else {
            Start-Process -FilePath $ExePath
        }
    }
} else {
    Write-Error "Could not locate compiled binary at $ExePath"
}
