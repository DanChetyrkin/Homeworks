<#
  Lab 4 runner: put a task in main.c, build it, flash it to the board.

  VS Code: Terminal -> Run Task -> Lab4 A1 ... Lab4 B3. From a terminal in this folder:
    .\run-lab4.ps1 A1                          # A1, the square
    .\run-lab4.ps1 A1 -Set SHOW_STAIRCASE=1    # A1, the staircase
    .\run-lab4.ps1 A3 -Set SAMPLE_METHOD=3     # A3, 0 table 1 float 2 float+2048.0 3 double 4 CORDIC
    .\run-lab4.ps1 B2 -Monitor
    .\run-lab4.ps1 B3 -Set USE_DOUBLE=1 -Monitor
    .\run-lab4.ps1 B3 -NoFlash                 # build only

  -Set changes only the copy in Core\Src\main.c, not the file in tasks\.
#>
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [ValidateSet('A1', 'A2', 'A3', 'B1', 'B2', 'B3')]
    [string]$Task,

    [string[]]$Set = @(),   # NAME=NUMBER, e.g. SHOW_STAIRCASE=1

    [switch]$NoFlash,       # build only
    [switch]$Monitor        # B2, B3: open the serial port after the flash
)

$ErrorActionPreference = 'Stop'
$Root = $PSScriptRoot
$Bundles = Join-Path $env:LOCALAPPDATA 'stm32cube\bundles'

$XY = 'CH1 = A2 (PA4, X)   CH2 = SCK/D13 (PA5, Y)   scope in XY mode'
$Busy = 'CH1 = A2 (PA4)   CH2 = D2 (PA10, busy pin)   scope in Y-T (Main) mode'
$Tasks = @{
    A1 = @{ Project = 'lab4partA'; Elf = 'lab4partA.elf'; File = 'lab4partAtask1.c'; Serial = $false; Scope = @("square:    $XY", 'staircase: CH1 = A2 (PA4)   scope in Y-T (Main) mode') }
    A2 = @{ Project = 'lab4partA'; Elf = 'lab4partA.elf'; File = 'lab4partAtask2.c'; Serial = $false; Scope = @("circle:    $XY", "handler:   $Busy") }
    A3 = @{ Project = 'lab4partA'; Elf = 'lab4partA.elf'; File = 'lab4partAtask3.c'; Serial = $false; Scope = @($Busy) }
    B1 = @{ Project = 'lab4partB'; Elf = 'lab04_partB.elf'; File = 'lab4partBtask1.c'; Serial = $false; Scope = @("figure:    $XY", "handler:   $Busy") }
    B2 = @{ Project = 'lab4partB'; Elf = 'lab04_partB.elf'; File = 'lab4partBtask2.c'; Serial = $true;  Scope = @("names:     $XY", "handler:   $Busy") }
    B3 = @{ Project = 'lab4partB'; Elf = 'lab04_partB.elf'; File = 'lab4partBtask3.c'; Serial = $true;  Scope = @("names:     $XY") }
}

function Write-Step($text) { Write-Host ''; Write-Host "==> $text" -ForegroundColor Cyan }

function Find-Tool($bundle, $exe) {
    # newest version folder of a STM32Cube bundle that has the exe
    $dir = Join-Path $Bundles $bundle
    if (-not (Test-Path $dir)) { return $null }
    return Get-ChildItem $dir -Directory | Sort-Object Name -Descending |
        ForEach-Object { Join-Path $_.FullName "bin\$exe" } |
        Where-Object { Test-Path $_ } | Select-Object -First 1
}

$t = $Tasks[$Task]
$Project = Join-Path $Root $t.Project
$Source = Join-Path $Project "tasks\$($t.File)"
$MainC = Join-Path $Project 'Core\Src\main.c'
$BuildDir = Join-Path $Project 'build\Debug'

Write-Host "Lab 4 - task $Task   ($($t.Project)\tasks\$($t.File))" -ForegroundColor Yellow

# ---- 1. main.c ---------------------------------------------------------------
Write-Step 'Copy the task into Core\Src\main.c'
$text = [IO.File]::ReadAllText($Source)
$Set = @($Set | ForEach-Object { $_ -split '[,\s]+' } | Where-Object { $_ })   # "A=1,B=2" also works
foreach ($pair in $Set) {
    if ($pair -notmatch '^([A-Za-z_][A-Za-z0-9_]*)=(\d+)$') {
        throw "Bad -Set value '$pair'. Use NAME=NUMBER, e.g. SHOW_STAIRCASE=1."
    }
    $name = $Matches[1]; $value = $Matches[2]
    $rx = New-Object Text.RegularExpressions.Regex ("(?m)^(#define\s+$name\s+)\d+(U?)(?=\s)")
    if (-not $rx.IsMatch($text)) { throw "$($t.File) has no '#define $name' with a whole number." }
    $text = $rx.Replace($text, "`${1}${value}`${2}", 1)
}
[IO.File]::WriteAllText($MainC, $text, (New-Object Text.UTF8Encoding $false))
# show the switches that are now in main.c
[regex]::Matches($text, '(?m)^#define\s+(SHOW_STAIRCASE|SAMPLE_METHOD|NAME|USE_DOUBLE|DRAW_INTO_FRONT)\s+("[^"]*"|\S+)') |
    ForEach-Object { Write-Host "   $($_.Groups[1].Value) = $($_.Groups[2].Value)" }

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
    $made = Select-String -Path $cache -Pattern '^CMAKE_HOME_DIRECTORY:INTERNAL=(.+)$' | Select-Object -First 1
    $want = (Resolve-Path $Project).Path.TrimEnd('\').Replace('\', '/')
    if (-not $made -or $made.Matches[0].Groups[1].Value.TrimEnd('/') -ne $want) {
        Write-Host '   build\Debug was made in another folder - configuring it again' -ForegroundColor DarkYellow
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
$Elf = Join-Path $BuildDir "$($t.Elf)"
if (-not (Test-Path $Elf)) { throw "The build made no $Elf" }
Write-Host "   $Elf" -ForegroundColor Green

# ---- 3. flash ----------------------------------------------------------------
if ($NoFlash) { Write-Step 'Build only: not flashed.'; return }

Write-Step 'Flash (ST-LINK, SWD)'
$prog = Find-Tool 'programmer' 'STM32_Programmer_CLI.exe'
if (-not $prog) { $prog = 'STM32_Programmer_CLI' }
& $prog -c port=SWD -w $Elf -v -rst
if ($LASTEXITCODE) { throw 'Flash failed. Is the board connected by USB? Close any open debug session.' }
Write-Host "   Task $Task is running on the board." -ForegroundColor Green

Write-Step 'Scope (jumper JP8 at [2-3], both ground clips on the GND beside D13)'
$t.Scope | ForEach-Object { Write-Host "   $_" }

# ---- 4. serial port (B2, B3) ---------------------------------------------------
if ($Monitor -and $t.Serial) {
    # an older run of this program still holds the COM port: stop it
    Get-CimInstance Win32_Process -Filter "Name like 'python%'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -match 'lab04_serial\.py' } |
        ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
    Write-Step 'Serial port, 115200 baud   (Ctrl+C to stop)'
    & python (Join-Path $Project 'lab04_serial.py')
}
