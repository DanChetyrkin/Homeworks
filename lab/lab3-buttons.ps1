# Lab 3 buttons: one click = copy the task to main.c, build, flash (Part B: then the PC program).
# Start it with "Lab3 Runner.cmd" (double-click).
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[Windows.Forms.Application]::EnableVisualStyles()

$Runner = Join-Path $PSScriptRoot 'run-lab3.ps1'
$script:LastRun = $null

$form = New-Object Windows.Forms.Form
$form.Text = 'Lab 3'
$form.StartPosition = 'CenterScreen'
$form.FormBorderStyle = 'FixedSingle'
$form.MaximizeBox = $false
$form.TopMost = $true
$form.Font = New-Object Drawing.Font('Segoe UI', 12)
$form.ClientSize = New-Object Drawing.Size(312, 116)

function Start-Task([string]$task) {
    # close the window of the last run: its PC program holds the COM port
    if ($script:LastRun -and -not $script:LastRun.HasExited) {
        try { & taskkill.exe /PID $script:LastRun.Id /T /F | Out-Null } catch {}
    }
    $cmd = "& '$Runner' $task"
    if ($task.StartsWith('B')) { $cmd += ' -Monitor' }
    $full = "`$Host.UI.RawUI.WindowTitle = 'Lab 3 - $task'; try { $cmd } catch { Write-Host ''; Write-Host `$_ -ForegroundColor Red }"
    $script:LastRun = Start-Process powershell.exe -PassThru -ArgumentList @(
        '-NoProfile', '-NoExit', '-ExecutionPolicy', 'Bypass', '-Command', $full)
}

$i = 0
foreach ($task in 'A1', 'A2', 'A3', 'B1', 'B2', 'B3') {
    $b = New-Object Windows.Forms.Button
    $b.Text = $task
    $b.Location = New-Object Drawing.Point((12 + ($i % 3) * 100), (12 + [math]::Floor($i / 3) * 52))
    $b.Size = New-Object Drawing.Size(88, 42)
    $b.Add_Click({ param($s, $e) Start-Task $s.Text })
    $form.Controls.Add($b)
    $i++
}

[void]$form.ShowDialog()
