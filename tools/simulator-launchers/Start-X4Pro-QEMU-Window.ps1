$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$script:Data = 'D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator'
$script:QemuBin = 'D:\fatiha\side\_c-side-migration-20261110\_isolated_nooir_x4_pro_classic_v166\diagnostics\eink-qemu-0.9.2\qemu\bin'
$script:Qemu = Join-Path $script:QemuBin 'eink-qemu.exe'
$script:Flash = 'D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\reference-artifacts\nooir-de19-x4pro\FolioNooir_1.6.7-X4Pro-SDK-de19-QEMU-ONLY-NOT-FOR-PHYSICAL-FLASH-16MiB.bin'
$script:Elf = 'D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\reference-artifacts\nooir-de19-x4pro\firmware.elf'
$script:Card = Join-Path $script:Data 'virtual-sd\X4Pro-QEMU-SD.img'
$script:Personal = Join-Path $script:Data 'qemu-personal-books'
$script:Captures = 'D:\fatiha\side\_worktrees\nooir-hardware-foundation-feasibility-20261127\tools\simulator-launchers\captures'
$script:LaunchStamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$script:RunDir = Join-Path $script:Data ('qemu-runs\interactive-' + $script:LaunchStamp)
$script:StartStdout = Join-Path $script:Data ('logs\qemu-start-' + $script:LaunchStamp + '.stdout.log')
$script:StartStderr = Join-Path $script:Data ('logs\qemu-start-' + $script:LaunchStamp + '.stderr.log')
$script:StartProcess = $null
$script:SessionStarted = $false
$script:StopRequested = $false
$script:ShotNumber = 0
$script:ScreenSize = @{Width=800; Height=480}
$script:MouseStart = $null

foreach ($file in @($script:Qemu,$script:Flash,$script:Elf,$script:Card)) {
    if (!(Test-Path $file)) { [System.Windows.Forms.MessageBox]::Show("Required file is missing:`r`n$file", 'Folio Nooir X4 Pro QEMU', 'OK', 'Error') | Out-Null; exit 2 }
}
New-Item -ItemType Directory -Force -Path $script:Data,(Join-Path $script:Data 'tmp'),(Join-Path $script:Data 'locks'),(Join-Path $script:Data 'logs'),$script:Captures,$script:Personal | Out-Null
$env:TEMP = Join-Path $script:Data 'tmp'
$env:TMP = $env:TEMP
$env:EINK_QEMU_LOCKS = Join-Path $script:Data 'locks'

$form = New-Object System.Windows.Forms.Form
$form.Text = 'Folio Nooir 1.6.7 · X4 Pro · eink-qemu 0.9.2'
$form.StartPosition = 'CenterScreen'
$form.Size = New-Object System.Drawing.Size(1150, 900)
$form.MinimumSize = New-Object System.Drawing.Size(900, 680)
$form.KeyPreview = $true

$root = New-Object System.Windows.Forms.TableLayoutPanel
$root.Dock = 'Fill'
$root.ColumnCount = 2
$root.RowCount = 2
$root.ColumnStyles.Add((New-Object System.Windows.Forms.ColumnStyle([System.Windows.Forms.SizeType]::Percent, 68)))
$root.ColumnStyles.Add((New-Object System.Windows.Forms.ColumnStyle([System.Windows.Forms.SizeType]::Percent, 32)))
$root.RowStyles.Add((New-Object System.Windows.Forms.RowStyle([System.Windows.Forms.SizeType]::Percent, 94)))
$root.RowStyles.Add((New-Object System.Windows.Forms.RowStyle([System.Windows.Forms.SizeType]::Percent, 6)))
$form.Controls.Add($root)

$screenPanel = New-Object System.Windows.Forms.Panel
$screenPanel.Dock = 'Fill'
$screenPanel.Padding = New-Object System.Windows.Forms.Padding(12)
$screenPanel.BackColor = [System.Drawing.Color]::FromArgb(48,48,48)
$picture = New-Object System.Windows.Forms.PictureBox
$picture.Dock = 'Fill'
$picture.SizeMode = 'Zoom'
$picture.BackColor = [System.Drawing.Color]::FromArgb(235,235,235)
$picture.BorderStyle = 'FixedSingle'
$screenPanel.Controls.Add($picture)
$root.Controls.Add($screenPanel,0,0)

