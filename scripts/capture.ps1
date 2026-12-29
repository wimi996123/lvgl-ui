param(
    [string]$Output = '',
    [string]$Project = '',
    [string]$Ui = '',
    [switch]$Demo,
    [ValidateRange(16, 4096)][int]$Width = 800,
    [ValidateRange(16, 4096)][int]$Height = 480,
    [string[]]$Tap = @(),
    [string[]]$Actions = @(),
    [ValidateRange(0, 30000)][int]$SettleMs = 150
)

$ErrorActionPreference = 'Stop'
$skillRoot = Split-Path -Parent $PSScriptRoot
$runtime = Join-Path $skillRoot 'runtime'
$captureRoot = Join-Path $skillRoot 'build'
if (-not $Output) { $Output = Join-Path $captureRoot 'preview.png' }
$outputPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
if ([IO.Path]::GetExtension($outputPath) -ine '.png') { throw 'Output must have a .png extension.' }

function Get-Position([string]$Position) {
    if ($Position -notmatch '^([0-9]{1,4}),([0-9]{1,4})$' -or
        [int]$Matches[1] -ge $Width -or [int]$Matches[2] -ge $Height) {
        throw "Expected a logical x,y position inside ${Width}x${Height}: $Position"
    }
    [pscustomobject]@{ X = [int]$Matches[1]; Y = [int]$Matches[2] }
}

$shotNames = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$steps = @(
    foreach ($position in $Tap) {
        @{ Kind = 'tap'; From = Get-Position $position; Count = 1; Interval = 0; Duration = 100 }
    }
    foreach ($action in $Actions) {
        switch -Regex ($action.Trim()) {
            '^tap\s+(\S+)(?:\s+([0-9]{1,3})\s+([0-9]{1,5}))?$' {
                $count = 1
                $interval = 0
                if ($Matches[2]) { $count = [int]$Matches[2]; $interval = [int]$Matches[3] }
                if ($count -lt 1 -or $count -gt 100 -or $interval -gt 30000) {
                    throw "Tap expects a count of 1..100 and an interval of 0..30000 ms: $action"
                }
                @{ Kind = 'tap'; From = Get-Position $Matches[1]; Count = $count; Interval = $interval; Duration = 100 }
            }
            '^hold\s+(\S+)\s+([0-9]{1,5})$' {
                $duration = [int]$Matches[2]
                if ($duration -lt 100 -or $duration -gt 30000) { throw "Hold expects 100..30000 ms: $action" }
                @{ Kind = 'tap'; From = Get-Position $Matches[1]; Count = 1; Interval = 0; Duration = $duration }
            }
            '^swipe\s+(\S+)\s+(\S+)\s+([0-9]{1,5})$' {
                $duration = [int]$Matches[3]
                if ($duration -lt 100 -or $duration -gt 30000) { throw "Swipe expects 100..30000 ms: $action" }
                $from = Get-Position $Matches[1]
                $to = Get-Position $Matches[2]
                if ($from.X -eq $to.X -and $from.Y -eq $to.Y) { throw "Swipe endpoints must differ: $action" }
                @{ Kind = 'swipe'; From = $from; To = $to; Duration = $duration }
            }
            '^wait\s+([0-9]{1,5})$' {
                $duration = [int]$Matches[1]
                if ($duration -gt 30000) { throw "Wait expects 0..30000 ms: $action" }
                @{ Kind = 'wait'; Duration = $duration }
            }
            '^shot\s+([a-z0-9][a-z0-9_-]{0,39})$' {
                if (-not $shotNames.Add($Matches[1])) { throw "Duplicate screenshot name: $($Matches[1])" }
                @{ Kind = 'shot'; Name = $Matches[1] }
            }
            default { throw "Invalid action: $action. Use tap, hold, swipe, wait or shot." }
        }
    }
)
if (Get-Process VirtualTouchScreen,VirtualTouchScreenCLI -ErrorAction SilentlyContinue) {
    throw 'VirtualTouchScreen is in use. Close its current session before starting a capture.'
}
if (@($Project, $Ui, $Demo.IsPresent).Where({ $_ }).Count -gt 1) {
    throw 'Choose one of -Project, -Ui or -Demo.'
}
if (-not ($Project -or $Ui -or $Demo)) {
    $cwd = (Get-Location).ProviderPath
    if (Test-Path -LiteralPath (Join-Path $cwd 'Core\Lib\LibPort\Lvgl\sources.cmake') -PathType Leaf) {
        $Project = $cwd
    } elseif (Test-Path -LiteralPath (Join-Path $cwd 'Firmware') -PathType Container) {
        $projects = @(Get-ChildItem -LiteralPath (Join-Path $cwd 'Firmware') -Directory | Where-Object {
            Test-Path -LiteralPath (Join-Path $_.FullName 'Core\Lib\LibPort\Lvgl\sources.cmake') -PathType Leaf
        })
        if ($projects.Count -gt 1) { throw 'Multiple compatible firmware projects. Pass -Project explicitly.' }
        if ($projects.Count -eq 1) { $Project = $projects[0].FullName }
    }
}
$firmware = if ($Project) { (Resolve-Path -LiteralPath $Project).Path } else { '' }
$uiRoot = if ($Ui) { (Resolve-Path -LiteralPath $Ui).Path } else { '' }
if ($firmware) {
    foreach ($manifest in @('Core\Lib\LibPort\Lvgl\sources.cmake', 'Core\Ui\sources.cmake')) {
        if (-not (Test-Path -LiteralPath (Join-Path $firmware $manifest) -PathType Leaf)) {
            throw "Missing project source manifest: $manifest"
        }
    }
}
if ($uiRoot -and -not (Test-Path -LiteralPath (Join-Path $uiRoot 'sources.cmake') -PathType Leaf)) {
    throw 'A portable -Ui directory needs a sources.cmake declaring ui_sources.'
}
foreach ($tool in @('cmake', 'ninja', 'gcc', 'g++')) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { throw "Missing build tool on PATH: $tool" }
}
$buildName = 'demo'
if ($firmware -or $uiRoot) {
    $hasher = [Security.Cryptography.SHA256]::Create()
    try {
        $digest = $hasher.ComputeHash([Text.Encoding]::UTF8.GetBytes("$firmware|$uiRoot"))
        $buildName = 'ui-' + [BitConverter]::ToString($digest).Replace('-', '').Substring(0, 16)
    } finally { $hasher.Dispose() }
}
$build = Join-Path $captureRoot $buildName
$screenRoot = if ($env:VSCREEN_ROOT) { (Resolve-Path -LiteralPath $env:VSCREEN_ROOT).Path } else { '' }
& cmake -S $runtime -B $build -G Ninja -DVTS_PORTABLE=OFF "-DVSCREEN_ROOT=$screenRoot" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ "-DFIRMWARE_ROOT=$firmware" "-DUI_ROOT=$uiRoot"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& cmake --build $build --target vscreen_cli ui_preview
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$cli = Join-Path $build 'bin\VirtualTouchScreenCLI.exe'

