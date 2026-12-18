[CmdletBinding()]
param(
    [ValidateSet('x64', 'ARM64')]
    [string]$Architecture = 'x64',
    [string]$QemuPath = 'qemu-system-x86_64',
    [string]$ImageDirectory,
    [string]$OvmfDirectory,
    [string]$ResultsDirectory,
    [string]$RunnerDirectory,
    [ValidateSet('2', '3', '4')]
    [string]$GicVersion = '3',
    [ValidateSet('baseline', 'no-framebuffer')]
    [string[]]$Arm64Profiles = @('baseline', 'no-framebuffer'),
    [string]$BuildCommand,
    [ValidateRange(1, 3600)]
    [int]$TimeoutSeconds = 180,
    [ValidateSet('max', 'qemu64')]
    [string[]]$CpuModels = @('max', 'qemu64'),
    [string]$ExpectedFatalPattern,
    [switch]$IncludeAhciTestImage,
    [switch]$IncludeVirtioTestImage,
    [switch]$SerialInputTest,
    [switch]$SelfTest
)

$ErrorActionPreference = 'Stop'
$persistentExecutionDiagnostic = '[KTEST] persistent kernel idle and worker execution: PASS'
$executionContextDiagnostic = '[KTEST] execution-context classification and dispatch restrictions: PASS'
$exceptionDispatchDiagnostic = '[KTEST] exception/interrupt dispatch separation: PASS'
$exceptionDispatchCommonDiagnostics = @(
    '[KTEST] synthetic native trap classifier boundaries: PASS',
    '[KTEST] source-aware interrupt allocation and completion policy: PASS',
    '[KTEST] GIC physical INTID class boundaries: PASS',
    '[KTEST] controlled breakpoint resumes only at the allowlisted instruction: PASS',
    $exceptionDispatchDiagnostic
)
$x64ExceptionDispatchDiagnostics = $exceptionDispatchCommonDiagnostics + @(
    '[KTEST] x64 exceptions, syscall, scheduler and spurious vectors stay out of the IRQ registry: PASS',
    '[KTEST] x64 IOAPIC routing configuration, readback rollback, and mask/query: PASS',
    '[KTEST] x64 RTC IRQ8 live IOAPIC delivery and RTC/route cleanup: PASS',
    '[KTEST] RTC delivery failure propagates to exception/interrupt aggregate: PASS')
$x64SerialReceiveDiagnostics = @(
    '[KTEST] x64 COM1 hardware error decoding: PASS',
    '[KTEST] serial polling receive capability, empty state, and input validation:',
    '[KTEST] serial receive ring ordering, wraparound, overflow and statistics:'
)
$arm64SerialReceiveDiagnostics = @(
    '[KTEST] ARM64 PL011 hardware error decoding: PASS',
    '[KTEST] ARM64 missing and malformed PL011 descriptions rejected: PASS',
    '[KTEST] serial polling receive capability, empty state, and input validation:',
    '[KTEST] serial receive ring ordering, wraparound, overflow and statistics:'
)
$arm64ExceptionDispatchDiagnostics = $exceptionDispatchCommonDiagnostics + @(
    '[KTEST] ARM64 local timer PPI is core-owned and GIC SPI 48 remains registerable: PASS',
    '[KTEST] ARM64 self-directed SGI delivery and full-token completion: PASS',
    '[KTEST] ARM64 GIC discovered revision and physical source capabilities: PASS'
)
$schedulerStackDiagnostics = @(
    '[KTEST] scheduler stack allocation failure rolls back before retry: PASS',
    '[KTEST] scheduler executes on guarded owned bootstrap stack: PASS'
)
$timedWaitDiagnostics = @(
    '[KTEST] checked monotonic deadline conversion and overflow rejection: PASS',
    '[KTEST] zero-duration operations and unavailable clock/timer status: PASS',
    '[KTEST] timed-wait block-to-context-switch wake boundary: PASS',
    '[KTEST] event signal wins before timed-wait expiry: PASS',
    '[KTEST] timeout wins before timer-boundary event signal: PASS',
    '[KTEST] timed sleep cancellation prevents a second wake: PASS',
    '[KTEST] timed expiry is delivered after interrupts are masked: PASS',
    '[KTEST] clock loss wakes blocked timed waits with an error: PASS'
)
$serialBlockingReadDiagnostics = @(
    '[KTEST] persistent serial receive service: PASS',
    '[KTEST] serial blocking read preserves zero-timeout polling: PASS',
    '[KTEST] serial blocking read returns timeout without data: PASS',
    '[KTEST] serial blocking read reports clock and timer failures: PASS',
    '[KTEST] serial blocking read rejects unscheduled execution context: PASS',
    '[KTEST] serial blocking read returns partial data without a lost wake: PASS',
    '[KTEST] serial blocking read handles repeated wake and retry: PASS'
)
$x64HpetFallbackDiagnostic = '[KTEST] x64 HPET fallback counter advances with validated frequency: PASS'
$x64ExtendedStateDiagnostics = @(
    '[KTEST] ordinary ABI call preserves nonvolatile registers and control state: PASS',
    '[KTEST] x87 state survives interrupt-handler clobber: PASS',
    '[KTEST] SSE and MXCSR state survive interrupt-handler clobber: PASS',
    '[KTEST] extended-state interrupt diagnostics: PASS',
    '[KTEST] Per-thread extended-state ownership across cooperative switches: PASS',
    '[KTEST] new threads start with initialized x87 and SSE state: PASS',
    '[KTEST] timer preemption preserves GPRs, RFLAGS, and stack state while both CPU-bound threads progress: PASS',
    '[KTEST] x87 state survives asynchronous preemption: PASS',
    '[KTEST] SSE and MXCSR state survive asynchronous preemption: PASS'
)
$partitionStorageDiagnostics = @(
    '[KTEST] ACPI MCFG nonzero StartBus normalizes base to first bus: PASS',
    '[KTEST] PCI ECAM rejects overlapping or contradictory firmware regions: PASS',
    '[KTEST] partition parser validates MBR entries and capacity: PASS',
    '[KTEST] partition block device translates and bounds reads: PASS',
    '[KTEST] partition parser rejects out-of-device extents: PASS',
    '[KTEST] GPT header CRC rejection: PASS',
    '[KTEST] GPT entry-array CRC rejection: PASS',
    '[KTEST] GPT oversized entry-array rejection: PASS',
    '[KTEST] GPT overlapping partition rejection: PASS',
    '[KTEST] GPT insufficient output capacity preserves buffer: PASS',
    '[KTEST] GPT out-of-range partition rejection: PASS',
    '[KTEST] MBR overlapping partition rejection: PASS',
    '[KTEST] extended-MBR loop rejection: PASS',
    '[KTEST] partition device rejects parent-bound extent: PASS',
    '[KTEST] block cache hit avoids backing I/O: PASS',
    '[KTEST] block cache eviction reloads evicted block: PASS',
    '[KTEST] block cache bypass preserves I/O counts and bytes: PASS',
    '[KTEST] block cache write invalidates stale data: PASS'
)
$monitorDiagnostics = @(
    '[KTEST] monitor initialization retry and headless behavior: PASS'
)
$commonParityDiagnostics = @(
    '[KTEST] kernel monotonic clock initialization: PASS',
    '[KTEST] capability expiry clock available: PASS',
    '[KTEST] capability diagnostic process create: PASS',
    '[KTEST] second capability test process create: PASS',
    '[KTEST] scoped diagnostic authorization policy: PASS',
    '[KTEST] requested capability is not auto-granted: PASS',
    '[KTEST] unrequested access and other resource scope denied: PASS',
    '[KTEST] read-only grant rejects writable mapping: PASS',
    '[KTEST] grant does not authorize another requested address: PASS',
    '[KTEST] grant does not authorize another process: PASS',
    '[KTEST] authorized read-only mapping and unmapping: PASS',
    '[KTEST] revocation immediately denies subsequent mapping: PASS',
    '[KTEST] capability expiry remains enforced after prolonged interrupt masking: PASS',
    '[KTEST] capability diagnostic process cleanup: PASS',
    '[KTEST] second capability test process cleanup: PASS',
    '[KTEST] capability diagnostics: PASS',
    '[KTEST] VFS enumerates mounted volume roots: PASS',
    '[KTEST] VFS enumerates nested directories: PASS',
    '[KTEST] VFS metadata and read-only file open: PASS',
    '[KTEST] VFS offset reads, seeking and EOF handling: PASS',
    '[KTEST] VFS diagnostics: PASS',
    '[KTEST] thread manager cooperative create, yield, and reap: PASS',
    '[KTEST] kernel callbacks retain kernel execution classification: PASS',
    '[KTEST] event wait and scheduler wakeup: PASS',
    '[KTEST] thread join waits for target completion: PASS',
    '[KTEST] thread join wakes multiple waiters and prevents premature reclamation: PASS',
    '[KTEST] process-bound thread identity and address-space restore: PASS',
    '[KTEST] invalid user context addresses, stack ownership, and process identity are rejected: PASS',
    '[KTEST] process user-range commit requires exact requested and granted page capabilities: PASS',
    '[KTEST] prepared user context retains and releases process and stack ownership: PASS',
    '[KTEST] prepared user context stack allocation failure rolls back ownership: PASS',
    '[KTEST] prepared user context initialization failure releases retained stack and process: PASS',
    '[KTEST] prepared user contexts remain non-runnable until U03: PASS',
    '[KTEST] native user return metadata is aligned and privilege state is kernel-sanitized: PASS',
    '[KTEST] failed stack allocation rolls back thread and process ownership: PASS',
    '[KTEST] failed thread context initialization rolls back cleanly: PASS',
    '[KTEST] thread registry capacity exhaustion and repeated reclamation: PASS',
    '[KTEST] work queue initialization and bounded recovery admission: PASS',
    '[KTEST] work queue interrupt submission is context-gated and deferred: PASS',
    '[KTEST] work queue owner isolation, cancellation, and handle release: PASS',
    '[KTEST] work queue starvation remains bounded while workers are occupied: PASS',
    '[KTEST] work queue recovery priority, FIFO order, and exactly-once execution: PASS',
    '[KTEST] work queue idle-worker enqueue wakes without losing a signal: PASS',
    '[KTEST] work queue completion supports multiple waiters and isolates unrelated wakeups: PASS',
    '[KTEST] work queue callbacks execute in passive thread context: PASS',
    '[KTEST] work queue shutdown cancels pending work and reaches quiescence: PASS',
    '[KTEST] IRQ-safe handler registry preserves prior interrupt state: PASS',
    '[KTEST] IRQ-safe handler registry preserves disabled interrupt state: PASS',
    '[KTEST] interrupt registry diagnostics: PASS'
) + $serialBlockingReadDiagnostics + @(
    '[KTEST] common kernel diagnostic suite: PASS'
)
$x64RequiredDiagnostics = @($executionContextDiagnostic, $persistentExecutionDiagnostic) +
    $schedulerStackDiagnostics + $x64ExceptionDispatchDiagnostics + $timedWaitDiagnostics +
    $x64ExtendedStateDiagnostics + $x64SerialReceiveDiagnostics + $partitionStorageDiagnostics +
    $monitorDiagnostics + $commonParityDiagnostics
$f01RequiredDiagnostics = @(
    '[KTEST] deterministic AHCI raw-image payload and partial reads: PASS',
    '[KTEST] deterministic AHCI raw-image GPT metadata: PASS',
    '[KTEST] AHCI DMA allocation enforces the 32-bit address ceiling: PASS',
    '[KTEST] AHCI command timeout returns failure: PASS'
)
$f01Arm64RequiredDiagnostics = @(
    '[KTEST] deterministic VirtIO raw-image payload and partial reads: PASS',
    '[KTEST] deterministic VirtIO raw-image GPT metadata: PASS',
    '[KTEST] VirtIO block device rejects writes: PASS'
)
$f01OptionalFixtureSkipDiagnostic = '[KTEST] optional F01 storage fixture: SKIP (not attached; fixture-backed checks not run)'
$f01OptionalFixtureSkipPattern = '(?i)optional F01 storage fixture'

function Remove-KTestAnsi {
    param([Parameter(Mandatory)][AllowEmptyString()][string]$Text)

    [regex]::Replace($Text, '\x1b\[[0-?]*[ -/]*[@-~]', '')
}

function Set-F01UInt32 {
    param([byte[]]$Bytes, [int]$Offset, [uint32]$Value)

    [Array]::Copy([BitConverter]::GetBytes($Value), 0, $Bytes, $Offset, 4)
}

function Set-F01UInt64 {
    param([byte[]]$Bytes, [int]$Offset, [uint64]$Value)

    [Array]::Copy([BitConverter]::GetBytes($Value), 0, $Bytes, $Offset, 8)
}

function Get-F01Crc32 {
    param([Parameter(Mandatory)][byte[]]$Bytes)

    [long]$crc = 4294967295
    foreach ($value in $Bytes) {
        $crc = ($crc -bxor [long]$value) -band 4294967295
        for ($bit = 0; $bit -lt 8; $bit++) {
            if (($crc -band 1) -ne 0) {
                $crc = (($crc -shr 1) -bxor 3988292384) -band 4294967295
            }
            else {
                $crc = $crc -shr 1
            }
        }

    }
    return [uint32]($crc -bxor 4294967295)
}