$controls = New-Object System.Windows.Forms.FlowLayoutPanel
$controls.Dock = 'Fill'
$controls.FlowDirection = 'TopDown'
$controls.WrapContents = $false
$controls.AutoScroll = $true
$controls.Padding = New-Object System.Windows.Forms.Padding(10)
$root.Controls.Add($controls,1,0)

$heading = New-Object System.Windows.Forms.Label
$heading.Text = 'X4 Pro · ESP32-S3 · experimental firmware 1.6.7'
$heading.AutoSize = $true
$heading.Font = New-Object System.Drawing.Font('Segoe UI',12,[System.Drawing.FontStyle]::Bold)
$controls.Controls.Add($heading)
$subheading = New-Object System.Windows.Forms.Label
$subheading.Text = 'Native eink-qemu 0.9.2 · uc8279-68 · virtual SD'
$subheading.AutoSize = $true
$subheading.Margin = New-Object System.Windows.Forms.Padding(3,0,3,12)
$controls.Controls.Add($subheading)

$status = New-Object System.Windows.Forms.Label
$status.Text = 'Starting X4 Pro. The established virtual Power-hold boot workaround is active.'
$status.AutoSize = $true
$status.MaximumSize = New-Object System.Drawing.Size(320,0)
$status.Margin = New-Object System.Windows.Forms.Padding(3,4,3,14)
$controls.Controls.Add($status)

function Set-Status([string]$Text) { $status.Text = $Text; $status.Refresh() }
function Load-Frame([string]$Path) {
    if (!(Test-Path $Path)) { return }
    $bytes = [System.IO.File]::ReadAllBytes($Path)
    $stream = New-Object System.IO.MemoryStream(,$bytes)
    $loaded = [System.Drawing.Image]::FromStream($stream)
    $copy = [System.Drawing.Bitmap]$loaded.Clone()
    $script:ScreenSize = @{Width=$copy.Width; Height=$copy.Height}
    if ($picture.Image) { $picture.Image.Dispose() }
    $picture.Image = $copy
    $loaded.Dispose()
    $stream.Dispose()
}
function Invoke-QemuSteps([string[]]$Steps, [string]$Name) {
    if (!$script:SessionStarted) { Set-Status 'The Pro firmware is still booting or did not start.'; return $null }
    $qemuArgs = @('do','--session',$script:RunDir) + $Steps
    $output = & $script:Qemu @qemuArgs 2>&1
    if ($LASTEXITCODE -ne 0) {
        Set-Status ("QEMU action failed. Details are in " + (Join-Path $script:RunDir 'run.jsonl'))
        return $null
    }
    $path = Join-Path $script:RunDir ("shots\$Name.png")
    if (Test-Path $path) { Load-Frame $path }
    return $path
}
function Next-ShotName([string]$Prefix='screen') {
    $script:ShotNumber++
    return ('{0}{1:D4}' -f $Prefix,$script:ShotNumber)
}
function Invoke-DeviceKey([string]$Key, [int]$Hold=0) {
    $name = Next-ShotName
    $press = if ($Hold -gt 0) { "press:$Key`:$Hold" } else { "press:$Key" }
    $null = Invoke-QemuSteps @($press,"shot:$name") $name
}
function Capture-CurrentScreen {
    $name = Next-ShotName 'manual'
    $path = Invoke-QemuSteps @("shot:$name") $name
    if ($path -and (Test-Path $path)) {
        $destination = Join-Path $script:Captures ('X4Pro-QEMU-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff') + '-s' + $script:ShotNumber + '.png')
        Copy-Item -LiteralPath $path -Destination $destination
        Set-Status "Screenshot saved on D: $destination"
    }
}
function Map-Point($Point) {
    if (!$picture.Image) { return @{X=0;Y=0} }
    $scale = [Math]::Min($picture.ClientSize.Width / [double]$script:ScreenSize.Width, $picture.ClientSize.Height / [double]$script:ScreenSize.Height)
    $drawW = $script:ScreenSize.Width * $scale
    $drawH = $script:ScreenSize.Height * $scale
    $offsetX = ($picture.ClientSize.Width - $drawW) / 2
    $offsetY = ($picture.ClientSize.Height - $drawH) / 2
    $x = [int][Math]::Round(($Point.X - $offsetX) / $scale)
    $y = [int][Math]::Round(($Point.Y - $offsetY) / $scale)
    return @{X=[Math]::Max(0,[Math]::Min($script:ScreenSize.Width-1,$x));Y=[Math]::Max(0,[Math]::Min($script:ScreenSize.Height-1,$y))}
}