$runDir = (New-Item -ItemType Directory (Join-Path $captureRoot ('capture-' + [guid]::NewGuid()))).FullName
$statsPath = Join-Path $runDir 'status.json'

function Start-CaptureProcess([string]$File, [string]$Arguments, [switch]$HostInput) {
    $config = [Diagnostics.ProcessStartInfo]::new()
    $config.FileName = $File
    $config.WorkingDirectory = Split-Path -Parent $File
    $config.Arguments = $Arguments
    $config.UseShellExecute = $false
    $config.CreateNoWindow = $true
    $config.RedirectStandardInput = $HostInput.IsPresent
    $config.RedirectStandardOutput = $true
    $config.RedirectStandardError = $true
    $config.StandardOutputEncoding = [Text.Encoding]::UTF8
    $config.EnvironmentVariables['VSCREEN_DATA_DIR'] = $runDir
    $config.EnvironmentVariables['VSCREEN_LOG_PATH'] = Join-Path $runDir 'sdk.log'
    $process = [Diagnostics.Process]::Start($config)
    return @{ Process = $process; Output = $process.StandardOutput.ReadToEndAsync();
              Errors = $process.StandardError.ReadToEndAsync() }
}

function Wait-CaptureStatus([scriptblock]$Ready, [string]$Failure) {
    $timer = [Diagnostics.Stopwatch]::StartNew()
    while ($timer.Elapsed.TotalSeconds -lt 15) {
        if ($display.Process.HasExited -or $preview.Process.HasExited) {
            throw "Capture process exited early. Logs: $runDir"
        }
        try { $sample = Get-Content -LiteralPath $statsPath -Raw -ErrorAction Stop | ConvertFrom-Json }
        catch { Start-Sleep -Milliseconds 100; continue }
        if (& $Ready $sample) { return $sample }
        Start-Sleep -Milliseconds 100
    }
    throw "$Failure. Logs: $runDir"
}

function Send-DisplayCommand([string]$Command) {
    $pipe = $display.Process.StandardInput.BaseStream
    $bytes = [Text.Encoding]::UTF8.GetBytes($Command + "`n")
    $pipe.Write($bytes, 0, $bytes.Length)
    $pipe.Flush()
}

function Save-Frame([string]$BmpName, [string]$PngPath) {
    if ($SettleMs) { Start-Sleep -Milliseconds $SettleMs }
    $bmpPath = Join-Path $runDir $BmpName
    Send-DisplayCommand "screenshot $bmpPath"
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $frame = $null
    while ($timer.Elapsed.TotalSeconds -lt 8) {
        if ($display.Process.HasExited -or $preview.Process.HasExited) {
            throw "Capture process exited before the screenshot. Logs: $runDir"
        }
        try { $frame = [IO.File]::OpenRead($bmpPath); break }
        catch [IO.IOException] { Start-Sleep -Milliseconds 50 }
    }
    if (-not $frame) { throw "VirtualTouchScreen did not produce a frame capture. Logs: $runDir" }
    try {
        $image = [System.Drawing.Bitmap]::new($frame)
        try {
            if ($image.Width -ne $Width -or $image.Height -ne $Height) { throw 'Unexpected screenshot resolution.' }
            New-Item -ItemType Directory -Force (Split-Path -Parent $PngPath) | Out-Null
            $image.Save($PngPath, [System.Drawing.Imaging.ImageFormat]::Png)
        } finally { $image.Dispose() }
    } finally { $frame.Dispose() }
    Write-Output $PngPath
}

