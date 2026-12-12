[CmdletBinding()]
param(
    [ValidateSet('x64', 'ARM64')]
    [string]$Architecture = 'x64',
    [string]$QemuPath = 'qemu-system-x86_64',
    [string]$ImageDirectory,
    [string]$OvmfDirectory,
    [string]$ResultsDirectory,
    [string]$RunnerDirectory,
    [ValidateSet('2', '3')]
    [string]$GicVersion = '3',
    [ValidateSet('baseline', 'no-framebuffer')]
    [string[]]$Arm64Profiles = @('baseline', 'no-framebuffer'),
    [string]$BuildCommand,
    [ValidateRange(1, 3600)]
    [int]$TimeoutSeconds = 180,
    [ValidateSet('max', 'qemu64')]
    [string[]]$CpuModels = @('max', 'qemu64'),
    [string]$ExpectedFatalPattern,
    [switch]$SelfTest
)

$ErrorActionPreference = 'Stop'
$persistentExecutionDiagnostic = '[KTEST] persistent kernel idle and worker execution: PASS'
$executionContextDiagnostic = '[KTEST] execution-context classification and dispatch restrictions: PASS'
$exceptionDispatchDiagnostic = '[KTEST] exception/interrupt dispatch separation: PASS'
$exceptionDispatchCommonDiagnostics = @(
    '[KTEST] synthetic native trap classifier boundaries: PASS',
    '[KTEST] source-aware interrupt allocation and completion policy: PASS',
    '[KTEST] controlled breakpoint resumes only at the allowlisted instruction: PASS',
    $exceptionDispatchDiagnostic
)
$x64ExceptionDispatchDiagnostics = $exceptionDispatchCommonDiagnostics + @(
    '[KTEST] x64 exceptions, syscall, scheduler and spurious vectors stay out of the IRQ registry: PASS'
)
$x64SerialReceiveDiagnostics = @(
    '[KTEST] serial polling receive capability, empty state, and input validation:'
)
$arm64SerialReceiveDiagnostics = @(
    '[KTEST] serial polling receive capability, empty state, and input validation:'
)
$arm64ExceptionDispatchDiagnostics = $exceptionDispatchCommonDiagnostics + @(
    '[KTEST] ARM64 local timer PPI is core-owned and GIC SPI 48 remains registerable: PASS'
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
$x64RequiredDiagnostics = @($executionContextDiagnostic, $persistentExecutionDiagnostic) +
    $schedulerStackDiagnostics + $x64ExceptionDispatchDiagnostics + $timedWaitDiagnostics +
    $x64ExtendedStateDiagnostics + $x64SerialReceiveDiagnostics

function Remove-KTestAnsi {
    param([Parameter(Mandatory)][AllowEmptyString()][string]$Text)

    [regex]::Replace($Text, '\x1b\[[0-?]*[ -/]*[@-~]', '')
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
    '[KTEST] partition parser validates MBR entries and capacity: PASS',
    '[KTEST] partition block device translates and bounds reads: PASS',
    '[KTEST] partition parser rejects out-of-device extents: PASS',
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
    '[KTEST] scheduler stack allocation failure rolls back before retry: PASS',
    '[KTEST] scheduler executes on guarded owned bootstrap stack: PASS',
    '[KTEST] ARM64 exception frame capture and resume: PASS',
    '[KTEST] ARM64 exception frame preserves GPR, SP, PSTATE and FP/SIMD state: PASS',
    '[KTEST] ARM64 virtual timer IRQ delivery: PASS',
    '[KTEST] ARM64 timer-preemption diagnostics: PASS',
    '[KTEST] ARM64 context and thread diagnostic coverage: PASS',
    $executionContextDiagnostic,
    $persistentExecutionDiagnostic
) + $arm64ExceptionDispatchDiagnostics + $timedWaitDiagnostics + $arm64SerialReceiveDiagnostics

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
        [System.Text.RegularExpressions.Regex]$ExpectedFatalRegex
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

    foreach ($propertyName in @('SmpCores', 'SerialFileTemplate', 'DebugConsoleFile')) {
        if ($qemuConfig.PSObject.Properties.Name -notcontains $propertyName) {
            $qemuConfig | Add-Member -MemberType NoteProperty -Name $propertyName -Value $null
        }
    }
    $qemuConfig.Machine = "virt,gic-version=$GicVersion"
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
                @($executionContextDiagnostic, $persistentExecutionDiagnostic) +
                    $schedulerStackDiagnostics + $arm64ExceptionDispatchDiagnostics + $timedWaitDiagnostics +
                    $arm64SerialReceiveDiagnostics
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
        @($arm64RequiredDiagnostics) + @("[KTEST] ARM64 GICv$GicVersion backend selected: PASS")
    }
    $report = Get-KTestReport -Text $serialText -SuiteName 'ARM64 kernel diagnostic suite' `
        -ExpectedFatalRegex $ExpectedFatalRegex -ExpectedSkipPatterns @('(?i)\bAHCI\b', '(?i)\bPL011 unavailable\b') `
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
    if ($serialText -notmatch "(?m)^\[ARM64 GIC\] selected GICv$GicVersion backend via (?:FDT|ACPI MADT)\s*$") {
        $profileErrors += "ARM64 serial output does not prove that the configured GICv$GicVersion backend was selected."
    }
    $guardFatalCapturePassed = $null
    if ($null -ne $ExpectedFatalRegex) {
        $guardFatalCapturePassed = Test-Arm64GuardFatalCapture -Text $serialText
        if (-not $guardFatalCapturePassed) {
            $profileErrors += 'Expected ARM64 fatal capture did not report the guarded thread-stack lower-guard address as FAR for vector 4.'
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
[KTEST] x64 kernel diagnostic suite: PASS
'@
    $validReport = Get-KTestReport -Text $validSkipLog `
        -ExpectedSkipPatterns @('(?i)\b(AVX|YMM|XSAVE|TSC)\b')
    Assert-Condition $validReport.Success 'A complete x64 suite with supported-feature skips should pass.'
    Assert-Condition ($validReport.PassCount -eq 2 -and $validReport.SkipCount -eq 2) 'SKIP lines must not be counted as PASS.'
    Assert-Condition ($validReport.UnsupportedSkipCount -eq 2 -and $validReport.OtherSkipCount -eq 0) 'AVX/TSC skips must be identified separately.'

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

    $escape = [char]27
    $coloredLog = "${escape}[32m[KTEST] colored diagnostic: PASS${escape}[0m`n${escape}[33m[KTEST] colored skip: SKIP (optional)${escape}[0m`n${escape}[32m[KTEST] x64 kernel diagnostic suite: PASS${escape}[0m`n"
    $coloredReport = Get-KTestReport -Text $coloredLog -ExpectedSkipPatterns @('optional')
    Assert-Condition ($coloredReport.Success -and $coloredReport.PassCount -eq 1 -and $coloredReport.SkipCount -eq 1) `
        'ANSI-colored PASS/SKIP statuses must remain parseable by the x64 harness.'

    $arm64PassLog = @'
[KTEST] boot handoff validation: PASS
[KTEST] execution-context classification and dispatch restrictions: PASS
[KTEST] synthetic native trap classifier boundaries: PASS
[KTEST] source-aware interrupt allocation and completion policy: PASS
[KTEST] controlled breakpoint resumes only at the allowlisted instruction: PASS
[KTEST] ARM64 local timer PPI is core-owned and GIC SPI 48 remains registerable: PASS
[KTEST] exception/interrupt dispatch separation: PASS
[KTEST] persistent kernel idle and worker execution: PASS
[KTEST] AHCI completion interrupt: SKIP (AHCI not active)
[KTEST] ARM64 kernel diagnostic suite: PASS
'@
    $arm64PassLog = $arm64PassLog.Replace(
        '[KTEST] ARM64 kernel diagnostic suite: PASS',
        '[KTEST] serial polling receive capability, empty state, and input validation: PASS' + "`n" +
        '[KTEST] ARM64 kernel diagnostic suite: PASS')
    $arm64PassReport = Get-KTestReport -Text $arm64PassLog -SuiteName 'ARM64 kernel diagnostic suite' `
        -ExpectedSkipPatterns @('(?i)\bAHCI\b', '(?i)\bPL011 unavailable\b') -RequiredDiagnostics (@(
            '[KTEST] boot handoff validation: PASS', $executionContextDiagnostic,
            $persistentExecutionDiagnostic) + $arm64ExceptionDispatchDiagnostics + $arm64SerialReceiveDiagnostics)
    Assert-Condition $arm64PassReport.Success 'ARM64 suite PASS with a classified conditional storage SKIP should pass.'
    Assert-Condition ($arm64PassReport.SkipCount -eq 1 -and $arm64PassReport.ExpectedSkipLines.Count -eq 1) `
        'A conditional ARM64 storage SKIP must remain separate from PASS counts.'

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

    Write-Output 'B02/B09 harness self-tests passed: x64 and ARM64 PASS, FAIL, missing marker, timeout, completed-suite missing extended-state evidence, supported-feature/conditional SKIP classification, unexpected SKIP rejection, and expected-fatal mode.'
}

if ($SelfTest) {
    Invoke-SelfTest
    exit 0
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ([string]::IsNullOrWhiteSpace($ResultsDirectory)) {
    $ResultsDirectory = Join-Path $env:LOCALAPPDATA 'MyOSProj\KernelRegression'
}
if (-not (Test-Path -LiteralPath $ResultsDirectory -PathType Container)) {
    New-Item -ItemType Directory -Path $ResultsDirectory -Force | Out-Null
}
$ResultsDirectory = (Resolve-Path -LiteralPath $ResultsDirectory).Path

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
            -ExpectedFatalRegex $arm64ExpectedFatalRegex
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

$allowedX64Skips = @('(?i)\b(AVX|YMM|XSAVE|TSC)\b', '(?i)\bAHCI\b', '(?i)\bCOM1 unavailable\b')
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
                @($executionContextDiagnostic, $persistentExecutionDiagnostic) +
                    $schedulerStackDiagnostics + $x64ExceptionDispatchDiagnostics + $timedWaitDiagnostics +
                     $x64ExtendedStateDiagnostics + $x64SerialReceiveDiagnostics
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
    $report = Get-KTestReport -Text $serialText -ExpectedFatalRegex $expectedFatalRegex `
        -SuiteName 'x64 kernel diagnostic suite' -ExpectedSkipPatterns $allowedX64Skips `
        -RequiredDiagnostics $(if ($null -eq $expectedFatalRegex) {
            $x64RequiredDiagnostics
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
