# Falla si el .vst3 importa funciones de Windows posteriores a Windows 10 1511.
param([Parameter(Mandatory = $true)][string]$Path)
$bad = @(
  'GetDpiForWindow','GetDpiForSystem','GetSystemMetricsForDpi','SystemParametersInfoForDpi',
  'AdjustWindowRectExForDpi','EnableNonClientDpiScaling','SetThreadDpiAwarenessContext',
  'GetThreadDpiAwarenessContext','GetWindowDpiAwarenessContext','GetAwarenessFromDpiAwarenessContext',
  'AreDpiAwarenessContextsEqual','IsValidDpiAwarenessContext','GetDpiFromDpiAwarenessContext',
  'SetProcessDpiAwarenessContext','SetThreadDpiHostingBehavior','GetThreadDpiHostingBehavior',
  'GetWindowDpiHostingBehavior','SetThreadDescription','GetThreadDescription' )
Write-Host "Analizando: $Path"
$out = & dumpbin /imports $Path
$out | Out-File -FilePath imports.txt -Encoding utf8
$dlls = $out | Where-Object { $_ -match '^\s+\S+\.dll\s*$' } | ForEach-Object { $_.Trim() } | Sort-Object -Unique
Write-Host "DLLs importadas:"; $dlls | ForEach-Object { Write-Host "  $_" }
$hits = @()
foreach ($name in $bad) { if ($out -match "\b$name\b") { $hits += $name } }
if ($hits.Count -gt 0) {
  Write-Host "ERROR: el plugin importa funciones que NO existen en Windows 10 1511:" -ForegroundColor Red
  $hits | ForEach-Object { Write-Host "  - $_" -ForegroundColor Red }
  exit 1
}
Write-Host "OK: ninguna importacion posterior a Windows 10 1511." -ForegroundColor Green