function New-F01DeterministicDiskImage {
    param([Parameter(Mandatory)][string]$Path)

    if (Test-Path -LiteralPath $Path) {
        throw "Refusing to overwrite an existing F01 test image: $Path"
    }

    $blockSize = 512
    $blockCount = 128
    $image = [byte[]]::new($blockSize * $blockCount)
    for ($lba = 3; $lba -le 125; $lba++) {
        $sectorOffset = $lba * $blockSize
        for ($offset = 0; $offset -lt $blockSize; $offset++) {
            $image[$sectorOffset + $offset] = [byte](($lba * 37 + $offset * 13 + 0x5D) -band 0xFF)
        }
    }
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes('MYOSF01!'), 0, $image, 34 * $blockSize, 8)

    $image[446 + 4] = 0xEE
    Set-F01UInt32 -Bytes $image -Offset (446 + 8) -Value 1
    Set-F01UInt32 -Bytes $image -Offset (446 + 12) -Value ([uint32]($blockCount - 1))
    $image[510] = 0x55
    $image[511] = 0xAA

    $emptyEntries = [byte[]]::new($blockSize)
    $entryArrayCrc = Get-F01Crc32 -Bytes $emptyEntries
    $diskGuid = [byte[]]@(
        0x14, 0x6C, 0xA1, 0x39, 0x52, 0x07, 0x4B, 0xD8,
        0x91, 0x2F, 0xE0, 0x5A, 0x73, 0xC4, 0x08, 0x66
    )
    foreach ($headerLba in @(1, 127)) {
        $sector = [byte[]]::new($blockSize)
        [Array]::Copy([Text.Encoding]::ASCII.GetBytes('EFI PART'), 0, $sector, 0, 8)
        Set-F01UInt32 -Bytes $sector -Offset 8 -Value 0x00010000
        Set-F01UInt32 -Bytes $sector -Offset 12 -Value 92
        Set-F01UInt64 -Bytes $sector -Offset 24 -Value ([uint64]$headerLba)
        Set-F01UInt64 -Bytes $sector -Offset 32 -Value ([uint64]$(if ($headerLba -eq 1) { 127 } else { 1 }))
        Set-F01UInt64 -Bytes $sector -Offset 40 -Value 34
        Set-F01UInt64 -Bytes $sector -Offset 48 -Value 125
        [Array]::Copy($diskGuid, 0, $sector, 56, $diskGuid.Length)
        Set-F01UInt64 -Bytes $sector -Offset 72 -Value ([uint64]$(if ($headerLba -eq 1) { 2 } else { 126 }))
        Set-F01UInt32 -Bytes $sector -Offset 80 -Value 4
        Set-F01UInt32 -Bytes $sector -Offset 84 -Value 128
        Set-F01UInt32 -Bytes $sector -Offset 88 -Value $entryArrayCrc
        $headerBytes = [byte[]]::new(92)
        [Array]::Copy($sector, 0, $headerBytes, 0, $headerBytes.Length)
        Set-F01UInt32 -Bytes $sector -Offset 16 -Value (Get-F01Crc32 -Bytes $headerBytes)
        [Array]::Copy($sector, 0, $image, ($headerLba * $blockSize), $blockSize)
    }

    [System.IO.File]::WriteAllBytes($Path, $image)
}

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
            return Remove-KTestAnsi -Text $reader.ReadToEnd()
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
        [System.Text.RegularExpressions.Regex]$ExpectedFatalRegex,
        [string]$SuiteName = 'x64 kernel diagnostic suite',
        [string[]]$ExpectedSkipPatterns = @(),
        [string[]]$RequiredDiagnostics = @()
    )

    $Text = Remove-KTestAnsi -Text $Text
    $suiteMarkerText = '[KTEST] {0}: PASS' -f $SuiteName
    $suiteMarkerPattern = '(?m)^' + [regex]::Escape($suiteMarkerText) + '\s*$'
    $statusMatches = [regex]::Matches($Text, '(?m)^\[KTEST\].*:\s*(PASS|FAIL|SKIP)(?=\s|$)')
    $passCount = 0
    $skipCount = 0
    $failCount = 0
    foreach ($match in $statusMatches) {
        if ($match.Value.Trim() -eq $suiteMarkerText) {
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
    $expectedSkipLines = @($skipLines | Where-Object {
        $skipLine = $_
        $isExpected = $false
        foreach ($pattern in $ExpectedSkipPatterns) {
            if ($skipLine -match $pattern) {
                $isExpected = $true
                break
            }
        }
        $isExpected
    })
    $unexpectedSkipLines = @($skipLines | Where-Object {
        $skipLine = $_
        $isExpected = $false
        foreach ($pattern in $ExpectedSkipPatterns) {
            if ($skipLine -match $pattern) {
                $isExpected = $true
                break
            }
        }
        -not $isExpected
    })
    $failureLines = @([regex]::Matches($Text, '(?m)^\[KTEST\].*:\s*.*\bFAIL\b.*$') | ForEach-Object Value)
    $suiteMarker = [regex]::IsMatch($Text, $suiteMarkerPattern)
    $missingRequiredDiagnostics = @($RequiredDiagnostics | Where-Object {
        -not [regex]::IsMatch($Text, '(?m)^' + [regex]::Escape($_))
    })
    $expectedFatalObserved = $null -ne $ExpectedFatalRegex -and $ExpectedFatalRegex.IsMatch($Text)

    if ($null -ne $ExpectedFatalRegex) {
        $success = $expectedFatalObserved -and $failCount -eq 0 -and $missingRequiredDiagnostics.Count -eq 0
        $mode = 'ExpectedFatal'
        $message = if ($success) { 'Expected fatal diagnostic observed.' } else { 'Expected fatal diagnostic, required evidence, or zero-failure condition was not satisfied.' }
    }

    else {
        $success = $suiteMarker -and $failCount -eq 0 -and
            $unexpectedSkipLines.Count -eq 0 -and $missingRequiredDiagnostics.Count -eq 0
        $mode = 'Baseline'
        if ($failCount -gt 0) {
            $message = 'One or more KTEST cases failed.'
        }

        elseif ($unexpectedSkipLines.Count -gt 0) {
            $message = 'One or more KTEST skips were not classified as expected.'
        }
        elseif ($missingRequiredDiagnostics.Count -gt 0) {
            $message = 'Missing required KTEST diagnostics: {0}' -f ($missingRequiredDiagnostics -join '; ')
        }
        elseif (-not $suiteMarker) {
            $message = 'Overall kernel diagnostic completion marker is missing.'
        }
        else {
            $message = 'Overall kernel diagnostic suite passed.'
        }
    }

    [pscustomobject]@{
        Success = $success
        Mode = $mode
        Message = $message
        PassCount = $passCount
        SkipCount = $skipCount
        UnsupportedSkipCount = $unsupportedSkipLines.Count
        OtherSkipCount = $skipCount - $unsupportedSkipLines.Count
        ExpectedSkipLines = $expectedSkipLines
        UnexpectedSkipCount = $unexpectedSkipLines.Count
        UnexpectedSkipLines = $unexpectedSkipLines
        MissingRequiredDiagnostics = $missingRequiredDiagnostics
        FailCount = $failCount
        SuiteMarker = $suiteMarker
        ExpectedFatalObserved = $expectedFatalObserved
        SkipLines = $skipLines
        FailureLines = $failureLines
    }
}

function Test-Arm64GuardFatalCapture {
    param([Parameter(Mandatory)][AllowEmptyString()][string]$Text)

    $guardMatch = [regex]::Match($Text,
        '(?m)^\[M03\] ARM64 lower-guard address=(0x[0-9A-Fa-f]{16}); triggering isolated lower thread-stack guard fault\.\r?$')
    $exceptionMatch = [regex]::Match($Text,
        '(?m)^MYOS ARM64 EXCEPTION vector=0x0{15}4 .*\bFAR=(0x[0-9A-Fa-f]{16})\b')
    return $guardMatch.Success -and $exceptionMatch.Success -and
        $guardMatch.Groups[1].Value.Equals($exceptionMatch.Groups[1].Value,
            [System.StringComparison]::OrdinalIgnoreCase)
}

function Wait-QemuOutput {
    param(
        [Parameter(Mandatory)][System.Diagnostics.Process]$Process,
        [Parameter(Mandatory)][string]$SerialPath,
        [Parameter(Mandatory)][int]$Timeout,
        [System.Text.RegularExpressions.Regex]$ExpectedFatalRegex,
        [string]$SuiteName = 'x64 kernel diagnostic suite',
        [string[]]$RequiredDiagnostics = @()
    )

    $deadline = [DateTime]::UtcNow.AddSeconds($Timeout)
    $suiteMarkerPattern = '(?m)^' + [regex]::Escape(('[KTEST] {0}: PASS' -f $SuiteName)) + '\s*$'
    while ([DateTime]::UtcNow -lt $deadline) {
        $text = Read-SerialText -Path $SerialPath
        if ($null -ne $ExpectedFatalRegex -and $ExpectedFatalRegex.IsMatch($text)) {
            return [pscustomobject]@{ Reason = 'ExpectedFatal'; Text = $text }
        }
        if ($null -eq $ExpectedFatalRegex -and [regex]::IsMatch($text, '(?m)^\[KTEST\].*:\s*.*\bFAIL\b')) {
            return [pscustomobject]@{ Reason = 'KTestFailure'; Text = $text }
        }
        if ($null -eq $ExpectedFatalRegex -and [regex]::IsMatch($text, $suiteMarkerPattern)) {
            $missingDiagnostics = @($RequiredDiagnostics | Where-Object {
                -not [regex]::IsMatch($text, '(?m)^' + [regex]::Escape($_))
            })
            if ($missingDiagnostics.Count -eq 0) {
                return [pscustomobject]@{
                    Reason = 'PersistentExecutionComplete'
                    Text = $text
                    MissingRequiredDiagnostics = @()
                }
            }
            if ($text.Contains($persistentExecutionDiagnostic)) {
                return [pscustomobject]@{
                    Reason = 'RequiredDiagnosticsMissing'
                    Text = $text
                    MissingRequiredDiagnostics = $missingDiagnostics
                }
            }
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
        $Process.Kill($true)
        $Process.WaitForExit()
    }
}

function Stop-OwnedQemuChild {
    param(
        [Parameter(Mandatory)][System.Diagnostics.Process]$RunnerProcess,
        [Parameter(Mandatory)][string]$RunDirectory
    )

    $children = @(Get-CimInstance -ClassName Win32_Process `
        -Filter "ParentProcessId = $($RunnerProcess.Id)" -ErrorAction Stop)
    $ownedQemu = @($children | Where-Object {
        $_.Name -match '^qemu-system-.*\.exe$' -and
        -not [string]::IsNullOrWhiteSpace($_.CommandLine) -and
        $_.CommandLine.IndexOf($RunDirectory, [System.StringComparison]::OrdinalIgnoreCase) -ge 0
    })
    if ($ownedQemu.Count -ne 1) {
        return $false
    }

    Stop-Process -Id ([int]$ownedQemu[0].ProcessId) -Force -ErrorAction Stop
    return $true
}

function Invoke-QemuRunnerUnexpectedExitRegression {
    param(
        [Parameter(Mandatory)][ValidateSet('x64', 'ARM64')][string]$Architecture,
        [Parameter(Mandatory)][string]$RunDirectory,
        [Parameter(Mandatory)][int]$TimeoutSeconds
    )

    $captureDirectory = Join-Path $RunDirectory 'unexpected-child-exit'
    New-Item -ItemType Directory -Path $captureDirectory -Force | Out-Null
    $runnerProcess = [System.Diagnostics.Process]::new()
    $processStarted = $false
    $runnerProcessForceKilled = $false
    $ownedChildStopCompleted = $false
    $runnerExitObserved = $false
    $runnerExitCode = $null
    $stdoutText = ''
    $stderrText = ''
    $stdoutTask = $null
    $stderrTask = $null
    $streamsDrained = $false
    $forwardingClean = $false
    $serialLogClosed = $false
    $noOwnedQemuRemains = $false
    $failureMessage = ''

    try {
        $settingsPath = Join-Path $RunDirectory 'Settings.json'
        $settings = Get-Content -LiteralPath $settingsPath -Raw | ConvertFrom-Json
        $qemuConfig = $settings.QemuConfig | Where-Object {
            $_.Architecture -ieq $Architecture -and $_.Configuration -ieq 'debug'
        } | Select-Object -First 1
        if ($null -eq $qemuConfig) {
            throw "Unexpected-exit settings have no $Architecture Debug configuration."
        }
        if ([string]::IsNullOrWhiteSpace($qemuConfig.Machine)) {
            throw "Unexpected-exit settings have no machine definition for $Architecture."
        }

        foreach ($file in Get-ChildItem -LiteralPath $RunDirectory -File) {
            if ($file.Name -notmatch '^(runner\.(stdout|stderr)\.log|result\.json|unexpected-exit-result\.json|qemu_.*\.log|qemu_command_.*\.txt|runner-command\.txt)$') {
                Copy-Item -LiteralPath $file.FullName -Destination $captureDirectory
            }
        }
        foreach ($directoryName in @('EFI', 'LIBS', 'SYS', $settings.OVMFConfig.Repo)) {
            $sourceDirectory = Join-Path $RunDirectory $directoryName
            if (-not (Test-Path -LiteralPath $sourceDirectory -PathType Container)) {
                throw "Unexpected-exit capture is missing required directory: $sourceDirectory"
            }
            Copy-Item -LiteralPath $sourceDirectory -Destination $captureDirectory -Recurse
        }

        $qemuConfig.SerialTarget = 'Stdio'
        $qemuConfig.HaltOnStart = $false
        $qemuConfig.EnableLLDB = $false
        [System.IO.File]::WriteAllText(
            (Join-Path $captureDirectory 'Settings.json'),
            ($settings | ConvertTo-Json -Depth 100),
            [System.Text.UTF8Encoding]::new($false))

        $runnerExecutable = Join-Path $captureDirectory 'QemuRunner.exe'
        if (-not (Test-Path -LiteralPath $runnerExecutable -PathType Leaf)) {
            throw "Unexpected-exit capture is missing QemuRunner: $runnerExecutable"
        }
        $startInfo = [System.Diagnostics.ProcessStartInfo]::new()
        $startInfo.FileName = $runnerExecutable
        $startInfo.WorkingDirectory = $captureDirectory
        $startInfo.UseShellExecute = $false
        $startInfo.CreateNoWindow = $true
        $startInfo.RedirectStandardInput = $true
        $startInfo.RedirectStandardOutput = $true
        $startInfo.RedirectStandardError = $true
        foreach ($argument in @($Architecture, 'debug', $captureDirectory)) {
            $startInfo.ArgumentList.Add($argument)
        }
        $runnerProcess.StartInfo = $startInfo
        if (-not $runnerProcess.Start()) {
            throw 'Failed to start QemuRunner for the unexpected-child-exit regression.'
        }
        $processStarted = $true
        $stdoutTask = $runnerProcess.StandardOutput.ReadToEndAsync()
        $stderrTask = $runnerProcess.StandardError.ReadToEndAsync()

        $childDeadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
        while (-not $ownedChildStopCompleted -and [DateTime]::UtcNow -lt $childDeadline) {
            if ($runnerProcess.HasExited) {
                $failureMessage = 'QemuRunner exited before the regression could identify its owned QEMU child.'
                break
            }
            $children = @(Get-CimInstance -ClassName Win32_Process `
                -Filter "ParentProcessId = $($runnerProcess.Id)" -ErrorAction Stop)
            $ownedQemu = @($children | Where-Object {
                $_.Name -match '^qemu-system-.*\.exe$' -and
                -not [string]::IsNullOrWhiteSpace($_.CommandLine) -and
                $_.CommandLine.IndexOf($captureDirectory, [System.StringComparison]::OrdinalIgnoreCase) -ge 0
            })
            if ($ownedQemu.Count -gt 1) {
                $failureMessage = 'Unexpected-exit regression found multiple QEMU children owned by its runner.'
                break
            }
            if ($ownedQemu.Count -eq 1) {
                Start-Sleep -Milliseconds 500
                if (-not $runnerProcess.HasExited) {
                    $ownedChildStopCompleted = Stop-OwnedQemuChild -RunnerProcess $runnerProcess `
                        -RunDirectory $captureDirectory
                }
                if (-not $ownedChildStopCompleted) {
                    $failureMessage = 'Could not stop exactly one owned QEMU child for the unexpected-exit regression.'
                }
                break
            }
            Start-Sleep -Milliseconds 100
        }
        if (-not $ownedChildStopCompleted -and [string]::IsNullOrWhiteSpace($failureMessage)) {
            $failureMessage = 'QemuRunner did not start an identifiable owned QEMU child before the deadline.'
        }

        if ($ownedChildStopCompleted) {
            $runnerExitObserved = $runnerProcess.WaitForExit($TimeoutSeconds * 1000)
            if (-not $runnerExitObserved) {
                $failureMessage = 'QemuRunner did not exit after its owned QEMU child terminated.'
            }
        }
        if (-not $runnerProcess.HasExited) {
            Stop-OwnedProcess -Process $runnerProcess
            $runnerProcessForceKilled = $true
        }
        if ($processStarted) {
            $runnerProcess.WaitForExit()
            $runnerExitCode = $runnerProcess.ExitCode
            $runnerExitObserved = $true
            $runnerProcess.StandardInput.Close()
            $stdoutCompleted = $stdoutTask.Wait(2000)
            $stderrCompleted = $stderrTask.Wait(2000)
            $streamsDrained = $stdoutCompleted -and $stderrCompleted
            if ($stdoutCompleted) { $stdoutText = $stdoutTask.GetAwaiter().GetResult() }
            if ($stderrCompleted) { $stderrText = $stderrTask.GetAwaiter().GetResult() }
            [System.IO.File]::WriteAllText(
                (Join-Path $captureDirectory 'runner.stdout.log'), $stdoutText,
                [System.Text.UTF8Encoding]::new($false))
            [System.IO.File]::WriteAllText(
                (Join-Path $captureDirectory 'runner.stderr.log'), $stderrText,
                [System.Text.UTF8Encoding]::new($false))
        }

        $forwardingClean = $stdoutText -notmatch '(?i)(QEMU stream forwarding did not stop after cancellation|Error reading QEMU stdout|Error reading QEMU stderr|Error forwarding host serial input|Error closing host serial input)' -and
            $stderrText -notmatch '(?i)(QEMU stream forwarding did not stop after cancellation|Error reading QEMU stdout|Error reading QEMU stderr|Error forwarding host serial input|Error closing host serial input)'
        $serialLogs = @(Get-ChildItem -LiteralPath $captureDirectory -Filter 'qemu_*.log' -File)
        if ($serialLogs.Count -gt 0) {
            $serialLogClosed = $true
            foreach ($serialLog in $serialLogs) {
                try {
                    $logStream = [System.IO.File]::Open($serialLog.FullName, [System.IO.FileMode]::Open,
                        [System.IO.FileAccess]::ReadWrite, [System.IO.FileShare]::None)
                    $logStream.Dispose()
                }
                catch {
                    $serialLogClosed = $false
                    if ([string]::IsNullOrWhiteSpace($failureMessage)) {
                        $failureMessage = "QemuRunner did not release its serial log: $($_.Exception.Message)"
                    }
                    break
                }
            }
        }
        $remainingQemu = @(Get-CimInstance -ClassName Win32_Process `
            -Filter "Name LIKE 'qemu-system-%'" -ErrorAction Stop | Where-Object {
                -not [string]::IsNullOrWhiteSpace($_.CommandLine) -and
                $_.CommandLine.IndexOf($captureDirectory, [System.StringComparison]::OrdinalIgnoreCase) -ge 0
            })
        $noOwnedQemuRemains = $remainingQemu.Count -eq 0
        if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $forwardingClean) {
            $failureMessage = 'QemuRunner reported a forwarding or stream-read error during child-exit cancellation.'
        }
        if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $streamsDrained) {
            $failureMessage = 'QemuRunner stdout/stderr readers did not finish after child exit.'
        }
        if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $serialLogClosed) {
            $failureMessage = 'QemuRunner serial log was absent or remained open after child exit.'
        }
        if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $noOwnedQemuRemains) {
            $failureMessage = 'An owned QEMU process remained after the runner exited.'
        }
        if ([string]::IsNullOrWhiteSpace($failureMessage) -and ($runnerExitCode -eq 0 -or $runnerProcessForceKilled)) {
            $failureMessage = 'The induced QEMU child exit was not observed as a nonzero, runner-managed exit.'
        }
    }
    catch {
        $failureMessage = $_.Exception.Message
    }
    finally {
        if ($processStarted -and -not $runnerProcess.HasExited) {
            Stop-OwnedProcess -Process $runnerProcess
            $runnerProcessForceKilled = $true
        }
        if ($processStarted) {
            try { $runnerProcess.StandardInput.Close() }
            catch [System.ObjectDisposedException] { }
        }
        $runnerProcess.Dispose()
    }

    $result = [pscustomobject]@{
        Success = [string]::IsNullOrWhiteSpace($failureMessage) -and $ownedChildStopCompleted -and
            $runnerExitObserved -and $runnerExitCode -ne 0 -and -not $runnerProcessForceKilled -and
            $streamsDrained -and $forwardingClean -and $serialLogClosed -and $noOwnedQemuRemains
        Architecture = $Architecture
        OwnedChildStopCompleted = $ownedChildStopCompleted
        RunnerExitObserved = $runnerExitObserved
        RunnerExitCode = $runnerExitCode
        RunnerProcessForceKilled = $runnerProcessForceKilled
        StreamsDrained = $streamsDrained
        StreamForwardingClean = $forwardingClean
        SerialLogClosed = $serialLogClosed
        NoOwnedQemuRemains = $noOwnedQemuRemains
        FailureMessage = $failureMessage
        RunDirectory = $captureDirectory
    }
    $result | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath `
        (Join-Path $captureDirectory 'unexpected-exit-result.json') -Encoding utf8
    Write-Host ("QemuRunner unexpected-child-exit {0}: {1}; runner exit={2}; stream cleanup {3}." -f `
        $Architecture, $(if ($result.Success) { 'PASS' } else { 'FAIL' }), $runnerExitCode, `
        $(if ($result.StreamsDrained -and $result.StreamForwardingClean -and $result.SerialLogClosed) { 'PASS' } else { 'FAIL' }))
    Write-Host "  Result: $(Join-Path $captureDirectory 'unexpected-exit-result.json')"
    return $result
}

function Invoke-SerialInputRegressionCapture {
    param(
        [Parameter(Mandatory)][ValidateSet('x64', 'ARM64')][string]$Architecture,
        [Parameter(Mandatory)][ValidateSet('2', '3', '4')][string]$GicVersion,
        [Parameter(Mandatory)][string]$RunnerDirectory,
        [Parameter(Mandatory)][string]$ImageDirectory,
        [Parameter(Mandatory)][string]$ResultsDirectory,
        [Parameter(Mandatory)][string]$BuildCommand,
        [Parameter(Mandatory)][string]$SourceRevision,
        [Parameter(Mandatory)][AllowEmptyCollection()][string[]]$SourceTreeStatus,
        [Parameter(Mandatory)][string]$SourceDiffSHA256,
        [Parameter(Mandatory)][int]$TimeoutSeconds
    )

    $runName = 'serial-input-{0}-{1}-{2}' -f $Architecture,
        (Get-Date -Format 'yyyyMMdd-HHmmss-fff'), [guid]::NewGuid().ToString('N').Substring(0, 8)
    $runDirectory = Join-Path $ResultsDirectory $runName
    New-Item -ItemType Directory -Path $runDirectory -Force | Out-Null

    $RunnerDirectory = (Resolve-Path -LiteralPath $RunnerDirectory).Path
    $ImageDirectory = (Resolve-Path -LiteralPath $ImageDirectory).Path
    $sourceSettingsPath = Join-Path $RunnerDirectory 'Settings.json'
    $sourceOvmfRoot = Join-Path $RunnerDirectory 'OVMF_BIN'
    $ovmfVersionPath = Join-Path $sourceOvmfRoot 'Version.txt'
    $sourceFirmwareDirectory = Join-Path (Join-Path $sourceOvmfRoot 'Latest') (Join-Path $Architecture 'debug')
    foreach ($requiredPath in @(
        (Join-Path $RunnerDirectory 'QemuRunner.exe'),
        $sourceSettingsPath,
        $ovmfVersionPath,
        (Join-Path $sourceFirmwareDirectory 'OVMF_CODE.fd'),
        (Join-Path $sourceFirmwareDirectory 'OVMF_VARS.fd')
    )) {
        if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
            throw "Required QemuRunner serial-input test input is missing: $requiredPath"
        }
    }

    Get-ChildItem -LiteralPath $RunnerDirectory -File | Where-Object {
        $_.Name -notmatch '^(OVMF_BIN\.zip|ovmf-.*\.log|qemu_.*\.log|qemu_command_.*\.txt)$'
    } | Copy-Item -Destination $runDirectory

    $settings = Get-Content -LiteralPath $sourceSettingsPath -Raw | ConvertFrom-Json
    $qemuConfig = $settings.QemuConfig | Where-Object {
        $_.Architecture -ieq $Architecture -and $_.Configuration -ieq 'debug'
    } | Select-Object -First 1
    if ($null -eq $qemuConfig) {
        throw "QemuRunner settings have no $Architecture Debug configuration."
    }

    foreach ($propertyName in @(
        'SmpCores', 'SerialFileTemplate', 'DebugConsoleFile', 'Drives', 'VirtioBlkDevices',
        'RawStdioMode', 'EnableLogging', 'EnableRawLogging', 'LogMaxFiles', 'StripAnsiSequences',
        'SerialTarget', 'Display', 'Gdb', 'HaltOnStart', 'EnableLLDB', 'Accel', 'Machine', 'Cpu'
    )) {
        if ($qemuConfig.PSObject.Properties.Name -notcontains $propertyName) {
            $qemuConfig | Add-Member -MemberType NoteProperty -Name $propertyName -Value $null
        }
    }
    $qemuConfig.SerialTarget = 'Stdio'
    $qemuConfig.RawStdioMode = $true
    $qemuConfig.EnableLogging = $true
    $qemuConfig.EnableRawLogging = $false
    $qemuConfig.LogMaxFiles = 0
    $qemuConfig.StripAnsiSequences = $false
    $qemuConfig.Display = 'None'
    $qemuConfig.Accel = 'Tcg'
    $qemuConfig.SmpCores = 1
    $qemuConfig.Gdb = $null
    $qemuConfig.HaltOnStart = $false
    $qemuConfig.EnableLLDB = $false
    $qemuConfig.DebugConsoleFile = $null
    if ($Architecture -eq 'x64') {
        $qemuConfig.Machine = 'q35'
        $qemuConfig.Cpu = 'max'
    }
    else {
        $qemuConfig.Machine = if ($GicVersion -eq '4') {
            'virt,gic-version=4,virtualization=on'
        }
        else {
            "virt,gic-version=$GicVersion"
        }
        $qemuConfig.Cpu = 'cortex-a710'
    }
    [System.IO.File]::WriteAllText(
        (Join-Path $runDirectory 'Settings.json'),
        ($settings | ConvertTo-Json -Depth 100),
        [System.Text.UTF8Encoding]::new($false))

    $ovmfConfig = $settings.OVMFConfig
    $stagedFirmwareDirectory = Join-Path (Join-Path $runDirectory $ovmfConfig.Repo) `
        (Join-Path $ovmfConfig.OVMFBinPath (Join-Path $Architecture 'debug'))
    New-Item -ItemType Directory -Path $stagedFirmwareDirectory -Force | Out-Null
    Copy-Item -LiteralPath $ovmfVersionPath -Destination (Join-Path (Join-Path $runDirectory $ovmfConfig.Repo) 'Version.txt')
    Copy-Item -LiteralPath (Join-Path $sourceFirmwareDirectory 'OVMF_CODE.fd') -Destination $stagedFirmwareDirectory
    Copy-Item -LiteralPath (Join-Path $sourceFirmwareDirectory 'OVMF_VARS.fd') -Destination $stagedFirmwareDirectory

    foreach ($volume in @('EFI', 'LIBS', 'SYS')) {
        $sourceVolume = Join-Path $ImageDirectory $volume
        if (-not (Test-Path -LiteralPath $sourceVolume -PathType Container)) {
            throw "Required $Architecture image volume is missing: $sourceVolume"
        }
        Copy-Item -LiteralPath $sourceVolume -Destination $runDirectory -Recurse
    }
    $stagedImageDirectory = $runDirectory

    $bootFileName = if ($Architecture -eq 'x64') { 'BOOTX64.efi' } else { 'BOOTAA64.efi' }
    $bootloaderPath = Get-ChildItem -LiteralPath (Join-Path $ImageDirectory 'EFI') -Filter $bootFileName -File -Recurse |
        Select-Object -First 1 -ExpandProperty FullName
    $artifactPaths = @((Join-Path $ImageDirectory 'SYS\Kernel.bin'), $bootloaderPath)
    $artifactHashes = @()
    foreach ($artifactPath in $artifactPaths) {
        if ([string]::IsNullOrWhiteSpace($artifactPath) -or -not (Test-Path -LiteralPath $artifactPath -PathType Leaf)) {
            throw "Required $Architecture serial-input boot artifact is missing: $artifactPath"
        }
        $artifact = Get-Item -LiteralPath $artifactPath
        $artifactHashes += [pscustomobject]@{
            Path = $artifact.FullName.Substring($ImageDirectory.Length).TrimStart('\')
            Length = $artifact.Length
            SHA256 = (Get-FileHash -LiteralPath $artifact.FullName -Algorithm SHA256).Hash
        }
    }

    $runnerExecutable = Join-Path $runDirectory 'QemuRunner.exe'
    $runnerArguments = @($Architecture, 'debug', $stagedImageDirectory)
    [System.IO.File]::WriteAllText(
        (Join-Path $runDirectory 'runner-command.txt'),
        ('Executable: {0}{1}Arguments: {2}' -f $runnerExecutable, [Environment]::NewLine,
            (($runnerArguments | ForEach-Object { '"{0}"' -f $_ }) -join ' ')),
        [System.Text.UTF8Encoding]::new($false))

    $processStartInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $processStartInfo.FileName = $runnerExecutable
    $processStartInfo.WorkingDirectory = $runDirectory
    $processStartInfo.UseShellExecute = $false
    $processStartInfo.CreateNoWindow = $true
    $processStartInfo.RedirectStandardInput = $true
    $processStartInfo.RedirectStandardOutput = $true
    $processStartInfo.RedirectStandardError = $true
    foreach ($argument in $runnerArguments) {
        $processStartInfo.ArgumentList.Add($argument)
    }

    $stdoutPath = Join-Path $runDirectory 'runner.stdout.log'
    $stderrPath = Join-Path $runDirectory 'runner.stderr.log'
    $stdoutWriter = [System.IO.StreamWriter]::new($stdoutPath, $false, [System.Text.UTF8Encoding]::new($false))
    $stdoutBuffer = [System.Text.StringBuilder]::new()
    $process = [System.Diagnostics.Process]::new()
    $process.StartInfo = $processStartInfo
    $processStarted = $false
    $stderrTask = $null
    $readTask = $null
    $stdoutEnded = $false
    $activationSent = $false
    $payloadSent = $false
    $interruptTestPayloadSent = $false
    $interruptTestPassed = $Architecture -eq 'x64'
    $responseObserved = $false
    $testMarkerObserved = $false
    $suiteMarker = "[KTEST] $Architecture kernel diagnostic suite: PASS"
    $workerMarker = $persistentExecutionDiagnostic
    $suiteObserved = $false
    $workerObserved = $false
    $hostInputEofSent = $false
    $acceptanceComplete = $false
    $gracefulStopCompleted = $false
    $ownedStopCompleted = $false
    $qemuChildStopAttempted = $false
    $forcedCleanup = $false
    $runnerProcessForceKilled = $false
    $failureMessage = ''
    $runnerExitCode = $null
    $stderrText = ''
    $testDeadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    $processExitDeadline = $null

    try {
        if (-not $process.Start()) {
            throw 'Failed to start the QemuRunner serial-input process.'
        }
        $processStarted = $true
        $stderrTask = $process.StandardError.ReadToEndAsync()

        while (-not $stdoutEnded) {
            if ($null -eq $readTask) {
                $readTask = $process.StandardOutput.ReadLineAsync()
            }
            if ($readTask.Wait(100)) {
                $line = $readTask.GetAwaiter().GetResult()
                $readTask = $null
                if ($null -eq $line) {
                    $stdoutEnded = $true
                    continue
                }
                $stdoutWriter.WriteLine($line)
                $stdoutWriter.Flush()
                [void]$stdoutBuffer.AppendLine($line)
                $matchLine = Remove-KTestAnsi -Text $line

                if (-not $activationSent -and $matchLine.Contains('[KINFO] serial output ready.')) {
                    $process.StandardInput.BaseStream.Write([byte[]]@(0), 0, 1)
                    $process.StandardInput.BaseStream.Flush()
                    $activationSent = $true
                }
                if ($Architecture -eq 'ARM64' -and $activationSent -and
                    -not $interruptTestPayloadSent -and $matchLine.Contains('[I10-SPI] READY')) {
                    $process.StandardInput.BaseStream.Write([byte[]]@(0xA5), 0, 1)
                    $process.StandardInput.BaseStream.Flush()
                    $interruptTestPayloadSent = $true
                }
                if ($Architecture -eq 'ARM64' -and $matchLine -eq '[I10-SPI] PASS') {
                    $interruptTestPassed = $true
                }
                if ($Architecture -eq 'ARM64' -and $matchLine -eq '[I10-SPI] FAIL') {
                    $failureMessage = 'Guest did not complete the controlled PL011 SPI delivery and cleanup diagnostic.'
                    break
                }
                if ($activationSent -and -not $payloadSent -and $matchLine.Contains('[SER05] READY')) {
                    if ($Architecture -eq 'ARM64' -and
                        (-not $interruptTestPayloadSent -or -not $interruptTestPassed)) {
                        $failureMessage = 'Guest reached the polling serial test before the PL011 interrupt delivery test passed.'
                        break
                    }
                    $payload = [System.Text.Encoding]::ASCII.GetBytes('SER05-PING')
                    $process.StandardInput.BaseStream.Write($payload, 0, $payload.Length)
                    $process.StandardInput.BaseStream.Flush()
                    $payloadSent = $true
                    $process.StandardInput.Close()
                    $hostInputEofSent = $true
                }

                $responseObserved = $responseObserved -or $matchLine -match '^\[SER05\] ECHO:SER05-PING$'
                $testMarkerObserved = $testMarkerObserved -or
                    $matchLine -eq '[KTEST] QemuRunner serial stdio host input echo: PASS'
                $suiteObserved = $suiteObserved -or $matchLine -eq $suiteMarker
                $workerObserved = $workerObserved -or $matchLine -eq $workerMarker
                if ($matchLine -match '^\[KTEST\].*:\s*FAIL\b') {
                    $failureMessage = "Guest diagnostic failed: $matchLine"
                    break
                }
                if ($testMarkerObserved -and -not $responseObserved) {
                    $failureMessage = 'Guest reported the serial echo test as PASS without producing the exact expected response.'
                    break
                }

                if ($responseObserved -and $testMarkerObserved -and $suiteObserved -and $workerObserved -and
                    $interruptTestPassed -and
                    -not $acceptanceComplete) {
                    $acceptanceComplete = $true
                    $processExitDeadline = [DateTime]::UtcNow.AddSeconds(3)
                }
            }

            if (-not $acceptanceComplete -and [DateTime]::UtcNow -ge $testDeadline) {
                $failureMessage = "I10/SER05 guest interrupt and serial input/echo did not complete within $TimeoutSeconds seconds."
                break
            }
            if ($acceptanceComplete -and -not $process.HasExited -and
                [DateTime]::UtcNow -ge $processExitDeadline) {
                if (-not $qemuChildStopAttempted) {
                    $qemuChildStopAttempted = $true
                    try {
                        if (Stop-OwnedQemuChild -RunnerProcess $process -RunDirectory $runDirectory) {
                            $forcedCleanup = $true
                            $processExitDeadline = [DateTime]::UtcNow.AddSeconds(10)
                        }
                        else {
                            $failureMessage = 'Could not identify exactly one QEMU child owned by this QemuRunner capture.'
                            break
                        }
                    }
                    catch {
                        $failureMessage = "Could not stop the owned QEMU child: $($_.Exception.Message)"
                        break
                    }
                }
                else {
                    $failureMessage = 'QemuRunner did not exit after its owned QEMU child stopped.'
                    break
                }
            }
        }

        if ([string]::IsNullOrWhiteSpace($failureMessage) -and
            -not ($activationSent -and $payloadSent -and $hostInputEofSent -and $responseObserved -and $testMarkerObserved -and
                $suiteObserved -and $workerObserved -and $stdoutEnded)) {
            $failureMessage = 'QemuRunner exited before the serial input acceptance markers completed.'
        }
        $gracefulStopCompleted = $acceptanceComplete -and $process.HasExited
    }
    catch {
        $failureMessage = $_.Exception.Message
    }
    finally {
        if ($processStarted -and -not $process.HasExited) {
            Stop-OwnedProcess -Process $process
            $forcedCleanup = $true
            $runnerProcessForceKilled = $true
        }
        if ($processStarted) {
            $process.WaitForExit()
            $runnerExitCode = $process.ExitCode
            if ($null -ne $readTask) {
                try {
                    if ($readTask.Wait(2000)) {
                        $remainingLine = $readTask.GetAwaiter().GetResult()
                        if ($null -ne $remainingLine) {
                            $stdoutWriter.WriteLine($remainingLine)
                            [void]$stdoutBuffer.AppendLine($remainingLine)
                        }
                    }
                }
                catch [System.AggregateException] { }
            }
            if ($null -ne $stderrTask) {
                try { $stderrText = $stderrTask.GetAwaiter().GetResult() }
                catch [System.AggregateException] { $failureMessage = $_.Exception.GetBaseException().Message }
            }
        }
        $stdoutWriter.Dispose()
        [System.IO.File]::WriteAllText($stderrPath, $stderrText, [System.Text.UTF8Encoding]::new($false))
        if ($processStarted -and $process.HasExited -and $acceptanceComplete -and -not $runnerProcessForceKilled) {
            $gracefulStopCompleted = $runnerExitCode -eq 0 -and -not $forcedCleanup
            $ownedStopCompleted = $runnerExitCode -eq 0 -or ($forcedCleanup -and $qemuChildStopAttempted)
        }
        $process.Dispose()
    }

    $stdoutText = Remove-KTestAnsi -Text $stdoutBuffer.ToString()
    $suiteName = if ($Architecture -eq 'x64') { 'x64 kernel diagnostic suite' } else { 'ARM64 kernel diagnostic suite' }
    $requiredDiagnostics = if ($Architecture -eq 'x64') { @($x64RequiredDiagnostics) } else { @($arm64RequiredDiagnostics) }
    $requiredDiagnostics += $f01OptionalFixtureSkipDiagnostic
    $requiredDiagnostics += @(
        '[KTEST] QemuRunner serial stdio host input echo: PASS',
        '[SER05] ECHO:SER05-PING'
    )
    if ($Architecture -eq 'ARM64') {
        $requiredDiagnostics += @(
            '[KTEST] ARM64 PL011 firmware-described SPI delivery, acknowledgment, cleanup and polling restoration: PASS',
            '[I10-SPI] PASS'
        )
    }
    $expectedSkips = if ($Architecture -eq 'x64') {
        @('(?i)\b(AVX|YMM|XSAVE|TSC)\b', '(?i)\bAHCI\b', '(?i)\bCOM1 unavailable\b', $f01OptionalFixtureSkipPattern)
    }
    else {
        @('(?i)\bAHCI\b', '(?i)\bPL011 unavailable\b', $f01OptionalFixtureSkipPattern)
    }
    $report = Get-KTestReport -Text $stdoutText -SuiteName $suiteName `
        -ExpectedSkipPatterns $expectedSkips -RequiredDiagnostics $requiredDiagnostics

    $serialLogPaths = @(Get-ChildItem -LiteralPath $runDirectory -Filter 'qemu_*.log' -File |
        Select-Object -ExpandProperty FullName)
    $serialLogText = if ($serialLogPaths.Count -gt 0) {
        ($serialLogPaths | ForEach-Object { Get-Content -LiteralPath $_ -Raw }) -join "`n"
    }
    else { '' }
    $serialLogPassed = $serialLogPaths.Count -gt 0 -and
        (Remove-KTestAnsi -Text $serialLogText).Contains('[SER05] ECHO:SER05-PING')
    $streamForwardingClean = $stderrText -notmatch '(?i)(QEMU stream forwarding did not stop after cancellation|Error reading QEMU stdout|Error reading QEMU stderr|Error forwarding host serial input|Error closing host serial input)'
    $qemuCommandPath = Get-ChildItem -LiteralPath $runDirectory -Filter 'qemu_command_*.txt' -File |
        Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1 -ExpandProperty FullName
    $qemuCommand = if ($qemuCommandPath) { Get-Content -LiteralPath $qemuCommandPath -Raw } else { '' }
    $stdioCommandPassed = $qemuCommand -match '(?i)-serial\s+stdio' -and $qemuCommand -match '(?i)-monitor\s+none'
    if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $report.Success) {
        $failureMessage = $report.Message
    }
    if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $serialLogPassed) {
        $failureMessage = 'QemuRunner did not retain the guest response in its concurrent serial log.'
    }
    if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $streamForwardingClean) {
        $failureMessage = 'QemuRunner reported a host-input forwarding or cancellation error.'
    }
    if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $stdioCommandPassed) {
        $failureMessage = 'Resolved QEMU command did not use SerialTarget=Stdio.'
    }
    if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $ownedStopCompleted) {
        $failureMessage = 'QemuRunner did not exit after the owned QEMU stop.'
    }
    if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $hostInputEofSent) {
        $failureMessage = 'The serial-input test did not close host stdin after sending its payload.'
    }
    if ([string]::IsNullOrWhiteSpace($failureMessage) -and $runnerExitCode -ne 0 -and
        -not ($forcedCleanup -and $qemuChildStopAttempted -and $ownedStopCompleted)) {
        $failureMessage = "QemuRunner exited with code $runnerExitCode."
    }

    $unexpectedExitResult = Invoke-QemuRunnerUnexpectedExitRegression -Architecture $Architecture `
        -RunDirectory $runDirectory -TimeoutSeconds ([Math]::Min($TimeoutSeconds, 15))
    if ([string]::IsNullOrWhiteSpace($failureMessage) -and -not $unexpectedExitResult.Success) {
        $failureMessage = "QemuRunner unexpected-child-exit regression failed: $($unexpectedExitResult.FailureMessage)"
    }

    $result = [pscustomobject]@{
        Success = [string]::IsNullOrWhiteSpace($failureMessage) -and $report.Success -and $ownedStopCompleted -and
            $hostInputEofSent -and $unexpectedExitResult.Success
        Architecture = $Architecture
        Mode = $report.Mode
        BuildCommand = $BuildCommand
        SourceRevision = $SourceRevision
        SourceTreeStatus = $SourceTreeStatus
        SourceDiffSHA256 = $SourceDiffSHA256
        ArtifactHashes = $artifactHashes
        SerialTarget = $qemuConfig.SerialTarget
        RawStdioMode = $qemuConfig.RawStdioMode
        ExpectedPayload = 'SER05-PING'
        ExpectedInterruptTestByte = if ($Architecture -eq 'ARM64') { '0xA5' } else { $null }
        GicVersion = if ($Architecture -eq 'ARM64') { $GicVersion } else { $null }
        ActivationSent = $activationSent
        InterruptTestPayloadSent = $interruptTestPayloadSent
        InterruptTestPassed = $interruptTestPassed
        PayloadSent = $payloadSent
        HostInputEofSent = $hostInputEofSent
        ExactResponseObserved = $responseObserved
        SerialLogCapturedConcurrently = $serialLogPassed
        StreamForwardingClean = $streamForwardingClean
        ResolvedQemuCommandPath = $qemuCommandPath
        ResolvedQemuCommand = $qemuCommand.Trim()
        RunnerExitCode = $runnerExitCode
        GracefulStopCompleted = $gracefulStopCompleted
        OwnedStopCompleted = $ownedStopCompleted
        ForcedCleanup = $forcedCleanup
        RunnerProcessForceKilled = $runnerProcessForceKilled
        UnexpectedChildExit = $unexpectedExitResult
        PassCount = $report.PassCount
        SkipCount = $report.SkipCount
        UnexpectedSkipCount = $report.UnexpectedSkipCount
        FailCount = $report.FailCount
        MissingRequiredDiagnostics = $report.MissingRequiredDiagnostics
        FailureMessage = $failureMessage
        RunDirectory = $runDirectory
        RunnerStdoutLog = $stdoutPath
        RunnerStderrLog = $stderrPath
        QemuSerialLogs = $serialLogPaths
    }
    $result | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath (Join-Path $runDirectory 'result.json') -Encoding utf8
    Write-Host ("SER05 {0}: {1}; PASS={2} SKIP={3} FAIL={4}; {5}" -f `
        $Architecture, $(if ($result.Success) { 'PASS' } else { 'FAIL' }), $report.PassCount, `
        $report.SkipCount, $report.FailCount, $(if ($result.Success) { 'Host-input EOF, exact guest echo, concurrent log, cancellation, stream cleanup, and owned-process lifecycle verified.' } else { $failureMessage }))
    Write-Host "  Runner stdout: $stdoutPath"
    Write-Host "  Result: $(Join-Path $runDirectory 'result.json')"
    return $result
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

$arm64RequiredDiagnostics = @(
    '[KTEST] boot handoff validation: PASS',
    '[EARLY] physical memory initialization: PASS',
    '[KTEST] ARM64 virtual-memory initialization: PASS',
    '[KTEST] CRT initializer order and exactly-once lifecycle: PASS',
    '[KTEST] fixed-width arithmetic boundary cases: PASS',
    '[KTEST] freestanding memory routines and overlapping moves: PASS',
    '[KTEST] 40-bit user ranges isolate same-VA mappings: PASS',
    '[KTEST] shared kernel mapping, translation, and guard pages: PASS',
    '[KTEST] guarded ARM64 stack permissions and execution lifetime: PASS',
    '[KTEST] partial guarded stack allocation failure reclaims mappings and pages: PASS',
    '[KTEST] kernel virtual-range size overflow and boundary rejection: PASS',
    '[KTEST] adjacent full-slot reservations remain disjoint: PASS',
    '[KTEST] kernel virtual-range capacity failure rolls back cleanly: PASS',
    '[KTEST] stale kernel virtual-range handle rejected after slot reuse: PASS',
    '[KTEST] user memory commit failure retains retryable prefix: PASS',
    '[KTEST] user memory commit zero-fills pages and records logical size: PASS',
    '[KTEST] user memory commit and protection reject write+execute: PASS',
    '[KTEST] user memory decommit and recommit returns zeroed pages: PASS',
    '[KTEST] user memory range test cleanup: PASS',
    '[KTEST] FAT12 mount, root lookup, and offset reads: PASS',
    '[KTEST] FAT12 mount rejects invalid cluster geometry: PASS',
    '[KTEST] Ext2 mount, path lookup, range read, and EOF bounds: PASS',
    '[KTEST] exFAT boot-region mount and checksum rejection: PASS',
    '[KTEST] ARM64 BSP exception stack has guarded ownership and RW/NX mappings: PASS',
    '[KTEST] ARM64 context suspend/resume and execution stack: PASS',
    '[KTEST] ARM64 failed stack allocation rolls back thread state: PASS',
    '[KTEST] ARM64 failed context initialization releases guarded stack: PASS',
    '[KTEST] ARM64 thread stacks are distinct, guarded supervisor RW/NX mappings: PASS',
    '[KTEST] ARM64 thread stacks released after context quiescence: PASS',
    '[KTEST] ARM64 cooperative thread create/yield/reap: PASS',
    '[KTEST] ARM64 scheduler context preserves Q0-Q31, FPCR/FPSR, DAIF, callee-saved registers and stack alignment: PASS',
    '[KTEST] ARM64 reschedule is deferred while a spinlock is held and honored after release: PASS',
    '[KTEST] scheduler stack allocation failure rolls back before retry: PASS',
    '[KTEST] scheduler executes on guarded owned bootstrap stack: PASS',
    '[KTEST] ARM64 exception frame capture and resume: PASS',
    '[KTEST] ARM64 exception frame preserves GPR, SP, PSTATE and FP/SIMD state: PASS',
    '[KTEST] ARM64 virtual timer IRQ delivery: PASS',
    '[KTEST] ARM64 timer-preemption diagnostics: PASS',
    '[KTEST] ARM64 context and thread diagnostic coverage: PASS',
    $executionContextDiagnostic,
    $persistentExecutionDiagnostic
) + $arm64ExceptionDispatchDiagnostics + $timedWaitDiagnostics + $arm64SerialReceiveDiagnostics +
    $partitionStorageDiagnostics + $monitorDiagnostics + $commonParityDiagnostics

function Invoke-Arm64RegressionCapture {
    param(
        [Parameter(Mandatory)][string]$Profile,
        [Parameter(Mandatory)][string]$GicVersion,
        [Parameter(Mandatory)][string]$RunnerDirectory,
        [Parameter(Mandatory)][string]$ImageDirectory,
        [Parameter(Mandatory)][string]$ResultsDirectory,
        [Parameter(Mandatory)][string]$BuildCommand,
        [Parameter(Mandatory)][string]$SourceRevision,
        [Parameter(Mandatory)][int]$TimeoutSeconds,
        [System.Text.RegularExpressions.Regex]$ExpectedFatalRegex,
        [switch]$IncludeVirtioTestImage
    )

    $runName = 'arm64-{0}-gicv{1}-{2}-{3}' -f $Profile, $GicVersion,
        (Get-Date -Format 'yyyyMMdd-HHmmss-fff'), [guid]::NewGuid().ToString('N').Substring(0, 8)
    $runDirectory = Join-Path $ResultsDirectory $runName
    New-Item -ItemType Directory -Path $runDirectory -Force | Out-Null

    $runnerDirectory = (Resolve-Path -LiteralPath $RunnerDirectory).Path
    $sourceSettingsPath = Join-Path $runnerDirectory 'Settings.json'
    $sourceOvmfRoot = Join-Path $runnerDirectory 'OVMF_BIN'
    $ovmfVersionPath = Join-Path $sourceOvmfRoot 'Version.txt'
    $sourceFirmwareDirectory = Join-Path $sourceOvmfRoot 'Latest\ARM64\debug'
    foreach ($requiredPath in @(
        (Join-Path $runnerDirectory 'QemuRunner.exe'),
        $sourceSettingsPath,
        $ovmfVersionPath,
        (Join-Path $sourceFirmwareDirectory 'OVMF_CODE.fd'),
        (Join-Path $sourceFirmwareDirectory 'OVMF_VARS.fd')
    )) {
        if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
            throw "Required Visual Studio QemuRunner input is missing: $requiredPath"
        }
    }

    Get-ChildItem -LiteralPath $runnerDirectory -File | Where-Object {
        $_.Name -notmatch '^(OVMF_BIN\.zip|ovmf-.*\.log|qemu_.*\.log|qemu_command_.*\.txt)$'
    } | Copy-Item -Destination $runDirectory

    $settings = Get-Content -LiteralPath $sourceSettingsPath -Raw | ConvertFrom-Json
    $qemuConfig = $settings.QemuConfig | Where-Object {
        $_.Architecture -eq 'ARM64' -and $_.Configuration -eq 'debug'
    } | Select-Object -First 1
    if ($null -eq $qemuConfig) {
        throw 'The Visual Studio QemuRunner settings have no ARM64 Debug configuration.'
    }

    foreach ($propertyName in @('SmpCores', 'SerialFileTemplate', 'DebugConsoleFile', 'Drives', 'VirtioBlkDevices')) {
        if ($qemuConfig.PSObject.Properties.Name -notcontains $propertyName) {
            $qemuConfig | Add-Member -MemberType NoteProperty -Name $propertyName -Value $null
        }
    }
    $qemuConfig.Machine = if ($GicVersion -eq '4') {
        'virt,gic-version=4,virtualization=on'
    }
    else {
        "virt,gic-version=$GicVersion"
    }
    $qemuConfig.Cpu = 'cortex-a710'
    $qemuConfig.Accel = 'Tcg'
    $qemuConfig.SmpCores = 1
    $qemuConfig.Display = 'None'
    $qemuConfig.HaltOnStart = $false
    $qemuConfig.Gdb = $null
    $qemuConfig.EnableLLDB = $false
    $qemuConfig.SerialTarget = 'File'
    $qemuConfig.SerialFileTemplate = 'serial.log'
    $qemuConfig.DebugConsoleFile = $null
    if ($Profile -eq 'no-framebuffer') {
        $qemuConfig.Devices = [string[]]@()
    }
    else {
        $qemuConfig.Devices = [string[]]@('ramfb')
    }
    $testDiskImage = $null
    $testDiskSha256 = $null
    if ($IncludeVirtioTestImage) {
        $testDiskImage = Join-Path $runDirectory 'f01-deterministic-raw.img'
        New-F01DeterministicDiskImage -Path $testDiskImage
        $testDiskSha256 = (Get-FileHash -LiteralPath $testDiskImage -Algorithm SHA256).Hash
        $qemuConfig.Drives = @($qemuConfig.Drives | Where-Object { $null -ne $_ }) + @([pscustomobject]@{
            File = $testDiskImage
            If = 'none'
            Format = 'raw'
            Id = 'f01-arm64-disk'
            ReadOnly = $true
        })
        $qemuConfig.VirtioBlkDevices = @($qemuConfig.VirtioBlkDevices | Where-Object { $null -ne $_ }) + @([pscustomobject]@{
            Id = 'f01-arm64-blk'
            DriveId = 'f01-arm64-disk'
        })
    }
    [System.IO.File]::WriteAllText(
        (Join-Path $runDirectory 'Settings.json'),
        ($settings | ConvertTo-Json -Depth 100),
        [System.Text.UTF8Encoding]::new($false))

    $ovmfRepo = $settings.OVMFConfig.Repo
    $ovmfBinPath = $settings.OVMFConfig.OVMFBinPath
    $stagedOvmfRoot = Join-Path $runDirectory $ovmfRepo
    $stagedFirmwareDirectory = Join-Path $stagedOvmfRoot (Join-Path $ovmfBinPath 'ARM64\debug')
    New-Item -ItemType Directory -Path $stagedFirmwareDirectory -Force | Out-Null
    Copy-Item -LiteralPath $ovmfVersionPath -Destination $stagedOvmfRoot
    Copy-Item -LiteralPath (Join-Path $sourceFirmwareDirectory 'OVMF_CODE.fd') -Destination $stagedFirmwareDirectory
    Copy-Item -LiteralPath (Join-Path $sourceFirmwareDirectory 'OVMF_VARS.fd') -Destination $stagedFirmwareDirectory

    $stagedImageDirectory = Join-Path $runDirectory 'image'
    New-Item -ItemType Directory -Path $stagedImageDirectory -Force | Out-Null
    foreach ($volume in @('EFI', 'LIBS', 'SYS')) {
        $sourceVolume = Join-Path $ImageDirectory $volume
        if (-not (Test-Path -LiteralPath $sourceVolume -PathType Container)) {
            throw "Required ARM64 image volume is missing: $sourceVolume"
        }
        Copy-Item -LiteralPath $sourceVolume -Destination $stagedImageDirectory -Recurse
    }

    $bootloaderPath = Get-ChildItem -LiteralPath (Join-Path $ImageDirectory 'EFI') -Filter 'BOOTAA64.efi' -File -Recurse |
        Select-Object -First 1 -ExpandProperty FullName
    $artifactPaths = @((Join-Path $ImageDirectory 'SYS\Kernel.bin'), $bootloaderPath)
    $artifactHashes = @()
    foreach ($artifactPath in $artifactPaths) {
        if ([string]::IsNullOrWhiteSpace($artifactPath) -or -not (Test-Path -LiteralPath $artifactPath -PathType Leaf)) {
            throw "Required ARM64 boot artifact is missing: $artifactPath"
        }
        $artifact = Get-Item -LiteralPath $artifactPath
        $artifactHashes += [pscustomobject]@{
            Path = $artifact.FullName.Substring($ImageDirectory.Length).TrimStart('\')
            Length = $artifact.Length
            SHA256 = (Get-FileHash -LiteralPath $artifact.FullName -Algorithm SHA256).Hash
        }
    }

    $runnerExecutable = Join-Path $runDirectory 'QemuRunner.exe'
    $runnerArguments = @('ARM64', 'debug', $stagedImageDirectory)
    [System.IO.File]::WriteAllText(
        (Join-Path $runDirectory 'runner-command.txt'),
        ('Executable: {0}{1}Arguments: {2}' -f $runnerExecutable, [Environment]::NewLine,
            (($runnerArguments | ForEach-Object { '"{0}"' -f $_ }) -join ' ')),
        [System.Text.UTF8Encoding]::new($false))

    $processStartInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $processStartInfo.FileName = $runnerExecutable
    $processStartInfo.WorkingDirectory = $runDirectory
    $processStartInfo.UseShellExecute = $false
    $processStartInfo.CreateNoWindow = $true
    $processStartInfo.RedirectStandardOutput = $true
    $processStartInfo.RedirectStandardError = $true
    foreach ($argument in $runnerArguments) {
        $processStartInfo.ArgumentList.Add($argument)
    }

    $process = [System.Diagnostics.Process]::new()
    $process.StartInfo = $processStartInfo
    $processStarted = $false
    $stdoutTask = $null
    $stderrTask = $null
    $waitResult = $null
    $arm64WaitDiagnostics = @($executionContextDiagnostic, $persistentExecutionDiagnostic) +
        $schedulerStackDiagnostics + $arm64ExceptionDispatchDiagnostics + $timedWaitDiagnostics +
        $arm64SerialReceiveDiagnostics
    if ($IncludeVirtioTestImage) {
        $arm64WaitDiagnostics += $f01Arm64RequiredDiagnostics
    }
    else {
        $arm64WaitDiagnostics += $f01OptionalFixtureSkipDiagnostic
    }
    try {
        if (-not $process.Start()) {
            throw 'Failed to start the Visual Studio QemuRunner process.'
        }
        $processStarted = $true
        $stdoutTask = $process.StandardOutput.ReadToEndAsync()
        $stderrTask = $process.StandardError.ReadToEndAsync()
        $waitResult = Wait-QemuOutput -Process $process -SerialPath (Join-Path $runDirectory 'serial.log') `
            -Timeout $TimeoutSeconds -ExpectedFatalRegex $ExpectedFatalRegex `
            -SuiteName 'ARM64 kernel diagnostic suite' `
            -RequiredDiagnostics $(if ($null -eq $ExpectedFatalRegex) {
                $arm64WaitDiagnostics
            } else { @() })
    }
    finally {
        if ($processStarted) {
            Stop-OwnedProcess -Process $process
        }
    }

    $stdout = if ($null -ne $stdoutTask) { $stdoutTask.GetAwaiter().GetResult() } else { '' }
    $stderr = if ($null -ne $stderrTask) { $stderrTask.GetAwaiter().GetResult() } else { '' }
    [System.IO.File]::WriteAllText((Join-Path $runDirectory 'runner.stdout.log'), $stdout, [System.Text.UTF8Encoding]::new($false))
    [System.IO.File]::WriteAllText((Join-Path $runDirectory 'runner.stderr.log'), $stderr, [System.Text.UTF8Encoding]::new($false))

    $serialPath = Join-Path $runDirectory 'serial.log'
    $serialText = Read-SerialText -Path $serialPath
    $requiredDiagnostics = if ($null -ne $ExpectedFatalRegex) {
        @('[KTEST] ARM64 BSP exception stack has guarded ownership and RW/NX mappings: PASS',
            '[M03] ARM64 lower-guard address=')
    }
    else {
        $selectedBackendVersion = if ($GicVersion -eq '4') { '3' } else { $GicVersion }
        $diagnostics = @($arm64RequiredDiagnostics) + @("[KTEST] ARM64 GICv$selectedBackendVersion backend selected: PASS")
        if ($GicVersion -eq '4') {
            $diagnostics += '[KTEST] ARM64 GICv4 firmware and physical revision evidence: PASS'
        }
        $diagnostics
    }
    if ($IncludeVirtioTestImage -and $null -eq $ExpectedFatalRegex) {
        $requiredDiagnostics += $f01Arm64RequiredDiagnostics
    }
    elseif ($null -eq $ExpectedFatalRegex) {
        $requiredDiagnostics += $f01OptionalFixtureSkipDiagnostic
    }
    $report = Get-KTestReport -Text $serialText -SuiteName 'ARM64 kernel diagnostic suite' `
        -ExpectedFatalRegex $ExpectedFatalRegex -ExpectedSkipPatterns @('(?i)\bAHCI\b', '(?i)\bPL011 unavailable\b', $f01OptionalFixtureSkipPattern) `
        -RequiredDiagnostics $requiredDiagnostics
    $profileErrors = @()
    $qemuCommandPath = Get-ChildItem -LiteralPath $runDirectory -Filter 'qemu_command_*.txt' -File |
        Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1 -ExpandProperty FullName
    $qemuCommand = if ($qemuCommandPath) { Get-Content -LiteralPath $qemuCommandPath -Raw } else { '' }
    if ([string]::IsNullOrWhiteSpace($qemuCommand)) {
        $profileErrors += 'QemuRunner did not retain a resolved QEMU command.'
    }
    foreach ($requiredArgument in @(
        "-machine virt,gic-version=$GicVersion",
        '-cpu cortex-a710',
        '-accel tcg',
        '-smp 1',
        '-display none'
    )) {
        if ($qemuCommand -notmatch [regex]::Escape($requiredArgument)) {
            $profileErrors += "Resolved QEMU command is missing '$requiredArgument'."
        }
    }
    if ($qemuCommand -match '(?m)(^|\s)-S(\s|$)') {
        $profileErrors += 'Resolved QEMU command unexpectedly starts halted with -S.'
    }
    if ($Profile -eq 'no-framebuffer' -and $qemuCommand -match '(?i)\-device\s+ramfb') {
        $profileErrors += 'No-framebuffer profile unexpectedly includes ramfb.'
    }
    if ($Profile -eq 'baseline' -and $qemuCommand -notmatch '(?i)\-device\s+ramfb') {
        $profileErrors += 'Baseline profile did not retain the Visual Studio ramfb device.'
    }
    if ($IncludeVirtioTestImage) {
        if ($qemuCommand -notmatch '(?i)\-device\s+virtio-blk-pci[^\r\n]*drive=f01-arm64-disk') {
            $profileErrors += 'Resolved QEMU command is missing the F01 VirtIO-PCI block device.'
        }
        if ($qemuCommand -notmatch '(?i)\-drive\s+[^\r\n]*f01-deterministic-raw\.img[^\r\n]*readonly=on') {
            $profileErrors += 'Resolved QEMU command did not attach the F01 image read-only.'
        }
    }
    $selectedBackendVersion = if ($GicVersion -eq '4') { '3' } else { $GicVersion }
    if ($serialText -notmatch "(?m)^\[ARM64 GIC\] selected GICv$selectedBackendVersion backend via (?:FDT|ACPI MADT)\s*$") {
        $profileErrors += "ARM64 serial output does not prove that the configured GICv$GicVersion physical path was selected."
    }
    if ($GicVersion -eq '4' -and $serialText -notmatch '(?m)^\[ARM64 GIC\] ACPI MADT declares GICv4; using shared GICv3 physical path\s*$') {
        $profileErrors += 'ARM64 serial output does not prove that ACPI declares GICv4 and the shared physical path is selected.'
    }
    $guardFatalCapturePassed = $null
    if ($null -ne $ExpectedFatalRegex) {
        $guardFatalCapturePassed = Test-Arm64GuardFatalCapture -Text $serialText
        if (-not $guardFatalCapturePassed) {
            $profileErrors += 'Expected ARM64 fatal capture did not report the guarded thread-stack lower-guard address as FAR for vector 4.'
        }
    }
    $testDiskSha256After = $null
    $testDiskImageUnmodified = $true
    if ($IncludeVirtioTestImage) {
        $testDiskSha256After = (Get-FileHash -LiteralPath $testDiskImage -Algorithm SHA256).Hash
        $testDiskImageUnmodified = $testDiskSha256 -eq $testDiskSha256After
        if (-not $testDiskImageUnmodified) {
            $profileErrors += 'QemuRunner modified the per-run F01 VirtIO disk image.'
        }
    }

    $message = $report.Message
    if ($waitResult.Reason -eq 'Timeout') {
        $message = "QemuRunner exceeded the $TimeoutSeconds-second timeout without the required completion marker."
    }
    elseif ($null -eq $ExpectedFatalRegex -and $waitResult.Reason -ne 'PersistentExecutionComplete') {
        $message = "QemuRunner ended before persistent execution was observed ($($waitResult.Reason)): $message"
    }
    elseif ($null -ne $ExpectedFatalRegex -and $waitResult.Reason -ne 'ExpectedFatal') {
        $message = "QemuRunner ended before the expected fatal diagnostic ($($waitResult.Reason)): $message"
    }
    if ($profileErrors.Count -gt 0) {
        $message = @($profileErrors + $message) -join ' '
    }

    $harnessPath = Join-Path $PSScriptRoot 'run-kernel-regression.ps1'
    $harnessHash = (Get-FileHash -LiteralPath $harnessPath -Algorithm SHA256).Hash
    $result = [pscustomobject]@{
        Success = $report.Success -and
            $(if ($null -eq $ExpectedFatalRegex) { $waitResult.Reason -eq 'PersistentExecutionComplete' } else { $waitResult.Reason -eq 'ExpectedFatal' }) -and
            $profileErrors.Count -eq 0
        Architecture = 'ARM64'
        Profile = $Profile
        Mode = $report.Mode
        Machine = "virt,gic-version=$GicVersion"
        GicVersion = $GicVersion
        CpuModel = 'cortex-a710'
        CpuCount = 1
        Accelerator = 'tcg'
        Display = 'none'
        FramebufferDevice = if ($Profile -eq 'baseline') { 'ramfb' } else { 'none' }
        RunnerExecutable = $runnerExecutable
        RunnerConfiguration = [pscustomobject]@{
            Architecture = $qemuConfig.Architecture
            Configuration = $qemuConfig.Configuration
            Name = $qemuConfig.Name
            Machine = $qemuConfig.Machine
            Cpu = $qemuConfig.Cpu
            Accel = $qemuConfig.Accel
            SmpCores = $qemuConfig.SmpCores
            Display = $qemuConfig.Display
            Devices = $qemuConfig.Devices
            SerialTarget = $qemuConfig.SerialTarget
            HaltOnStart = $qemuConfig.HaltOnStart
        }
        RunnerArguments = $runnerArguments
        BuildCommand = $BuildCommand
        HarnessPath = $harnessPath
        HarnessSHA256 = $harnessHash
        SourceRevision = $SourceRevision
        SourceTreeStatus = $script:Arm64SourceTreeStatus
        SourceDiffSHA256 = $script:Arm64SourceDiffSHA256
        ArtifactHashes = $artifactHashes
        F01DiskImage = $testDiskImage
        F01DiskSHA256Before = $testDiskSha256
        F01DiskSHA256After = $testDiskSha256After
        F01DiskImageUnmodified = $testDiskImageUnmodified
        WaitReason = $waitResult.Reason
        Message = $message
        PassCount = $report.PassCount
        SkipCount = $report.SkipCount
        UnsupportedSkipCount = $report.UnsupportedSkipCount
        OtherSkipCount = $report.OtherSkipCount
        ExpectedSkipLines = $report.ExpectedSkipLines
        UnexpectedSkipCount = $report.UnexpectedSkipCount
        UnexpectedSkipLines = $report.UnexpectedSkipLines
        FailCount = $report.FailCount
        SuiteMarker = $report.SuiteMarker
        PersistentExecutionMarkerObserved = $serialText.Contains($persistentExecutionDiagnostic)
        ControlledStopAfterPersistentExecution = $waitResult.Reason -eq 'PersistentExecutionComplete'
        ExpectedFatalObserved = $report.ExpectedFatalObserved
        GuardFatalCapturePassed = $guardFatalCapturePassed
        MissingRequiredDiagnostics = $report.MissingRequiredDiagnostics
        FailureMessage = $failureMessage
        TimeoutSeconds = $TimeoutSeconds
        ExitCode = if ($process.HasExited) { $process.ExitCode } else { $null }
        RunDirectory = $runDirectory
        SerialLog = $serialPath
        ResolvedQemuCommandPath = $qemuCommandPath
        ResolvedQemuCommand = $qemuCommand.Trim()
        ControllerEvidenceLines = @([regex]::Matches($serialText, '(?im)^.*\bGIC\b.*$') | ForEach-Object Value)
        ProfileErrors = $profileErrors
    }
    $result | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath (Join-Path $runDirectory 'result.json') -Encoding utf8

    Write-Host ("ARM64 {0} GICv{1} {2}: {3}; PASS={4} SKIP={5} (unsupported={6}; expected other={7}) FAIL={8}; {9}" -f `
        $Profile, $GicVersion, $report.Mode, $(if ($result.Success) { 'PASS' } else { 'FAIL' }), `
        $result.PassCount, $result.SkipCount, $result.UnsupportedSkipCount, $result.OtherSkipCount, `
        $result.FailCount, $result.Message)
    Write-Host "  Serial: $serialPath"
    Write-Host "  QEMU command: $qemuCommandPath"
    Write-Host "  Result: $(Join-Path $runDirectory 'result.json')"
    return $result
}

function Invoke-SelfTest {
    $validSkipLog = @'
[KTEST] synthetic diagnostic: PASS
[KTEST] persistent kernel idle and worker execution: PASS
[KTEST] AVX YMM state: SKIP (unsupported CPU)
[KTEST] invariant TSC: SKIP (reliable HPET source)
[KTEST] optional F01 storage fixture: SKIP (not attached; fixture-backed checks not run)
[KTEST] x64 kernel diagnostic suite: PASS
'@
    $validReport = Get-KTestReport -Text $validSkipLog `
        -ExpectedSkipPatterns @('(?i)\b(AVX|YMM|XSAVE|TSC)\b', $f01OptionalFixtureSkipPattern) `
        -RequiredDiagnostics @($f01OptionalFixtureSkipDiagnostic)
    Assert-Condition $validReport.Success 'A complete x64 suite with supported-feature skips should pass.'
    Assert-Condition ($validReport.PassCount -eq 2 -and $validReport.SkipCount -eq 3) 'SKIP lines must not be counted as PASS.'
    Assert-Condition ($validReport.UnsupportedSkipCount -eq 2 -and $validReport.OtherSkipCount -eq 1) 'AVX/TSC and optional-fixture skips must be classified separately.'
    $missingOptionalFixtureSkipReport = Get-KTestReport -Text $validSkipLog.Replace(
        $f01OptionalFixtureSkipDiagnostic, '') -ExpectedSkipPatterns @('(?i)\b(AVX|YMM|XSAVE|TSC)\b', $f01OptionalFixtureSkipPattern) `
        -RequiredDiagnostics @($f01OptionalFixtureSkipDiagnostic)
    Assert-Condition (-not $missingOptionalFixtureSkipReport.Success -and
        $missingOptionalFixtureSkipReport.MissingRequiredDiagnostics.Count -eq 1) `
        'An ordinary boot must explicitly distinguish an absent optional F01 fixture from fixture-backed success.'

    $x64ExtendedStatePassLog = @(
        $x64RequiredDiagnostics +
        '[KTEST] new threads start with initialized AVX upper state: SKIP (validated AVX extended-state capability unavailable)' +
        '[KTEST] AVX YMM state survives asynchronous preemption: SKIP (validated AVX extended-state capability unavailable)' +
        '[KTEST] x64 kernel diagnostic suite: PASS'
    ) -join "`n"
    $x64ExtendedStateReport = Get-KTestReport -Text $x64ExtendedStatePassLog `
        -ExpectedSkipPatterns @('(?i)\b(AVX|YMM|XSAVE|TSC)\b') -RequiredDiagnostics $x64RequiredDiagnostics
    Assert-Condition $x64ExtendedStateReport.Success `
        'A complete x64 capture with all applicable diagnostics and capability-gated AVX SKIPs must pass.'
    $missingX64ExtendedStateLog = $x64ExtendedStatePassLog.Replace(
        '[KTEST] new threads start with initialized x87 and SSE state: PASS', '').Replace(
        '[KTEST] x87 state survives asynchronous preemption: PASS', '').Replace(
        '[KTEST] SSE and MXCSR state survive asynchronous preemption: PASS', '')
    $missingX64ExtendedStateReport = Get-KTestReport -Text $missingX64ExtendedStateLog `
        -ExpectedSkipPatterns @('(?i)\b(AVX|YMM|XSAVE|TSC)\b') -RequiredDiagnostics $x64RequiredDiagnostics
    Assert-Condition (-not $missingX64ExtendedStateReport.Success -and
        $missingX64ExtendedStateReport.MissingRequiredDiagnostics.Count -eq 3 -and
        $missingX64ExtendedStateReport.Message.Contains('new threads start with initialized x87 and SSE state') -and
        $missingX64ExtendedStateReport.Message.Contains('x87 state survives asynchronous preemption')) `
        'A completed suite and persistent-worker capture missing mandatory extended-state diagnostics must fail and name each missing marker.'

    $serialReceiveBufferMarker = '[KTEST] serial receive ring ordering, wraparound, overflow and statistics:'
    $missingSerialReceiveBufferReport = Get-KTestReport -Text $x64ExtendedStatePassLog.Replace(
        $serialReceiveBufferMarker, '') -ExpectedSkipPatterns @('(?i)\b(AVX|YMM|XSAVE|TSC)\b') `
        -RequiredDiagnostics $x64RequiredDiagnostics
    Assert-Condition (-not $missingSerialReceiveBufferReport.Success -and
        ($missingSerialReceiveBufferReport.MissingRequiredDiagnostics -contains $serialReceiveBufferMarker)) `
        'A completed x64 capture missing the common receive-ring diagnostic must fail harness validation.'

    $partitionStoragePassLog = @(
        $partitionStorageDiagnostics + $persistentExecutionDiagnostic + '[KTEST] x64 kernel diagnostic suite: PASS'
    ) -join "`n"
    $partitionStorageReport = Get-KTestReport -Text $partitionStoragePassLog `
        -SuiteName 'x64 kernel diagnostic suite' -RequiredDiagnostics $partitionStorageDiagnostics
    Assert-Condition $partitionStorageReport.Success `
        'A complete F02 partition and block-cache diagnostic capture must pass harness validation.'
    $missingPartitionStorageReport = Get-KTestReport -Text $partitionStoragePassLog.Replace(
        $partitionStorageDiagnostics[0], '') -SuiteName 'x64 kernel diagnostic suite' `
        -RequiredDiagnostics $partitionStorageDiagnostics
    Assert-Condition (-not $missingPartitionStorageReport.Success -and
        $missingPartitionStorageReport.MissingRequiredDiagnostics.Count -eq 1) `
        'An F02 capture missing a required partition diagnostic must fail harness validation.'

    $x64HpetFallbackLog = @(
        $x64RequiredDiagnostics +
        '[KTEST] invariant TSC frequency validated: SKIP (reliable HPET source)' +
        $x64HpetFallbackDiagnostic +
        '[KTEST] x64 kernel diagnostic suite: PASS'
    ) -join "`n"
    $x64HpetFallbackReport = Get-KTestReport -Text $x64HpetFallbackLog `
        -ExpectedSkipPatterns @('(?i)\b(AVX|YMM|XSAVE|TSC)\b') `
        -RequiredDiagnostics ($x64RequiredDiagnostics + $x64HpetFallbackDiagnostic)
    Assert-Condition $x64HpetFallbackReport.Success `
        'An x64 capture using HPET instead of an unvalidated invariant TSC must include a passing HPET counter diagnostic.'
    $missingX64HpetFallbackReport = Get-KTestReport -Text $x64HpetFallbackLog.Replace(
        $x64HpetFallbackDiagnostic, '') -ExpectedSkipPatterns @('(?i)\b(AVX|YMM|XSAVE|TSC)\b') `
        -RequiredDiagnostics ($x64RequiredDiagnostics + $x64HpetFallbackDiagnostic)
    Assert-Condition (-not $missingX64HpetFallbackReport.Success -and
        $missingX64HpetFallbackReport.MissingRequiredDiagnostics.Count -eq 1) `
        'An x64 HPET fallback capture missing its counter validation must fail the harness.'

    $escape = [char]27
    $coloredLog = "${escape}[32m[KTEST] colored diagnostic: PASS${escape}[0m`n${escape}[33m[KTEST] colored skip: SKIP (optional)${escape}[0m`n${escape}[32m[KTEST] x64 kernel diagnostic suite: PASS${escape}[0m`n"
    $coloredReport = Get-KTestReport -Text $coloredLog -ExpectedSkipPatterns @('optional')
    Assert-Condition ($coloredReport.Success -and $coloredReport.PassCount -eq 1 -and $coloredReport.SkipCount -eq 1) `
        'ANSI-colored PASS/SKIP statuses must remain parseable by the x64 harness.'

    $arm64PassLog = @(
        $arm64RequiredDiagnostics +
        '[KTEST] ARM64 local timer PPI is core-owned and GIC SPI 48 remains registerable: PASS' +
        '[KTEST] AHCI completion interrupt: SKIP (AHCI not active)' +
        '[KTEST] ARM64 kernel diagnostic suite: PASS'
    ) -join "`n"
    $arm64PassReport = Get-KTestReport -Text $arm64PassLog -SuiteName 'ARM64 kernel diagnostic suite' `
        -ExpectedSkipPatterns @('(?i)\bAHCI\b', '(?i)\bPL011 unavailable\b') `
        -RequiredDiagnostics ($arm64RequiredDiagnostics +
            '[KTEST] ARM64 local timer PPI is core-owned and GIC SPI 48 remains registerable: PASS')
    Assert-Condition $arm64PassReport.Success 'ARM64 suite PASS with a classified conditional storage SKIP should pass.'
    Assert-Condition ($arm64PassReport.SkipCount -eq 1 -and $arm64PassReport.ExpectedSkipLines.Count -eq 1) `
        'A conditional ARM64 storage SKIP must remain separate from PASS counts.'

    $arm64VirtioF01Log = $arm64PassLog.Replace(
        '[KTEST] ARM64 kernel diagnostic suite: PASS',
        ($f01Arm64RequiredDiagnostics -join "`n") + "`n[KTEST] ARM64 kernel diagnostic suite: PASS")
    $arm64VirtioF01Report = Get-KTestReport -Text $arm64VirtioF01Log `
        -SuiteName 'ARM64 kernel diagnostic suite' `
        -ExpectedSkipPatterns @('(?i)\bAHCI\b', '(?i)\bPL011 unavailable\b') `
        -RequiredDiagnostics (@('[KTEST] boot handoff validation: PASS', $executionContextDiagnostic,
            $persistentExecutionDiagnostic) + $arm64ExceptionDispatchDiagnostics +
            $arm64SerialReceiveDiagnostics + $f01Arm64RequiredDiagnostics)
    Assert-Condition $arm64VirtioF01Report.Success `
        'An ARM64 VirtIO F01 capture must pass payload, GPT and read-only markers.'
    $missingArm64VirtioF01Report = Get-KTestReport -Text $arm64VirtioF01Log.Replace(
        $f01Arm64RequiredDiagnostics[0], '') -SuiteName 'ARM64 kernel diagnostic suite' `
        -ExpectedSkipPatterns @('(?i)\bAHCI\b', '(?i)\bPL011 unavailable\b') `
        -RequiredDiagnostics $f01Arm64RequiredDiagnostics
    Assert-Condition (-not $missingArm64VirtioF01Report.Success -and
        $missingArm64VirtioF01Report.MissingRequiredDiagnostics.Count -eq 1) `
        'Missing ARM64 F01 payload evidence must fail and name the absent diagnostic.'

    $arm64FailReport = Get-KTestReport -Text "[KTEST] synthetic ARM64 diagnostic: ${escape}[31mFAIL${escape}[0m`n[KTEST] ARM64 kernel diagnostic suite: ${escape}[32mPASS${escape}[0m`n" `
        -SuiteName 'ARM64 kernel diagnostic suite'
    Assert-Condition (-not $arm64FailReport.Success -and $arm64FailReport.FailCount -eq 1) `
        'A synthetic ARM64 KTEST FAIL must fail the harness.'
    $missingMarkerReport = Get-KTestReport -Text '[KTEST] boot handoff validation: PASS' `
        -SuiteName 'ARM64 kernel diagnostic suite'
    Assert-Condition (-not $missingMarkerReport.Success -and -not $missingMarkerReport.SuiteMarker) `
        'A missing ARM64 suite marker must fail the harness.'
    $unexpectedSkipReport = Get-KTestReport -Text "[KTEST] unexpected ARM64 diagnostic: SKIP (not classified)`n[KTEST] ARM64 kernel diagnostic suite: PASS`n" `
        -SuiteName 'ARM64 kernel diagnostic suite'
    Assert-Condition (-not $unexpectedSkipReport.Success -and $unexpectedSkipReport.UnexpectedSkipCount -eq 1) `
        'An unclassified ARM64 SKIP must fail the harness.'
    $missingDiagnosticReport = Get-KTestReport -Text "[KTEST] ARM64 kernel diagnostic suite: PASS`n" `
        -SuiteName 'ARM64 kernel diagnostic suite' -RequiredDiagnostics @(
            $executionContextDiagnostic, $exceptionDispatchDiagnostic)
    Assert-Condition (-not $missingDiagnosticReport.Success -and $missingDiagnosticReport.MissingRequiredDiagnostics.Count -eq 2) `
        'Missing execution-context or exception-dispatch evidence must fail the harness.'

    $fatalRegex = [regex]::new('EXPECTED_FATAL_DIAGNOSTIC')
    $fatalReport = Get-KTestReport -Text '[FATAL] EXPECTED_FATAL_DIAGNOSTIC' -ExpectedFatalRegex $fatalRegex
    Assert-Condition ($fatalReport.Success -and $fatalReport.Mode -eq 'ExpectedFatal') 'Expected-fatal mode must retain its separate success condition.'

    $arm64GuardFatalLog = @'
[KTEST] ARM64 BSP exception stack has guarded ownership and RW/NX mappings: PASS
[M03] ARM64 lower-guard address=0xFFFF800000010000; triggering isolated lower thread-stack guard fault.
MYOS ARM64 EXCEPTION vector=0x0000000000000004 ESR=0x0000000092000045 ELR=0xFFFF000000001000 FAR=0xFFFF800000010000 SPSR=0x00000000600003C5 SP=0xFFFF800000020000
'@
    $arm64GuardFatalRegex = [regex]::new('(?m)^MYOS ARM64 EXCEPTION vector=0x0000000000000004\b')
    $arm64GuardFatalReport = Get-KTestReport -Text $arm64GuardFatalLog `
        -ExpectedFatalRegex $arm64GuardFatalRegex -RequiredDiagnostics @(
            '[KTEST] ARM64 BSP exception stack has guarded ownership and RW/NX mappings: PASS',
            '[M03] ARM64 lower-guard address=')
    Assert-Condition $arm64GuardFatalReport.Success `
        'An isolated ARM64 fatal capture with its required evidence and expected exception vector should pass.'
    Assert-Condition (Test-Arm64GuardFatalCapture -Text $arm64GuardFatalLog) `
        'An isolated ARM64 lower-guard fatal capture must match its trigger address to FAR.'
    $mismatchedGuardLog = $arm64GuardFatalLog.Replace(
        'FAR=0xFFFF800000010000', 'FAR=0xFFFF800000020000')
    Assert-Condition (-not (Test-Arm64GuardFatalCapture -Text $mismatchedGuardLog)) `
        'An ARM64 fatal capture with a FAR different from the triggered lower guard must be rejected.'

    $powershellPath = (Get-Process -Id $PID).Path
    $startInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $startInfo.FileName = $powershellPath
    $startInfo.ArgumentList.Add('-NoProfile')
    $startInfo.ArgumentList.Add('-NonInteractive')
    $startInfo.ArgumentList.Add('-Command')
    $startInfo.ArgumentList.Add('Start-Sleep -Seconds 10')
    $startInfo.UseShellExecute = $false
    $startInfo.CreateNoWindow = $true
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true
    $probe = [System.Diagnostics.Process]::new()
    $probe.StartInfo = $startInfo
    $probeLog = Join-Path ([System.IO.Path]::GetTempPath()) ("MyOS-KTest-timeout-{0}.log" -f [guid]::NewGuid().ToString('N'))
    [System.IO.File]::WriteAllText($probeLog, "[KTEST] ARM64 kernel diagnostic suite: PASS`n")
    $stdoutTask = $null
    $stderrTask = $null
    try {
        Assert-Condition $probe.Start() 'Could not start the synthetic timeout process.'
        $stdoutTask = $probe.StandardOutput.ReadToEndAsync()
        $stderrTask = $probe.StandardError.ReadToEndAsync()
        $timeoutResult = Wait-QemuOutput -Process $probe -SerialPath $probeLog -Timeout 1 `
            -SuiteName 'ARM64 kernel diagnostic suite' `
            -RequiredDiagnostics @($executionContextDiagnostic, $persistentExecutionDiagnostic)
        Assert-Condition ($timeoutResult.Reason -eq 'Timeout') `
            'A suite marker without persistent-worker evidence must be classified as a timeout.'
        $timeoutReport = Get-KTestReport -Text $timeoutResult.Text -SuiteName 'ARM64 kernel diagnostic suite' `
            -RequiredDiagnostics @($executionContextDiagnostic, $persistentExecutionDiagnostic)
        Assert-Condition (-not $timeoutReport.Success) 'A timed-out ARM64 run must fail the harness.'
        [System.IO.File]::AppendAllText($probeLog,
            "$executionContextDiagnostic`n$persistentExecutionDiagnostic`n")
        $persistentResult = Wait-QemuOutput -Process $probe -SerialPath $probeLog -Timeout 1 `
            -SuiteName 'ARM64 kernel diagnostic suite' `
            -RequiredDiagnostics @($executionContextDiagnostic, $persistentExecutionDiagnostic)
        Assert-Condition ($persistentResult.Reason -eq 'PersistentExecutionComplete') `
            'A suite marker followed by persistent-worker evidence must be accepted before controlled stop.'

        [System.IO.File]::WriteAllText($probeLog, $missingX64ExtendedStateLog)
        $missingExtendedStateResult = Wait-QemuOutput -Process $probe -SerialPath $probeLog -Timeout 1 `
            -SuiteName 'x64 kernel diagnostic suite' -RequiredDiagnostics $x64RequiredDiagnostics
        Assert-Condition ($missingExtendedStateResult.Reason -eq 'RequiredDiagnosticsMissing' -and
            $missingExtendedStateResult.MissingRequiredDiagnostics.Count -eq 3) `
            'A completed x64 suite with persistent-worker output but missing extended-state markers must stop with an explicit missing-marker result.'

        [System.IO.File]::WriteAllText($probeLog, $x64ExtendedStatePassLog)
        $completeExtendedStateResult = Wait-QemuOutput -Process $probe -SerialPath $probeLog -Timeout 1 `
            -SuiteName 'x64 kernel diagnostic suite' -RequiredDiagnostics $x64RequiredDiagnostics
        Assert-Condition ($completeExtendedStateResult.Reason -eq 'PersistentExecutionComplete') `
            'A complete x64 diagnostic capture must be accepted for controlled termination.'
    }
    finally {
        Stop-OwnedProcess -Process $probe
        if ($null -ne $stdoutTask) { [void]$stdoutTask.GetAwaiter().GetResult() }
        if ($null -ne $stderrTask) { [void]$stderrTask.GetAwaiter().GetResult() }
        Remove-Item -LiteralPath $probeLog -Force -ErrorAction SilentlyContinue
        $probe.Dispose()
    }

    $fixturePath = Join-Path ([System.IO.Path]::GetTempPath()) ("MyOS-F01-image-{0}.img" -f [guid]::NewGuid().ToString('N'))
    try {
        New-F01DeterministicDiskImage -Path $fixturePath
        $fixtureBytes = [System.IO.File]::ReadAllBytes($fixturePath)
        $primaryHeader = [byte[]]::new(92)
        [Array]::Copy($fixtureBytes, 512, $primaryHeader, 0, $primaryHeader.Length)
        $storedHeaderCrc = [BitConverter]::ToUInt32($primaryHeader, 16)
        [Array]::Clear($primaryHeader, 16, 4)
        $primaryHeaderCrcValid = (Get-F01Crc32 -Bytes $primaryHeader) -eq $storedHeaderCrc
        $backupSignature = [Text.Encoding]::ASCII.GetString($fixtureBytes, (127 * 512), 8)
        $entryArrayCrc = Get-F01Crc32 -Bytes ([byte[]]::new(512))
        $storedEntryCrc = [BitConverter]::ToUInt32($fixtureBytes, (512 + 88))
        Assert-Condition ($fixtureBytes.Length -eq (128 * 512) -and
            $fixtureBytes[510] -eq 0x55 -and $fixtureBytes[511] -eq 0xAA -and
            [Text.Encoding]::ASCII.GetString($fixtureBytes, 512, 8) -eq 'EFI PART' -and
            $backupSignature -eq 'EFI PART' -and $primaryHeaderCrcValid -and
            $storedEntryCrc -eq $entryArrayCrc -and
            [Text.Encoding]::ASCII.GetString($fixtureBytes, (34 * 512), 8) -eq 'MYOSF01!') `
            'The F01 raw fixture must contain its deterministic MBR, valid primary/backup GPT headers, CRCs, and payload marker.'

        $f01SyntheticLog = @($f01RequiredDiagnostics + '[KTEST] x64 kernel diagnostic suite: PASS') -join "`n"
        $f01Report = Get-KTestReport -Text $f01SyntheticLog `
            -RequiredDiagnostics $f01RequiredDiagnostics
        Assert-Condition $f01Report.Success 'An F01 capture must include the complete raw-image, DMA-ceiling, and timeout diagnostic set.'
        $missingF01Report = Get-KTestReport `
            -Text ($f01SyntheticLog.Replace($f01RequiredDiagnostics[0], '')) `
            -RequiredDiagnostics $f01RequiredDiagnostics
        Assert-Condition (-not $missingF01Report.Success -and
            $missingF01Report.MissingRequiredDiagnostics.Count -eq 1) `
            'An F01 capture missing its raw-image payload marker must fail harness validation.'
    }
    finally {
        Remove-Item -LiteralPath $fixturePath -Force -ErrorAction SilentlyContinue
    }

    Write-Output 'B02/B09/F01/F02 harness self-tests passed: x64 and ARM64 PASS, FAIL, missing marker, timeout, fixture/GPT and required-marker checks, adversarial partition/cache marker checks, completed-suite missing extended-state evidence, supported-feature/conditional SKIP classification, unexpected SKIP rejection, and expected-fatal mode.'
}

if ($SelfTest) {
    Invoke-SelfTest
    exit 0
}
if ($IncludeVirtioTestImage -and $Architecture -ne 'ARM64') {
    throw '-IncludeVirtioTestImage is supported only by the ARM64 VirtIO-PCI regression profile.'
}
if ($IncludeAhciTestImage -and $IncludeVirtioTestImage) {
    throw 'Select only one architecture-specific F01 storage fixture per capture.'
}
if ($IncludeAhciTestImage -and $Architecture -ne 'x64') {
    throw '-IncludeAhciTestImage is supported only by the x64 AHCI regression profile.'
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ([string]::IsNullOrWhiteSpace($ResultsDirectory)) {
    $ResultsDirectory = Join-Path $env:LOCALAPPDATA 'MyOSProj\KernelRegression'
}
if (-not (Test-Path -LiteralPath $ResultsDirectory -PathType Container)) {
    New-Item -ItemType Directory -Path $ResultsDirectory -Force | Out-Null
}
$ResultsDirectory = (Resolve-Path -LiteralPath $ResultsDirectory).Path

if ($SerialInputTest) {
    if ($IncludeAhciTestImage -or $IncludeVirtioTestImage) {
        throw 'SER05 serial input testing must use the standard unmodified boot image.'
    }
    if ([string]::IsNullOrWhiteSpace($BuildCommand)) {
        throw 'SER05 serial input testing requires -BuildCommand so the image provenance is retained.'
    }
    if ([string]::IsNullOrWhiteSpace($RunnerDirectory)) {
        $RunnerDirectory = Join-Path $repoRoot 'Tools\x64\Debug\QemuRunner'
    }
    if ([string]::IsNullOrWhiteSpace($ImageDirectory)) {
        $ImageDirectory = Join-Path $repoRoot "bin\$Architecture\Debug"
    }
    $RunnerDirectory = (Resolve-Path -LiteralPath $RunnerDirectory).Path
    $ImageDirectory = (Resolve-Path -LiteralPath $ImageDirectory).Path
    $sourcePaths = @('Kernel', 'LibKernel', 'LibBoot', 'LibCommon', 'LibCPP', 'Bootloader', 'UEFI', 'QemuManager', 'Tests')
    $sourceTreeStatus = @(& git -C $repoRoot status --short -- $sourcePaths)
    if ($LASTEXITCODE -ne 0) {
        throw 'Could not verify the source worktree state before SER05 serial-input capture.'
    }
    $sourceDiffLines = @(& git -C $repoRoot diff --binary HEAD -- $sourcePaths)
    if ($LASTEXITCODE -ne 0) {
        throw 'Could not fingerprint source changes before SER05 serial-input capture.'
    }
    $sourceDiffText = $sourceDiffLines -join "`n"
    $sourceDiffSHA256 = [Convert]::ToHexString(
        [System.Security.Cryptography.SHA256]::HashData(
            [System.Text.Encoding]::UTF8.GetBytes($sourceDiffText)))
    $sourceRevision = (& git -C $repoRoot rev-parse HEAD).Trim()
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($sourceRevision)) {
        throw 'Could not resolve the source revision for SER05 serial-input capture.'
    }

    $serialInputResult = Invoke-SerialInputRegressionCapture -Architecture $Architecture -GicVersion $GicVersion `
        -RunnerDirectory $RunnerDirectory -ImageDirectory $ImageDirectory -ResultsDirectory $ResultsDirectory `
        -BuildCommand $BuildCommand -SourceRevision $sourceRevision -SourceTreeStatus $sourceTreeStatus `
        -SourceDiffSHA256 $sourceDiffSHA256 -TimeoutSeconds $TimeoutSeconds
    if (-not $serialInputResult.Success) {
        exit 1
    }
    exit 0
}

if ($Architecture -eq 'ARM64') {
    if ([string]::IsNullOrWhiteSpace($ImageDirectory)) {
        $ImageDirectory = Join-Path $repoRoot 'bin\ARM64\Debug'
    }
    if ([string]::IsNullOrWhiteSpace($RunnerDirectory)) {
        $RunnerDirectory = Join-Path $repoRoot 'Tools\x64\Debug\QemuRunner'
    }
    if ([string]::IsNullOrWhiteSpace($BuildCommand)) {
        throw 'ARM64 captures require -BuildCommand so the current-source build invocation is retained in each result.'
    }
    if ($Arm64Profiles.Count -eq 0) {
        throw 'At least one ARM64 capture profile is required.'
    }
    $arm64ExpectedFatalRegex = $null
    if (-not [string]::IsNullOrWhiteSpace($ExpectedFatalPattern)) {
        if ($Arm64Profiles.Count -ne 1) {
            throw 'Isolated ARM64 expected-fatal captures require exactly one -Arm64Profiles value.'
        }
        $arm64ExpectedFatalRegex = [regex]::new($ExpectedFatalPattern)
    }

    $ImageDirectory = (Resolve-Path -LiteralPath $ImageDirectory).Path
    foreach ($volume in @('EFI', 'LIBS', 'SYS')) {
        if (-not (Test-Path -LiteralPath (Join-Path $ImageDirectory $volume) -PathType Container)) {
            throw "Required ARM64 boot volume directory is missing: $(Join-Path $ImageDirectory $volume)"
        }
    }
    $sourceChanges = @(& git -C $repoRoot status --short -- Kernel LibKernel LibBoot LibCommon LibCPP Bootloader UEFI)
    if ($LASTEXITCODE -ne 0) {
        throw 'Could not verify the source worktree state before ARM64 regression capture.'
    }
    $sourceDiffLines = @(& git -C $repoRoot diff --binary HEAD -- Kernel LibKernel LibBoot LibCommon LibCPP Bootloader UEFI)
    if ($LASTEXITCODE -ne 0) {
        throw 'Could not fingerprint kernel/boot source changes before ARM64 regression capture.'
    }
    $sourceDiffText = $sourceDiffLines -join "`n"
    $script:Arm64SourceTreeStatus = $sourceChanges
    $script:Arm64SourceDiffSHA256 = [Convert]::ToHexString(
        [System.Security.Cryptography.SHA256]::HashData(
            [System.Text.Encoding]::UTF8.GetBytes($sourceDiffText)))
    $sourceRevision = (& git -C $repoRoot rev-parse HEAD).Trim()
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($sourceRevision)) {
        throw 'Could not resolve the ARM64 image source revision.'
    }

    $arm64Results = @()
    foreach ($profile in $Arm64Profiles) {
        $arm64Results += Invoke-Arm64RegressionCapture -Profile $profile -GicVersion $GicVersion `
            -RunnerDirectory $RunnerDirectory -ImageDirectory $ImageDirectory -ResultsDirectory $ResultsDirectory `
            -BuildCommand $BuildCommand -SourceRevision $sourceRevision -TimeoutSeconds $TimeoutSeconds `
            -ExpectedFatalRegex $arm64ExpectedFatalRegex -IncludeVirtioTestImage:$IncludeVirtioTestImage
    }
    if (@($arm64Results | Where-Object { -not $_.Success }).Count -gt 0) {
        exit 1
    }
    exit 0
}

if ([string]::IsNullOrWhiteSpace($ImageDirectory)) {
    $ImageDirectory = Join-Path $repoRoot 'bin\x64\Debug'
}
if ([string]::IsNullOrWhiteSpace($OvmfDirectory)) {
    $OvmfDirectory = Join-Path $repoRoot 'Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\Debug'
}
$ImageDirectory = (Resolve-Path -LiteralPath $ImageDirectory).Path
$OvmfDirectory = (Resolve-Path -LiteralPath $OvmfDirectory).Path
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

$allowedX64Skips = @('(?i)\b(AVX|YMM|XSAVE|TSC)\b', '(?i)\bAHCI\b', '(?i)\bCOM1 unavailable\b', $f01OptionalFixtureSkipPattern)
$allResults = @()
foreach ($cpuModel in $CpuModels) {
    $runName = '{0}-{1}-{2}' -f (Get-Date -Format 'yyyyMMdd-HHmmss-fff'), $cpuModel, [guid]::NewGuid().ToString('N').Substring(0, 8)
    $runDirectory = Join-Path $ResultsDirectory $runName
    $diskDirectory = Join-Path $runDirectory 'disks'
    New-Item -ItemType Directory -Path $diskDirectory -Force | Out-Null
    $testDiskImage = $null
    $testDiskSha256 = $null
    if ($IncludeAhciTestImage) {
        $testDiskImage = Join-Path $runDirectory 'f01-deterministic-raw.img'
        New-F01DeterministicDiskImage -Path $testDiskImage
        $testDiskSha256 = (Get-FileHash -LiteralPath $testDiskImage -Algorithm SHA256).Hash
    }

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
    if ($IncludeAhciTestImage) {
        $arguments += ' -drive file="{0}",if=ide,format=raw' -f $testDiskImage
    }
    $requiredX64Diagnostics = @($x64RequiredDiagnostics)
    if ($IncludeAhciTestImage) {
        $requiredX64Diagnostics += $f01RequiredDiagnostics
    }
    else {
        $requiredX64Diagnostics += $f01OptionalFixtureSkipDiagnostic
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
    $stdoutTask = $null
    $stderrTask = $null
    $processStarted = $false
    try {
        if (-not $process.Start()) {
            throw "Failed to start QEMU for CPU model '$cpuModel'."
        }
        $processStarted = $true
        $stdoutTask = $process.StandardOutput.ReadToEndAsync()
        $stderrTask = $process.StandardError.ReadToEndAsync()
        $waitResult = Wait-QemuOutput -Process $process -SerialPath $serialPath -Timeout $TimeoutSeconds `
            -ExpectedFatalRegex $expectedFatalRegex -SuiteName 'x64 kernel diagnostic suite' `
            -RequiredDiagnostics $(if ($null -eq $expectedFatalRegex) {
                $requiredX64Diagnostics
            } else { @() })
    }
    finally {
        if ($processStarted) {
            Stop-OwnedProcess -Process $process
        }
    }

    $stdout = if ($null -ne $stdoutTask) { $stdoutTask.GetAwaiter().GetResult() } else { '' }
    $stderr = if ($null -ne $stderrTask) { $stderrTask.GetAwaiter().GetResult() } else { '' }
    [System.IO.File]::WriteAllText($stdoutPath, $stdout, [System.Text.UTF8Encoding]::new($false))
    [System.IO.File]::WriteAllText($stderrPath, $stderr, [System.Text.UTF8Encoding]::new($false))

    $serialText = Read-SerialText -Path $serialPath
    if ($serialText -match '(?m)^\[KTEST\] invariant TSC frequency validated: SKIP \(reliable HPET source\)\s*$') {
        $requiredX64Diagnostics += $x64HpetFallbackDiagnostic
    }
    $report = Get-KTestReport -Text $serialText -ExpectedFatalRegex $expectedFatalRegex `
        -SuiteName 'x64 kernel diagnostic suite' -ExpectedSkipPatterns $allowedX64Skips `
        -RequiredDiagnostics $(if ($null -eq $expectedFatalRegex) {
            $requiredX64Diagnostics
        } else { @() })
    if ($waitResult.Reason -eq 'RequiredDiagnosticsMissing') {
        $report.Success = $false
        $report.Message = 'Completed suite and persistent-worker markers were observed, but required diagnostics are missing: {0}' -f `
            ($report.MissingRequiredDiagnostics -join '; ')
    }
    elseif ($waitResult.Reason -eq 'Timeout') {
        $report.Success = $false
        $report.Message = "QEMU exceeded the $TimeoutSeconds-second timeout without suite completion and persistent-worker evidence."
    }
    elseif ($waitResult.Reason -eq 'ProcessExited' -and -not $report.Success) {
        $report.Message = "QEMU exited before the required diagnostic result: $($report.Message)"
    }
    $testDiskImageUnmodified = $true
    $testDiskImageAfterSha256 = $null
    if ($IncludeAhciTestImage) {
        $testDiskImageAfterSha256 = (Get-FileHash -LiteralPath $testDiskImage -Algorithm SHA256).Hash
        $testDiskImageUnmodified = $testDiskSha256 -eq $testDiskImageAfterSha256
        if (-not $testDiskImageUnmodified) {
            $report.Success = $false
            $report.Message = '{0} QEMU modified the per-run F01 disposable disk image.' -f $report.Message
        }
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
        ExpectedSkipLines = $report.ExpectedSkipLines
        UnexpectedSkipCount = $report.UnexpectedSkipCount
        UnexpectedSkipLines = $report.UnexpectedSkipLines
        MissingRequiredDiagnostics = $report.MissingRequiredDiagnostics
        FailCount = $report.FailCount
        SuiteMarker = $report.SuiteMarker
        PersistentExecutionMarkerObserved = $serialText.Contains($persistentExecutionDiagnostic)
        ControlledStopAfterPersistentExecution = $waitResult.Reason -eq 'PersistentExecutionComplete'
        ExpectedFatalObserved = $report.ExpectedFatalObserved
        ExitCode = if ($process.HasExited) { $process.ExitCode } else { $null }
        TimeoutSeconds = $TimeoutSeconds
        RunDirectory = $runDirectory
        SerialLog = $serialPath
        TestDiskImage = $testDiskImage
        TestDiskImageSHA256 = $testDiskSha256
        TestDiskImageAfterSHA256 = $testDiskImageAfterSha256
        TestDiskImageUnmodified = $testDiskImageUnmodified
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
