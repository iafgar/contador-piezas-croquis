$ErrorActionPreference = 'Stop'
$port = 5173
$prefix = "http://localhost:$port/"
$root = Join-Path $PSScriptRoot 'app'
$serverScript = Join-Path $PSScriptRoot 'server.ps1'
$dataDir = Join-Path $env:LOCALAPPDATA 'PiezasMVP'
$profile = Join-Path $dataDir 'chrome-profile'
$log = Join-Path $dataDir 'server.log'
$err = Join-Path $dataDir 'server.err.log'
New-Item -ItemType Directory -Force $dataDir, $profile | Out-Null

function Show-Message([string]$text, [string]$title = 'Piezas MVP', [string]$icon = 'Error') {
  try {
    Add-Type -AssemblyName System.Windows.Forms
    [System.Windows.Forms.MessageBox]::Show($text, $title, 'OK', $icon) | Out-Null
  } catch { }
}

function Test-App {
  try {
    $r = Invoke-WebRequest -UseBasicParsing -Uri $prefix -Method Head -TimeoutSec 1
    return ($r.StatusCode -eq 200)
  } catch { return $false }
}

function Find-Browser {
  $candidates = @(
    (Join-Path $env:ProgramFiles 'Google\Chrome\Application\chrome.exe'),
    (Join-Path ${env:ProgramFiles(x86)} 'Google\Chrome\Application\chrome.exe'),
    (Join-Path $env:LOCALAPPDATA 'Google\Chrome\Application\chrome.exe'),
    (Join-Path $env:ProgramFiles 'Microsoft\Edge\Application\msedge.exe'),
    (Join-Path ${env:ProgramFiles(x86)} 'Microsoft\Edge\Application\msedge.exe')
  )
  foreach ($c in $candidates) {
    if ($c -and (Test-Path -LiteralPath $c)) { return $c }
  }
  return $null
}

$browserExe = Find-Browser
if (-not $browserExe) {
  Show-Message "No se encontró Chrome ni Edge instalado.`n`nInstala Chrome/Edge o abre manualmente: $prefix"
  exit 1
}

$alreadyRunning = Test-App
$serverProc = $null
if (-not $alreadyRunning) {
  try {
    $serverArgs = @(
      '-NoProfile',
      '-ExecutionPolicy', 'Bypass',
      '-File', ('"{0}"' -f $serverScript),
      '-Root', ('"{0}"' -f $root),
      '-Prefix', $prefix
    )
    $serverProc = Start-Process -FilePath 'powershell.exe' `
      -ArgumentList $serverArgs `
      -WindowStyle Hidden -PassThru `
      -RedirectStandardOutput $log -RedirectStandardError $err
  } catch {
    Show-Message "No se pudo iniciar el servidor local.`n`n$($_.Exception.Message)"
    exit 1
  }

  $ready = $false
  for ($i = 0; $i -lt 40; $i++) {
    Start-Sleep -Milliseconds 250
    if (Test-App) { $ready = $true; break }
    if ($serverProc.HasExited) { break }
  }
  if (-not $ready) {
    $detail = ''
    if (Test-Path $err) { $detail = (Get-Content $err -Tail 12 -ErrorAction SilentlyContinue) -join "`n" }
    if (Test-Path $log) { $detail += "`n" + ((Get-Content $log -Tail 12 -ErrorAction SilentlyContinue) -join "`n") }
    Show-Message "No se pudo arrancar la app en $prefix`n`n$detail`n`nPuede que el puerto esté ocupado por otro programa."
    if ($serverProc -and -not $serverProc.HasExited) { Stop-Process -Id $serverProc.Id -Force -ErrorAction SilentlyContinue }
    exit 1
  }
}

$browserArgs = @(
  "--app=$prefix",
  "--user-data-dir=$profile",
  "--window-size=1500,950",
  "--no-first-run",
  "--no-default-browser-check",
  "--disable-background-networking",
  "--disable-component-update",
  "--disable-sync",
  "--disable-features=Translate,MediaRouter",
  "--disable-session-crashed-bubble"
)

try {
  $browser = Start-Process -FilePath $browserExe -ArgumentList $browserArgs -PassThru

  # If another launcher is already serving the app, don't stop its server.
  if (-not $alreadyRunning) {
    $procName = [IO.Path]::GetFileNameWithoutExtension($browserExe)
    while ($true) {
      Start-Sleep -Seconds 2
      try {
        $still = Get-CimInstance Win32_Process -Filter "Name='$procName.exe'" -ErrorAction SilentlyContinue |
          Where-Object { $_.CommandLine -and $_.CommandLine.Contains($profile) }
        if (-not $still) { break }
      } catch {
        Wait-Process -Id $browser.Id -ErrorAction SilentlyContinue
        break
      }
    }
  }
}
finally {
  if ($serverProc -and -not $serverProc.HasExited) {
    Stop-Process -Id $serverProc.Id -Force -ErrorAction SilentlyContinue
  }
}