$buttonPanel = New-Object System.Windows.Forms.FlowLayoutPanel
$buttonPanel.FlowDirection = 'LeftToRight'
$buttonPanel.WrapContents = $true
$buttonPanel.AutoSize = $true
$buttonPanel.MaximumSize = New-Object System.Drawing.Size(330,0)
$controls.Controls.Add($buttonPanel)
function Add-ControlButton([string]$Text,[scriptblock]$Action) {
    $button = New-Object System.Windows.Forms.Button
    $button.Text = $Text
    $button.Size = New-Object System.Drawing.Size(145,42)
    $button.Margin = New-Object System.Windows.Forms.Padding(4)
    $button.Add_Click($Action)
    $buttonPanel.Controls.Add($button)
}
Add-ControlButton '↑ Up' { Invoke-DeviceKey 'up' }
Add-ControlButton '↓ Down' { Invoke-DeviceKey 'down' }
Add-ControlButton 'Home' { Invoke-DeviceKey 'home' }
Add-ControlButton 'Power' { Invoke-DeviceKey 'power' }
Add-ControlButton 'Long Power' { Invoke-DeviceKey 'power' 600 }
Add-ControlButton 'Refresh display' { $name=Next-ShotName; $null=Invoke-QemuSteps @("shot:$name") $name }
Add-ControlButton 'Save screenshot to D:' { Capture-CurrentScreen }
Add-ControlButton 'Open session files' { Start-Process explorer.exe -ArgumentList $script:RunDir }
Add-ControlButton 'Stop emulator' {
    if ($script:SessionStarted) {
        & $script:Qemu stop --session $script:RunDir 2>&1 | Out-Null
        $script:SessionStarted = $false
        $script:StopRequested = $true
        Set-Status 'QEMU stopped cleanly. The virtual SD and session logs remain on D:.'
        $form.Close()
    } else {
        Set-Status 'QEMU is still preparing its session. Wait a moment, then stop it.'
    }
}

$help = New-Object System.Windows.Forms.Label
$help.Text = "Keys: ↑ / ↓, Home or H, P. Use touch on the screen or drag to swipe. Tap controls in the book UI with the mouse. Refresh waits for QEMU's e-ink frame to settle."
$help.AutoSize = $true
$help.MaximumSize = New-Object System.Drawing.Size(320,0)
$help.Margin = New-Object System.Windows.Forms.Padding(4,12,4,8)
$controls.Controls.Add($help)

$footer = New-Object System.Windows.Forms.Label
$footer.Dock = 'Fill'
$footer.TextAlign = 'MiddleLeft'
$footer.Padding = New-Object System.Windows.Forms.Padding(10,0,0,0)
$footer.Text = 'Emulator only · 50,000 ms virtual Power hold · NOT FOR PHYSICAL FLASHING'
$root.Controls.Add($footer,0,1)
$root.SetColumnSpan($footer,2)