function Send-Touch([hashtable]$Step) {
    $from = $Step.From
    $end = $from
    $events = 0
    if ($Step.Kind -eq 'tap') {
        for ($tapIndex = 0; $tapIndex -lt $Step.Count; $tapIndex++) {
            if ($tapIndex -gt 0 -and $Step.Interval -gt 0) { Start-Sleep -Milliseconds $Step.Interval }
            Send-DisplayCommand "touch down $($from.X) $($from.Y)"
            Start-Sleep -Milliseconds $Step.Duration
            Send-DisplayCommand "touch up $($from.X) $($from.Y)"
        }
        $events = 2 * $Step.Count
    } else {
        $end = $Step.To
        $segments = [int][Math]::Floor($Step.Duration / 30)
        $clock = [Diagnostics.Stopwatch]::StartNew()
        Send-DisplayCommand "touch down $($from.X) $($from.Y)"
        for ($segment = 1; $segment -lt $segments; $segment++) {
            $offset = $segment / ($segments - 1)
            $x = [int][Math]::Round($from.X + ($end.X - $from.X) * $offset)
            $y = [int][Math]::Round($from.Y + ($end.Y - $from.Y) * $offset)
            $delay = [int][Math]::Round($Step.Duration * $segment / $segments - $clock.Elapsed.TotalMilliseconds)
            if ($delay -gt 0) { Start-Sleep -Milliseconds $delay }
            Send-DisplayCommand "touch move $x $y"
        }
        $delay = $Step.Duration - $clock.ElapsedMilliseconds
        if ($delay -gt 0) { Start-Sleep -Milliseconds $delay }
        Send-DisplayCommand "touch up $($end.X) $($end.Y)"
        $events = $segments + 1
    }
    $sequence = $status.touch.sequence + $events
    Wait-CaptureStatus {
        param($sample)
        $sample.touch.sequence -ge $sequence -and $sample.touch.event -eq 3 -and
            -not $sample.touch.pressed -and $sample.touch.x -eq $end.X -and $sample.touch.y -eq $end.Y
    } "Touch did not finish at $($end.X),$($end.Y)"
}

$display = $null
$preview = $null
try {
    $display = Start-CaptureProcess $cli "--width=$Width --height=$Height --format=rgb565 --scale=fit --no-status-bar --allow-warp --create --stats-json=`"$statsPath`"" -HostInput
    $preview = Start-CaptureProcess (Join-Path $build 'bin\ui_preview.exe') ''
    $status = Wait-CaptureStatus {
        param($sample)
        $sample.connected -and $sample.client_pid -eq $preview.Process.Id -and
            $sample.screen.width -eq $Width -and $sample.screen.height -eq $Height -and
            $sample.stats.write_bytes -ge (2 * $Width * $Height) -and $sample.stats.present_count -gt 0
    } 'No complete RGB565 frame arrived'
    Add-Type -AssemblyName System.Drawing
    foreach ($step in $steps) {
        switch ($step.Kind) {
            'wait' { Start-Sleep -Milliseconds $step.Duration }
            'shot' {
                $stem = [IO.Path]::GetFileNameWithoutExtension($outputPath)
                $shotPath = Join-Path (Split-Path -Parent $outputPath) "$stem-$($step.Name).png"
                Save-Frame "shot-$($step.Name).bmp" $shotPath
            }
            default { $status = Send-Touch $step }
        }
    }
    Save-Frame 'frame.bmp' $outputPath
    Send-DisplayCommand 'quit'
    $display.Process.StandardInput.Close()
    if (-not $display.Process.WaitForExit(8000) -or $display.Process.ExitCode -ne 0) {
        throw "VirtualTouchScreen did not exit cleanly. Logs: $runDir"
    }
} finally {
    foreach ($child in @($preview, $display)) {
        if ($child) {
            if (-not $child.Process.HasExited) {
                try { $child.Process.Kill() } catch [InvalidOperationException] {}
                $null = $child.Process.WaitForExit(2000)
            }
            $log = Join-Path $runDir ($child.Process.StartInfo.FileName | Split-Path -Leaf)
            if ($child.Output.IsCompleted -and $child.Errors.IsCompleted) {
                [IO.File]::WriteAllText("$log.log", $child.Output.Result + $child.Errors.Result)
            }
            $child.Process.Dispose()
        }
    }
}
