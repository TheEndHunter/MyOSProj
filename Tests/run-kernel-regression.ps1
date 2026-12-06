[CmdletBinding()]
param(
    [string]$QemuPath = 'qemu-system-x86_64',
    [string]$ImageDirectory,
    [string]$OvmfDirectory,
    [string]$ResultsDirectory,
    [ValidateRange(1, 3600)]
    [int]$TimeoutSeconds = 180,
    [ValidateSet('max', 'qemu64')]
    [string[]]$CpuModels = @('max', 'qemu64'),
    [string]$ExpectedFatalPattern,
    [switch]$SelfTest
)

$ErrorActionPreference = 'Stop'

function Read-SerialText {
    param([Parameter(Mandatory)][string]$Path)

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return ''
    }

    $stream = [System.IO.File]::Open(
        $Path,
        [System.IO.FileMode]::Open,
        [System.IO.FileAccess]::Read,
        [System.IO.FileShare]::ReadWrite)
    try {
        $reader = [System.IO.StreamReader]::new($stream)
        try {
            return $reader.ReadToEnd()
        }
        finally {
            $reader.Dispose()
        }
    }
    finally {
        $stream.Dispose()
    }
}

function Get-KTestReport {
    param(
        [Parameter(Mandatory)][AllowEmptyString()][string]$Text,
        [System.Text.RegularExpressions.Regex]$ExpectedFatalRegex
    )

    $statusMatches = [regex]::Matches($Text, '(?m)^\[KTEST\].*:\s*(PASS|FAIL|SKIP)(?=\s|$)')
    $passCount = 0
    $skipCount = 0
    $failCount = 0
    foreach ($match in $statusMatches) {
        if ($match.Value -match '^\[KTEST\] x64 kernel diagnostic suite: PASS\s*$') {
            continue
        }
        switch ($match.Groups[1].Value) {
            'PASS' { $passCount++ }
            'SKIP' { $skipCount++ }
            'FAIL' { $failCount++ }
        }
    }

    $skipLines = @([regex]::Matches($Text, '(?m)^\[KTEST\].*:\s*.*\bSKIP\b.*$') | ForEach-Object Value)
    $unsupportedSkipLines = @($skipLines | Where-Object { $_ -match '(?i)\b(AVX|YMM|XSAVE|TSC)\b' })
    $failureLines = @([regex]::Matches($Text, '(?m)^\[KTEST\].*:\s*.*\bFAIL\b.*$') | ForEach-Object Value)
    $suiteMarker = [regex]::IsMatch($Text, '(?m)^\[KTEST\] x64 kernel diagnostic suite: PASS\s*$')
    $expectedFatalObserved = $null -ne $ExpectedFatalRegex -and $ExpectedFatalRegex.IsMatch($Text)

    if ($null -ne $ExpectedFatalRegex) {
        $success = $expectedFatalObserved -and $failCount -eq 0
        $mode = 'ExpectedFatal'
        $message = if ($success) { 'Expected fatal diagnostic observed.' } else { 'Expected fatal diagnostic was not observed, or a KTEST failure occurred.' }
    }
    else {
        $success = $suiteMarker -and $failCount -eq 0
        $mode = 'Baseline'
        $message = if ($success) { 'Overall kernel diagnostic suite passed.' } elseif ($failCount -gt 0) { 'One or more KTEST cases failed.' } else { 'Overall kernel diagnostic completion marker is missing.' }
    }

    [pscustomobject]@{
        Success = $success
        Mode = $mode
        Message = $message
        PassCount = $passCount
        SkipCount = $skipCount
        UnsupportedSkipCount = $unsupportedSkipLines.Count
        OtherSkipCount = $skipCount - $unsupportedSkipLines.Count
        FailCount = $failCount
        SuiteMarker = $suiteMarker
        ExpectedFatalObserved = $expectedFatalObserved
        SkipLines = $skipLines
        FailureLines = $failureLines
    }
}

