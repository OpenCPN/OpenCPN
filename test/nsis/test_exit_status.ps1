# SPDX-License-Identifier: GPL-2.0-or-later
# Run on a disposable, already elevated Windows runner with NSIS installed.
$ErrorActionPreference = 'Stop'
$compiler = @(
  "${env:ProgramFiles(x86)}\NSIS\makensis.exe",
  "$env:ProgramFiles\NSIS\makensis.exe"
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (!$compiler) { $compiler = (Get-Command makensis.exe).Source }
$probe = Join-Path $env:TEMP "ocpn-nsis-$([guid]::NewGuid()).exe"

function Test-SetupStatus([string] $Name, [int] $Expected, [string[]] $Flags, [switch] $Cancel) {
  & $compiler /V2 "/DPROBE=$probe" @Flags "$PSScriptRoot\exit_status.nsi"
  if ($LASTEXITCODE) { throw "NSIS compile failed for $Name" }
  if ($Cancel) {
    $p = Start-Process -FilePath $probe -PassThru
    for ($i = 0; $i -lt 100 -and !$p.HasExited; $i++) {
      Start-Sleep -Milliseconds 100
      $p.Refresh()
      if ($p.MainWindowHandle -and $p.CloseMainWindow()) { break }
    }
  } else {
    $p = Start-Process -FilePath $probe -ArgumentList '/S' -PassThru
  }
  if (!$p.WaitForExit(20000)) { throw "$Name timed out" }
  Write-Host "$Name returned $($p.ExitCode), expected $Expected"
  if ($p.ExitCode -ne $Expected) { throw "$Name status mismatch" }
}

function Test-PluginResult($Name,$Status,$Mode,$Child,$Admin,$Expected) {
  $params = @("/DTEST_STATUS=$Status","/DTEST_MODE=$Mode","/DTEST_EXIT=$Child","/DTEST_ADMIN=$Admin")
  Test-SetupStatus -Name $Name -Expected $Expected -Flags $params
}

try {
  Test-SetupStatus -Name Success -Expected 0
  Test-SetupStatus -Name InstallFailure -Expected 2 -Flags '/DFAIL'
  Test-SetupStatus -Name Cancel -Expected 1 -Cancel

  Test-PluginResult AlreadyAdmin 0 2 1223 1 0
  Test-PluginResult ElevationDenied 1223 0 1223 0 1223
  Test-PluginResult NonAdmin 0 2 1223 0 1223
  Test-PluginResult ChildCancelled 0 1 1223 1 1223
  Test-PluginResult ChildFailed 0 1 2 1 2
  Test-PluginResult ChildReboot 0 1 3010 1 3010
  Test-PluginResult OtherStatus 0 2 3010 1 3010
  Test-PluginResult ElevationError 1062 0 1062 0 1062
} finally {
  if (Test-Path $probe) { Remove-Item -LiteralPath $probe }
}
