# Runs a command file, shows a live progress bar, keeps the full log, prints only warnings/errors.
param(
  [string]$RunFile, [ValidateSet('build','package')][string]$Kind = 'build',
  [string]$LogDir, [string]$Name = 'build',
  [switch]$PickFolder, [string]$Default
)

if ($PickFolder) {
  Add-Type -AssemblyName System.Windows.Forms
  $d = New-Object System.Windows.Forms.FolderBrowserDialog
  $d.Description = 'Choose the output directory for the build'
  $d.ShowNewFolderButton = $true
  if ($Default -and (Test-Path (Split-Path $Default -Parent))) { $d.SelectedPath = (Split-Path $Default -Parent) }
  $top = New-Object System.Windows.Forms.Form -Property @{TopMost = $true}
  if ($d.ShowDialog($top) -eq 'OK') { Write-Output $d.SelectedPath }
  exit 0
}

New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$logFile = Join-Path $LogDir ("{0}-{1:yyyyMMdd-HHmmss}.log" -f $Name, (Get-Date))
$sw = [Diagnostics.Stopwatch]::StartNew()

# phase = name, start %, end %   (package splits the bar; a plain build uses 0-100)
$phases = if ($Kind -eq 'package') {
  @{ Build = @(0,35); Cook = @(35,75); Stage = @(75,88); Package = @(88,95); Archive = @(95,100) }
} else { @{ Build = @(0,100) } }
$phase = 'Build'; $phaseFrac = 0.0; $pct = 0; $detail = ''
$width = 30

function Render {
  $filled = [int]($width * $pct / 100)
  $bar = ('#' * $filled) + ('-' * ($width - $filled))
  $t = $sw.Elapsed.ToString('mm\:ss')
  $line = "[{0}] {1,3}%  {2,-8} {3}  {4}" -f $bar, $pct, $phase, $t, $detail
  $max = [Console]::WindowWidth - 1
  if ($line.Length -gt $max) { $line = $line.Substring(0, $max) }
  Write-Host ("`r" + $line.PadRight($max)) -NoNewline
}

$psi = New-Object Diagnostics.ProcessStartInfo
$psi.FileName = 'cmd.exe'
$psi.Arguments = "/c `"$RunFile`" 2>&1"
$psi.RedirectStandardOutput = $true
$psi.UseShellExecute = $false
$psi.CreateNoWindow = $true
$psi.StandardOutputEncoding = [Text.Encoding]::UTF8
$proc = [Diagnostics.Process]::Start($psi)

$writer = [IO.StreamWriter]::new($logFile, $false, [Text.Encoding]::UTF8)
Render
while (($line = $proc.StandardOutput.ReadLine()) -ne $null) {
  $writer.WriteLine($line)

  # phase markers (UAT)
  if     ($line -match 'BUILD COMMAND STARTED')   { $phase = 'Build';   $phaseFrac = 0 }
  elseif ($line -match 'COOK COMMAND STARTED')    { $phase = 'Cook';    $phaseFrac = 0 }
  elseif ($line -match 'STAGE COMMAND STARTED')   { $phase = 'Stage';   $phaseFrac = 0 }
  elseif ($line -match 'PACKAGE COMMAND STARTED') { $phase = 'Package'; $phaseFrac = 0 }
  elseif ($line -match 'ARCHIVE COMMAND STARTED') { $phase = 'Archive'; $phaseFrac = 0 }

  # compile steps from UBT: "[12/340] Compile ..."
  if ($line -match '^\s*\[(\d+)/(\d+)\]\s+(.*)$') {
    $phaseFrac = [double]$Matches[1] / [double]$Matches[2]
    $detail = ($Matches[3] -replace '^(Compile|Link|Creating|Building)\s+', '$1 ')
  }
  # cook progress: "Cooked packages 120  Packages Remain 380"
  elseif ($line -match 'Cooked [Pp]ackages\s+(\d+)\s+Packages Remain\s+(\d+)') {
    $done = [double]$Matches[1]; $left = [double]$Matches[2]
    if (($done + $left) -gt 0) { $phaseFrac = $done / ($done + $left) }
    $detail = "$($Matches[1]) cooked, $($Matches[2]) left"
  }

  $range = $phases[$phase]; if (-not $range) { $range = @(0,100) }
  $pct = [int]($range[0] + ($range[1] - $range[0]) * [math]::Min($phaseFrac, 1.0))

  if ($line -match '\berror\b|: warning |\bWarning:|Fatal|BUILD FAILED|Cook failed' -and $line -notmatch '0 error') {
    Write-Host ("`r" + (' ' * ([Console]::WindowWidth - 1)) + "`r" + $line)
  }
  Render
}
$proc.WaitForExit()
$writer.Close()
if ($proc.ExitCode -eq 0) { $pct = 100; $detail = 'done' }
Render
Write-Host ''
Write-Host "Log: $logFile"
exit $proc.ExitCode