function Wait-QemuOutput {
    param(
        [Parameter(Mandatory)][System.Diagnostics.Process]$Process,
        [Parameter(Mandatory)][string]$SerialPath,
        [Parameter(Mandatory)][int]$Timeout,
        [System.Text.RegularExpressions.Regex]$ExpectedFatalRegex
    )

    $deadline = [DateTime]::UtcNow.AddSeconds($Timeout)
    while ([DateTime]::UtcNow -lt $deadline) {
        $text = Read-SerialText -Path $SerialPath
        if ($null -ne $ExpectedFatalRegex -and $ExpectedFatalRegex.IsMatch($text)) {
            return [pscustomobject]@{ Reason = 'ExpectedFatal'; Text = $text }
        }
        if ($null -eq $ExpectedFatalRegex -and [regex]::IsMatch($text, '(?m)^\[KTEST\] x64 kernel diagnostic suite: PASS\s*$')) {
            return [pscustomobject]@{ Reason = 'SuiteComplete'; Text = $text }
        }
        if ($null -eq $ExpectedFatalRegex -and [regex]::IsMatch($text, '(?m)^\[KTEST\].*:\s*.*\bFAIL\b')) {
            return [pscustomobject]@{ Reason = 'KTestFailure'; Text = $text }
        }
        if ($Process.HasExited) {
            return [pscustomobject]@{ Reason = 'ProcessExited'; Text = $text }
        }

        Start-Sleep -Milliseconds 200
    }

    [pscustomobject]@{ Reason = 'Timeout'; Text = Read-SerialText -Path $SerialPath }
}

function Stop-OwnedProcess {
    param([Parameter(Mandatory)][System.Diagnostics.Process]$Process)

    if (-not $Process.HasExited) {
        Stop-Process -Id $Process.Id -Force -ErrorAction SilentlyContinue
        $Process.WaitForExit()
    }
}

function Assert-Condition {
    param(
        [Parameter(Mandatory)][bool]$Condition,
        [Parameter(Mandatory)][string]$Message
    )

    if (-not $Condition) {
        throw $Message
    }
}

function Invoke-SelfTest {
    $validSkipLog = @'
[KTEST] synthetic diagnostic: PASS
[KTEST] AVX YMM state: SKIP (unsupported CPU)
[KTEST] invariant TSC: SKIP (reliable HPET source)
[KTEST] x64 kernel diagnostic suite: PASS
'@
    $validReport = Get-KTestReport -Text $validSkipLog
    Assert-Condition $validReport.Success 'A complete suite with supported-feature skips should pass.'
    Assert-Condition ($validReport.PassCount -eq 1 -and $validReport.SkipCount -eq 2) 'SKIP lines must not be counted as PASS.'
    Assert-Condition ($validReport.UnsupportedSkipCount -eq 2 -and $validReport.OtherSkipCount -eq 0) 'AVX/TSC skips must be identified separately.'

    $failedReport = Get-KTestReport -Text "[KTEST] synthetic diagnostic: FAIL`n[KTEST] x64 kernel diagnostic suite: PASS`n"
    Assert-Condition (-not $failedReport.Success -and $failedReport.FailCount -eq 1) 'A synthetic KTEST FAIL must fail the harness.'

    $missingMarkerReport = Get-KTestReport -Text "[KTEST] synthetic diagnostic: PASS`n"
    Assert-Condition (-not $missingMarkerReport.Success -and -not $missingMarkerReport.SuiteMarker) 'A missing overall marker must fail the harness.'

    $fatalRegex = [regex]::new('EXPECTED_FATAL_DIAGNOSTIC')
    $fatalReport = Get-KTestReport -Text '[FATAL] EXPECTED_FATAL_DIAGNOSTIC' -ExpectedFatalRegex $fatalRegex
    Assert-Condition ($fatalReport.Success -and $fatalReport.Mode -eq 'ExpectedFatal') 'Expected-fatal diagnostics must use their separate success condition.'

    $powershellPath = (Get-Process -Id $PID).Path
    $startInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $startInfo.FileName = $powershellPath
    $startInfo.Arguments = '-NoProfile -NonInteractive -Command "Start-Sleep -Seconds 10"'
    $startInfo.UseShellExecute = $false
    $startInfo.CreateNoWindow = $true
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true
    $probe = [System.Diagnostics.Process]::new()
    $probe.StartInfo = $startInfo
    $probeLog = Join-Path ([System.IO.Path]::GetTempPath()) ("MyOS-KTest-timeout-{0}.log" -f [guid]::NewGuid().ToString('N'))
    try {
        Assert-Condition $probe.Start() 'Could not start the synthetic timeout process.'
        $stdoutTask = $probe.StandardOutput.ReadToEndAsync()
        $stderrTask = $probe.StandardError.ReadToEndAsync()
        $timeoutResult = Wait-QemuOutput -Process $probe -SerialPath $probeLog -Timeout 1
        Assert-Condition ($timeoutResult.Reason -eq 'Timeout') 'A silent process must be classified as a timeout.'
        $timeoutReport = Get-KTestReport -Text $timeoutResult.Text
        Assert-Condition (-not $timeoutReport.Success) 'A timed-out run must fail the harness.'
    }
    finally {
        Stop-OwnedProcess -Process $probe
        if ($null -ne $stdoutTask) { [void]$stdoutTask.GetAwaiter().GetResult() }
        if ($null -ne $stderrTask) { [void]$stderrTask.GetAwaiter().GetResult() }
        Remove-Item -LiteralPath $probeLog -Force -ErrorAction SilentlyContinue
        $probe.Dispose()
    }

    Write-Output 'B02 harness self-tests passed: FAIL, missing marker, timeout, feature SKIP classification, and expected-fatal mode.'
}

