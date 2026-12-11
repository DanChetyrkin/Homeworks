<#
  Lab 3 runner: put a task in main.c, build it, flash it to the board.

  Examples (run from this folder):
    .\run-lab3.ps1 A1                         # A1, 1 Hz blink
    .\run-lab3.ps1 A1 -Set A1_STAGE=2         # A1, 4 Hz blink
    .\run-lab3.ps1 A3 -Set A3_SLOW_PWM=1      # A3, 5 Hz PWM
    .\run-lab3.ps1 B1 -Set USE_MUTEX=1 -Monitor
    .\run-lab3.ps1 B2 -Set QUANTUM_MS=4 -Monitor
    .\run-lab3.ps1 B3 -NoFlash                # build only

  Steps:
    1. copy tasks\<file>.c over Core\Src\main.c (switches from -Set are written in)
    2. build with CMake + Ninja (STM32Cube bundles)
    3. flash with STM32_Programmer_CLI over SWD and reset the board
    4. with -Monitor (Part B only): run the PC program (lab03_mutex/rr/fifo.py)
#>
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [ValidateSet('A1', 'A2', 'A3', 'B1', 'B2', 'B3')]
    [string]$Task,

    [string[]]$Set = @(),   # NAME=VALUE, e.g. USE_MUTEX=1

    [switch]$NoFlash,       # build only
    [switch]$Monitor        # Part B: start the PC program after the flash
)

$ErrorActionPreference = 'Stop'
$Root = $PSScriptRoot
$Bundles = Join-Path $env:LOCALAPPDATA 'stm32cube\bundles'

$Tasks = @{
    A1 = @{ Project = 'lab3';      Elf = 'LAB3.elf';      File = 'lab3partAtask1.c'; Py = $null }
    A2 = @{ Project = 'lab3';      Elf = 'LAB3.elf';      File = 'lab3partAtask2.c'; Py = $null }
    A3 = @{ Project = 'lab3';      Elf = 'LAB3.elf';      File = 'lab3partAtask3.c'; Py = $null }
    B1 = @{ Project = 'lab3partB'; Elf = 'lab3partB.elf'; File = 'lab3partBtask1.c'; Py = 'lab03_mutex.py' }
    B2 = @{ Project = 'lab3partB'; Elf = 'lab3partB.elf'; File = 'lab3partBtask2.c'; Py = 'lab03_rr.py' }
    B3 = @{ Project = 'lab3partB'; Elf = 'lab3partB.elf'; File = 'lab3partBtask3.c'; Py = 'lab03_fifo.py' }
}

function Write-Step($text) { Write-Host ''; Write-Host "==> $text" -ForegroundColor Cyan }

function Find-Tool($bundle, $exe) {
    # newest version folder of a STM32Cube bundle that has the exe
    $dir = Join-Path $Bundles $bundle
    if (-not (Test-Path $dir)) { return $null }
    $hit = Get-ChildItem $dir -Directory | Sort-Object Name -Descending |
        ForEach-Object { Join-Path $_.FullName "bin\$exe" } |
        Where-Object { Test-Path $_ } | Select-Object -First 1
    return $hit
}

$t = $Tasks[$Task]
$Project = Join-Path $Root $t.Project
$Source = Join-Path $Project "tasks\$($t.File)"
$MainC = Join-Path $Project 'Core\Src\main.c'
$BuildDir = Join-Path $Project 'build\Debug'

Write-Host "Lab 3 - task $Task   ($($t.Project)\tasks\$($t.File))" -ForegroundColor Yellow

# ---- 1. main.c ---------------------------------------------------------------
Write-Step 'Copy the task into Core\Src\main.c'
$text = [IO.File]::ReadAllText($Source)
$Set = @($Set | ForEach-Object { $_ -split '[,\s]+' } | Where-Object { $_ })   # "A=1,B=2" also works
foreach ($pair in $Set) {
    if ($pair -notmatch '^\s*([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(\d+)\s*$') {
        throw "Bad -Set value '$pair'. Use NAME=NUMBER, e.g. USE_MUTEX=1."
    }
    $name = $Matches[1]; $value = $Matches[2]
    $rx = New-Object Text.RegularExpressions.Regex ("(?m)^(#define\s+$name\s+)\d+U?")
    if (-not $rx.IsMatch($text)) { throw "$($t.File) has no '#define $name'." }
    $text = $rx.Replace($text, "`${1}${value}U", 1)
    Write-Host "   #define $name ${value}U"
}
[IO.File]::WriteAllText($MainC, $text, (New-Object Text.UTF8Encoding $false))
Write-Host "   $MainC"