$picture.Add_MouseDown({ param($sender,$e) $script:MouseStart = Map-Point $e.Location })
$picture.Add_MouseUp({ param($sender,$e)
    if (!$script:MouseStart) { return }
    $end = Map-Point $e.Location
    $start = $script:MouseStart
    $script:MouseStart = $null
    if ([Math]::Abs($end.X-$start.X) -gt 28 -or [Math]::Abs($end.Y-$start.Y) -gt 28) {
        $name = Next-ShotName
        $null = Invoke-QemuSteps @("swipe:$($start.X),$($start.Y),$($end.X),$($end.Y):300","shot:$name") $name
    } else {
        $name = Next-ShotName
        $null = Invoke-QemuSteps @("touch:$($end.X),$($end.Y)","shot:$name") $name
    }
})
$form.Add_KeyDown({ param($sender,$e)
    switch ($e.KeyCode) {
        'Up' { Invoke-DeviceKey 'up'; $e.Handled=$true }
        'Down' { Invoke-DeviceKey 'down'; $e.Handled=$true }
        'Home' { Invoke-DeviceKey 'home'; $e.Handled=$true }
        'H' { Invoke-DeviceKey 'home'; $e.Handled=$true }
        'P' { Invoke-DeviceKey 'power'; $e.Handled=$true }
    }
})
$form.Add_FormClosing({ param($sender,$e)
    if ($script:SessionStarted -and !$script:StopRequested) {
        $answer = [System.Windows.Forms.MessageBox]::Show('Stop the QEMU session and keep its virtual SD/logs?','Folio Nooir X4 Pro','YesNo','Question')
        if ($answer -ne [System.Windows.Forms.DialogResult]::Yes) { $e.Cancel = $true; return }
        & $script:Qemu stop --session $script:RunDir 2>&1 | Out-Null
        $script:SessionStarted = $false
        $script:StopRequested = $true
    } elseif ($script:StartProcess -and !$script:StartProcess.HasExited -and !$script:StopRequested) {
        Set-Status 'QEMU is still preparing its session. Wait for the boot screen before closing.'
        $e.Cancel = $true
    }
})
$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 500
$timer.Add_Tick({
    $sessionInfo = Join-Path $script:RunDir 'session.json'
    if (!$script:SessionStarted -and (Test-Path $sessionInfo)) {
        $script:SessionStarted = $true
    }
    if ($script:StartProcess -and $script:StartProcess.HasExited -and !$script:SessionStarted) {
        $timer.Stop()
        $err = if (Test-Path $script:StartStderr) { Get-Content $script:StartStderr -Raw } else { '' }
        Set-Status ("QEMU failed before creating a session. Review " + $script:RunDir + " " + $err)
        return
    }
    if ($script:SessionStarted) {
        $bootLogPath = Join-Path $script:RunDir 'log.txt'
        if (Test-Path $bootLogPath) {
            $bootLog = Get-Content -LiteralPath $bootLogPath -Raw -ErrorAction SilentlyContinue
            $homeIndex = $bootLog.LastIndexOf('[ACT] Entering activity: RecentBooks')
            $refreshIndex = if ($homeIndex -ge 0) { $bootLog.IndexOf('Wait complete:', $homeIndex) } else { -1 }
            if ($homeIndex -ge 0 -and $refreshIndex -gt $homeIndex) {
                $timer.Stop()
                Set-Status 'X4 Pro Home is live. Use keyboard, buttons or touch the display.'
                $name = Next-ShotName
                $steps = @(('shot:' + $name))
                $null = Invoke-QemuSteps -Steps $steps -Name $name
            }
        }
    }
})
$form.Add_Shown({
    Set-Status 'Booting the experimental 1.6.7 X4 Pro firmware; the validated 50-second virtual Power hold is active.'
    $arguments = @('start',$script:Flash,'--machine','x4pro','--panel','uc8279-68','--qemu',$script:QemuBin,'--power-hold','50000','--sd',$script:Card,'--sd-in-place','--put',($script:Personal + '=/'),'--elf',$script:Elf,'--sleep','on','--qemu-arg=-icount','--qemu-arg=sleep=off','--hold-timeout','28800','--no-frames','--out',$script:RunDir,'wait:51')
    $script:StartProcess = Start-Process -FilePath $script:Qemu -ArgumentList $arguments -WorkingDirectory $script:QemuBin -RedirectStandardOutput $script:StartStdout -RedirectStandardError $script:StartStderr -PassThru
    $timer.Start()
})
[System.Windows.Forms.Application]::Run($form)
