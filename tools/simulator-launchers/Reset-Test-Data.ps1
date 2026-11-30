$ErrorActionPreference = 'Stop'
$launcher = Split-Path -Parent $MyInvocation.MyCommand.Path
$project = (Resolve-Path (Join-Path $launcher '..\..')).Path
$data = 'D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator'
New-Item -ItemType Directory -Force -Path (Join-Path $data 'tmp'),(Join-Path $data 'locks') | Out-Null
$env:TEMP = Join-Path $data 'tmp'
$env:TMP = $env:TEMP
$env:EINK_QEMU_LOCKS = Join-Path $data 'locks'
$qemu = 'D:\fatiha\side\_c-side-migration-20261110\_isolated_nooir_x4_pro_classic_v166\diagnostics\eink-qemu-0.9.2\qemu\bin\eink-qemu.exe'
$seed = Join-Path $launcher 'seed-books'
$now = Get-Date -Format 'yyyyMMdd-HHmmss'
$backup = Join-Path $data "backups\reset-$now"
$pro = Join-Path $data 'virtual-sd\X4Pro-SDL2'
$classic = Join-Path $data 'virtual-sd\X4Classic-SDL2'
$card = Join-Path $data 'virtual-sd\X4Pro-QEMU-SD.img'
$fresh = Join-Path $data "tmp\X4Pro-QEMU-SD-$now.img"
$large = Join-Path $data 'qemu-large-library'
$runningQemu = Get-Process -Name 'eink-qemu','qemu-system-xtensa' -ErrorAction SilentlyContinue
if ($runningQemu) { throw 'Close the eink-qemu desktop window and CLI before resetting simulator data.' }
$runningSdl = & wsl.exe -d Ubuntu -- pgrep -x program 2>$null
if ($LASTEXITCODE -eq 0 -and $runningSdl) { throw 'Close the SDL2 simulator windows before resetting simulator data.' }
if (!(Test-Path $qemu)) { throw "eink-qemu 0.9.2 not found: $qemu" }
New-Item -ItemType Directory -Force -Path $backup,(Split-Path $fresh -Parent),(Split-Path $card -Parent) | Out-Null
foreach ($entry in @(@{Path=$pro; Name='X4Pro-SDL2'}, @{Path=$classic; Name='X4Classic-SDL2'}, @{Path=$large; Name='optional-large-library'})) {
    if (Test-Path $entry.Path) { Move-Item -LiteralPath $entry.Path -Destination (Join-Path $backup $entry.Name) }
    New-Item -ItemType Directory -Force -Path $entry.Path | Out-Null
    if ($entry.Name -in @('X4Pro-SDL2','X4Classic-SDL2')) { Copy-Item -Path (Join-Path $seed '*') -Destination $entry.Path -Force }
}
& $qemu sd new --size 2050 $fresh
if ($LASTEXITCODE -ne 0) { throw "Could not create a new QEMU SD card. Old card remains at $card; temporary image: $fresh" }
$seedFiles = Get-ChildItem $seed -File | Select-Object -ExpandProperty FullName
& $qemu sd put $fresh @seedFiles
if ($LASTEXITCODE -ne 0) { throw "Could not seed the new QEMU card. Old card remains at $card; temporary image: $fresh" }
if (Test-Path $card) { Move-Item -LiteralPath $card -Destination (Join-Path $backup 'X4Pro-QEMU-SD.img') }
Move-Item -LiteralPath $fresh -Destination $card
Write-Host 'Simulator cards reset to the curated fixture set.'
Write-Host "Previous card data and any large-library fixture are preserved in: $backup"
Write-Host 'The separate qemu-personal-books folder is retained and will sync when QEMU starts.'