if ($SelfTest) {
    Invoke-SelfTest
    exit 0
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ([string]::IsNullOrWhiteSpace($ImageDirectory)) {
    $ImageDirectory = Join-Path $repoRoot 'bin\x64\Debug'
}
if ([string]::IsNullOrWhiteSpace($OvmfDirectory)) {
    $OvmfDirectory = Join-Path $repoRoot 'Tools\x64\QemuRunner\OVMF_BIN\Latest\x64\debug'
}
if ([string]::IsNullOrWhiteSpace($ResultsDirectory)) {
    $ResultsDirectory = Join-Path $env:LOCALAPPDATA 'MyOSProj\KernelRegression'
}

$ImageDirectory = (Resolve-Path -LiteralPath $ImageDirectory).Path
$OvmfDirectory = (Resolve-Path -LiteralPath $OvmfDirectory).Path
if (-not (Test-Path -LiteralPath $ResultsDirectory -PathType Container)) {
    New-Item -ItemType Directory -Path $ResultsDirectory -Force | Out-Null
}
$ResultsDirectory = (Resolve-Path -LiteralPath $ResultsDirectory).Path

foreach ($volume in @('EFI', 'LIBS', 'SYS')) {
    if (-not (Test-Path -LiteralPath (Join-Path $ImageDirectory $volume) -PathType Container)) {
        throw "Required boot volume directory is missing: $(Join-Path $ImageDirectory $volume)"
    }
}
$ovmfCode = Join-Path $OvmfDirectory 'OVMF_CODE.fd'
$ovmfVars = Join-Path $OvmfDirectory 'OVMF_VARS.fd'
foreach ($firmwareFile in @($ovmfCode, $ovmfVars)) {
    if (-not (Test-Path -LiteralPath $firmwareFile -PathType Leaf)) {
        throw "Required OVMF firmware file is missing: $firmwareFile"
    }
}

$qemuCommand = Get-Command -Name $QemuPath -CommandType Application -ErrorAction Stop
$qemuExecutable = $qemuCommand.Source
$expectedFatalRegex = $null
if (-not [string]::IsNullOrWhiteSpace($ExpectedFatalPattern)) {
    if ($CpuModels.Count -ne 1) {
        throw 'Expected-fatal runs must specify exactly one CPU model with -CpuModels.'
    }
    $expectedFatalRegex = [regex]::new($ExpectedFatalPattern)
}

$allResults = @()
foreach ($cpuModel in $CpuModels) {
    $runName = '{0}-{1}-{2}' -f (Get-Date -Format 'yyyyMMdd-HHmmss-fff'), $cpuModel, [guid]::NewGuid().ToString('N').Substring(0, 8)
    $runDirectory = Join-Path $ResultsDirectory $runName
    $diskDirectory = Join-Path $runDirectory 'disks'
    New-Item -ItemType Directory -Path $diskDirectory -Force | Out-Null

    foreach ($volume in @('EFI', 'LIBS', 'SYS')) {
        Copy-Item -LiteralPath (Join-Path $ImageDirectory $volume) -Destination $diskDirectory -Recurse
    }
    $runVars = Join-Path $runDirectory 'OVMF_VARS.fd'
    Copy-Item -LiteralPath $ovmfVars -Destination $runVars

    $serialPath = Join-Path $runDirectory 'serial.log'
    $stdoutPath = Join-Path $runDirectory 'qemu.stdout.log'
    $stderrPath = Join-Path $runDirectory 'qemu.stderr.log'
    $commandPath = Join-Path $runDirectory 'command.txt'
    $arguments = '-machine q35 -cpu {0} -accel tcg -m 4096M -display none -serial file:"{1}" -monitor none -drive if=pflash,format=raw,readonly=on,file="{2}" -drive if=pflash,format=raw,file="{3}"' -f $cpuModel, $serialPath, $ovmfCode, $runVars
    foreach ($volume in @('EFI', 'LIBS', 'SYS')) {
        $volumePath = Join-Path $diskDirectory $volume
        $arguments += ' -drive file=fat:rw:fat-type=32:"{0}",label="{1}",format=vvfat' -f $volumePath, $volume
    }

    $runMode = if ($null -eq $expectedFatalRegex) { 'Baseline' } else { 'ExpectedFatal' }
    $commandRecord = "Mode: $runMode`r`nCPU: $cpuModel`r`nStarted UTC: $([DateTime]::UtcNow.ToString('o'))`r`nExecutable: $qemuExecutable`r`nArguments: $arguments`r`n"
    [System.IO.File]::WriteAllText($commandPath, $commandRecord, [System.Text.UTF8Encoding]::new($false))

    $startInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $startInfo.FileName = $qemuExecutable
    $startInfo.Arguments = $arguments
    $startInfo.WorkingDirectory = $runDirectory
    $startInfo.UseShellExecute = $false
    $startInfo.CreateNoWindow = $true
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true

    $process = [System.Diagnostics.Process]::new()
    $process.StartInfo = $startInfo
    try {
        if (-not $process.Start()) {
            throw "Failed to start QEMU for CPU model '$cpuModel'."
        }
        $stdoutTask = $process.StandardOutput.ReadToEndAsync()
        $stderrTask = $process.StandardError.ReadToEndAsync()
        $waitResult = Wait-QemuOutput -Process $process -SerialPath $serialPath -Timeout $TimeoutSeconds -ExpectedFatalRegex $expectedFatalRegex
    }
    finally {
        Stop-OwnedProcess -Process $process
    }

    $stdout = if ($null -ne $stdoutTask) { $stdoutTask.GetAwaiter().GetResult() } else { '' }
    $stderr = if ($null -ne $stderrTask) { $stderrTask.GetAwaiter().GetResult() } else { '' }
    [System.IO.File]::WriteAllText($stdoutPath, $stdout, [System.Text.UTF8Encoding]::new($false))
    [System.IO.File]::WriteAllText($stderrPath, $stderr, [System.Text.UTF8Encoding]::new($false))

    $serialText = Read-SerialText -Path $serialPath
    $report = Get-KTestReport -Text $serialText -ExpectedFatalRegex $expectedFatalRegex
    if ($waitResult.Reason -eq 'Timeout') {
        $report.Success = $false
        $report.Message = "QEMU exceeded the $TimeoutSeconds-second timeout without the required completion marker."
    }
    elseif ($waitResult.Reason -eq 'ProcessExited' -and -not $report.Success) {
        $report.Message = "QEMU exited before the required diagnostic result: $($report.Message)"
    }

    $result = [pscustomobject]@{
        Success = $report.Success
        Mode = $report.Mode
        CpuModel = $cpuModel
        WaitReason = $waitResult.Reason
        Message = $report.Message
        PassCount = $report.PassCount
        SkipCount = $report.SkipCount
        UnsupportedSkipCount = $report.UnsupportedSkipCount
        OtherSkipCount = $report.OtherSkipCount
        FailCount = $report.FailCount
        SuiteMarker = $report.SuiteMarker
        ExpectedFatalObserved = $report.ExpectedFatalObserved
        ExitCode = if ($process.HasExited) { $process.ExitCode } else { $null }
        TimeoutSeconds = $TimeoutSeconds
        RunDirectory = $runDirectory
        SerialLog = $serialPath
        CommandLine = "$qemuExecutable $arguments"
        SkipLines = $report.SkipLines
        FailureLines = $report.FailureLines
    }
    $result | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $runDirectory 'result.json') -Encoding utf8
    $allResults += $result

    Write-Output ("{0} {1}: {2}; PASS={3} SKIP={4} (unsupported={5}) FAIL={6}; {7}" -f `
        $cpuModel, $runMode, $(if ($result.Success) { 'PASS' } else { 'FAIL' }), `
        $result.PassCount, $result.SkipCount, $result.UnsupportedSkipCount, $result.FailCount, $result.Message)
    Write-Output "  Serial: $serialPath"
    Write-Output "  Command: $commandPath"
}

if (@($allResults | Where-Object { -not $_.Success }).Count -gt 0) {
    exit 1
}
exit 0
