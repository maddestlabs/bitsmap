param(
    [switch]$Clean,
    [switch]$Amalgamate,
    [switch]$NoRun,
    [int]$Port = 8080
)

$ErrorActionPreference = "Stop"
$ProjectRoot = $PSScriptRoot
$BuildDir = "$ProjectRoot\build-wasm"
$DistDir = "$ProjectRoot\dist-web"

if ($Amalgamate) {
    Write-Host "[Amalgamate] Regenerating single_include/bitsmap.hpp..." -ForegroundColor Cyan
    python "$ProjectRoot\tools\amalgamate.py"
    if ($LASTEXITCODE -ne 0) { throw "Amalgamation failed." }
}

if (-not (Get-Command emcmake -ErrorAction SilentlyContinue)) {
    $CandidateEmsdk = @(
        "C:\git\eatsbeats\emsdk",
        "C:\emsdk",
        "C:\git\emsdk",
        "$env:USERPROFILE\emsdk",
        "$ProjectRoot\emsdk"
    )
    foreach ($cand in $CandidateEmsdk) {
        $batScript = Join-Path $cand "emsdk_env.bat"
        if (Test-Path $batScript) {
            Write-Host "[Emscripten] Activating SDK at $cand..." -ForegroundColor DarkCyan
            cmd.exe /c "call `"$batScript`" > nul && set" | ForEach-Object {
                if ($_ -match '^(.*?)=(.*)$') {
                    [System.Environment]::SetEnvironmentVariable($matches[1], $matches[2], "Process")
                }
            }
            break
        }
    }
}

if (-not (Get-Command emcmake -ErrorAction SilentlyContinue)) {
    throw "emcmake not found on PATH. Please install/activate Emscripten (emsdk_env.bat) and retry."
}

if ($Clean) {
    Write-Host "[Clean] Removing $BuildDir and $DistDir..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $BuildDir -ErrorAction SilentlyContinue
    Remove-Item -Recurse -Force $DistDir -ErrorAction SilentlyContinue
}

if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    $ninjaDir = python -c "import ninja; print(ninja.BIN_DIR)" 2>$null
    if ($ninjaDir -and (Test-Path $ninjaDir)) {
        $env:PATH = "$ninjaDir;$env:PATH"
    } else {
        $vsNinja = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($vsNinja) {
            $env:PATH = "$($vsNinja.DirectoryName);$env:PATH"
        }
    }
}

Write-Host "[Build] Configuring WebAssembly target with Emscripten..." -ForegroundColor Cyan
$GeneratorArgs = @()
if (Get-Command ninja -ErrorAction SilentlyContinue) {
    $GeneratorArgs = @("-G", "Ninja")
}

emcmake cmake -S $ProjectRoot -B $BuildDir @GeneratorArgs -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "Emscripten CMake configure failed." }

cmake --build $BuildDir
if ($LASTEXITCODE -ne 0) { throw "Emscripten build failed." }

Write-Host "[Build] WebAssembly build complete! Files generated in $DistDir" -ForegroundColor Green

Write-Host ""
Write-Host "==================== Build Artifacts ====================" -ForegroundColor Yellow
$TotalBytes = 0
Get-ChildItem -Path $DistDir -File | Where-Object { $_.Extension -in ".html", ".js", ".wasm", ".data" } | ForEach-Object {
    $KB = [math]::Round($_.Length / 1KB, 2)
    $TotalBytes += $_.Length
    Write-Host ("  {0,-24} : {1,10:N0} bytes ({2} KB)" -f $_.Name, $_.Length, $KB) -ForegroundColor White
}
$TotalKB = [math]::Round($TotalBytes / 1KB, 2)
Write-Host ("  {0,-24} : {1,10:N0} bytes ({2} KB)" -f "TOTAL WEB PAYLOAD", $TotalBytes, $TotalKB) -ForegroundColor Green
Write-Host "=========================================================" -ForegroundColor Yellow
Write-Host ""

if (-not $NoRun) {
    $Url = "http://localhost:$Port/"
    Write-Host "[Serve] Starting local HTTP server at $Url (Ctrl+C to stop)..." -ForegroundColor Cyan
    Start-Process $Url
    python -m http.server $Port --directory $DistDir
}
