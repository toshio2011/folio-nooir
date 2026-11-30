$ErrorActionPreference = 'Stop'
$data = 'D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator'
$fixture = 'D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\evidence\full-ux-validation-20261127\fixtures\Library400'
$qemu = 'D:\fatiha\side\_c-side-migration-20261110\_isolated_nooir_x4_pro_classic_v166\diagnostics\eink-qemu-0.9.2\qemu\bin\eink-qemu.exe'
$qemuCard = Join-Path $data 'virtual-sd\X4Pro-QEMU-SD.img'
New-Item -ItemType Directory -Force -Path (Join-Path $data 'tmp'),(Join-Path $data 'locks') | Out-Null
$env:TEMP = Join-Path $data 'tmp'
$env:TMP = $env:TEMP
$env:EINK_QEMU_LOCKS = Join-Path $data 'locks'
$targets = @(
    (Join-Path $data 'virtual-sd\X4Pro-SDL2\Library')
    (Join-Path $data 'virtual-sd\X4Classic-SDL2\Library')
)
if (!(Test-Path $fixture)) { throw "The preserved 400-book fixture is missing: $fixture" }
if (!(Test-Path $qemuCard)) { throw "The Pro QEMU virtual SD is missing: $qemuCard" }
if (!(Test-Path $qemu)) { throw "eink-qemu 0.9.2 is missing: $qemu" }
if (Get-Process -Name 'eink-qemu','qemu-system-xtensa' -ErrorAction SilentlyContinue) { throw 'Close the X4 Pro QEMU control window before installing the large fixture.' }
$runningSdl = & wsl.exe -d Ubuntu -- pgrep -x program 2>$null
if ($LASTEXITCODE -eq 0 -and $runningSdl) { throw 'Close the SDL2 simulator windows before installing the large fixture.' }
$files = Get-ChildItem $fixture -File -Filter '*.epub'
if ($files.Count -ne 400) { throw "Expected 400 EPUB files in the preserved fixture, found $($files.Count)." }
foreach ($target in $targets) {
    New-Item -ItemType Directory -Force -Path $target | Out-Null
    Copy-Item -Path (Join-Path $fixture '*') -Destination $target -Force
}
& $qemu sd put --to /Library $qemuCard $fixture
if ($LASTEXITCODE -ne 0) { throw 'Could not add the large fixture to the Pro QEMU virtual SD.' }
Write-Host 'Added the 400-book EPUB fixture to both SDL2 card folders and the Pro QEMU FAT32 image.'
Write-Host 'QEMU keeps the library on-card; normal launches do not copy it again.'