# ---- 2. build ----------------------------------------------------------------
Write-Step 'Build'
$gcc = Find-Tool 'gnu-tools-for-stm32' 'arm-none-eabi-gcc.exe'
$ninja = Find-Tool 'ninja' 'ninja.exe'
if (-not $gcc -or -not $ninja) { throw "GCC or Ninja not found under $Bundles. Open the project once in VS Code (STM32Cube extension)." }
$env:PATH = (Split-Path $gcc) + ';' + (Split-Path $ninja) + ';' + $env:PATH

# a build folder copied from another PC points to that PC's paths: make it again
$cmake = $null
$cache = Join-Path $BuildDir 'CMakeCache.txt'
if (Test-Path $cache) {
    $home_ = Select-String -Path $cache -Pattern '^CMAKE_HOME_DIRECTORY:INTERNAL=(.+)$' | Select-Object -First 1
    $want = (Resolve-Path $Project).Path.TrimEnd('\').Replace('\', '/')
    if (-not $home_ -or $home_.Matches[0].Groups[1].Value.TrimEnd('/') -ne $want) {
        Write-Host "   build\Debug was made in another folder - configuring it again" -ForegroundColor DarkYellow
        Remove-Item $BuildDir -Recurse -Force
    }
}
# use the cmake the build folder was made with, so ninja does not reconfigure with another version
if (Test-Path $cache) {
    $line = Select-String -Path $cache -Pattern '^CMAKE_COMMAND:INTERNAL=(.+)$' | Select-Object -First 1
    if ($line -and (Test-Path $line.Matches[0].Groups[1].Value)) { $cmake = $line.Matches[0].Groups[1].Value }
}
if (-not $cmake) { $cmake = Find-Tool 'cmake' 'cmake.exe' }
if (-not $cmake) { $cmake = 'cmake' }

if (-not (Test-Path (Join-Path $BuildDir 'build.ninja'))) {
    Push-Location $Project
    try { & $cmake --preset Debug; if ($LASTEXITCODE) { throw 'CMake configure failed.' } }
    finally { Pop-Location }
}
& $cmake --build $BuildDir
if ($LASTEXITCODE) { throw 'Build failed (see the errors above).' }
$Elf = Join-Path $BuildDir $t.Elf
Write-Host "   $Elf" -ForegroundColor Green

# ---- 3. flash ----------------------------------------------------------------
if ($NoFlash) {
    Write-Step 'Build only: not flashed.'
} else {
    Write-Step 'Flash (ST-LINK, SWD)'
    $prog = Find-Tool 'programmer' 'STM32_Programmer_CLI.exe'
    if (-not $prog) { $prog = 'STM32_Programmer_CLI' }
    & $prog -c port=SWD -w $Elf -v -rst
    if ($LASTEXITCODE) { throw 'Flash failed. Is the board connected by USB? Close any open debug session.' }
    Write-Host "   Task $Task is running on the board." -ForegroundColor Green
}

# ---- 4. PC program (Part B) ---------------------------------------------------
if ($Monitor -and $t.Py) {
    # an older PC program still holds the COM port: stop it
    Get-CimInstance Win32_Process -Filter "Name like 'python%'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -match 'lab03_(mutex|rr|fifo)\.py' } |
        ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
    Write-Step "PC program: python $($t.Py)   (Ctrl+C to stop)"
    Write-Host '   If the COM port is busy: kill the VS Code Serial Monitor terminal tab.'
    # the ST-LINK port can show up as "USB Serial Device": find it by ST's USB vendor id 0483
    $port = (& python -c "import serial.tools.list_ports as l; print(next((p.device for p in l.comports() if p.vid == 0x0483), ''))").Trim()
    $pyArgs = @($t.Py)
    if ($port) { $pyArgs += @('--port', $port); Write-Host "   board on $port" }
    Push-Location $Project
    try { & python @pyArgs } finally { Pop-Location }
}
