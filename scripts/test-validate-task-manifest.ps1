[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$repositoryRoot = Split-Path -Parent $PSScriptRoot
$validatorPath = Join-Path $PSScriptRoot 'validate-task-manifest.ps1'
$sourceManifest = Get-Content -LiteralPath (Join-Path $repositoryRoot 'docs\task-manifest.json') -Raw | ConvertFrom-Json
$temporaryRoot = Join-Path ([IO.Path]::GetTempPath()) ("myos-manifest-tests-" + [guid]::NewGuid().ToString('N'))
$script:TestCount = 0

function New-ArchitectureStatus([string]$State)
{
    $verificationEvidence = [ordered]@{}
    foreach ($level in @('interface', 'implementation', 'build', 'synthetic', 'emulatorRuntime', 'physicalHardware', 'security', 'completeTask'))
    {
        $verificationEvidence[$level] = 'NOT_ASSESSED'
    }

    return [ordered]@{
        implementation = $State
        build = if ($State -eq 'VERIFIED') { 'PASS' } else { 'NOT_ASSESSED' }
        runtime = if ($State -eq 'VERIFIED') { 'PASS' } else { 'NOT_ASSESSED' }
        verificationEvidence = $verificationEvidence
    }
}

function New-Fixture
{
    $fixtureRoot = Join-Path $temporaryRoot ([guid]::NewGuid().ToString('N'))
    $docsRoot = Join-Path $fixtureRoot 'docs'
    $taskDocsRoot = Join-Path $docsRoot 'Tasks'
    New-Item -ItemType Directory -Path $taskDocsRoot -Force | Out-Null

    $provider = [ordered]@{
        id = 'P01'
        title = 'Fixture provider'
        file = 'Tasks/P01-provider.md'
        wave = 1
        status = 'VERIFIED'
        architectureScope = 'shared'
        requiredArchitectures = @('x64', 'ARM64')
        parityRequired = $true
        parityRelatedTasks = @()
        parityGaps = @()
        prerequisites = @()
        architectureStatus = [ordered]@{
            x64 = (New-ArchitectureStatus 'VERIFIED')
            ARM64 = (New-ArchitectureStatus 'VERIFIED')
        }
    }
    $consumer = [ordered]@{
        id = 'C01'
        title = 'Fixture consumer'
        file = 'Tasks/C01-consumer.md'
        wave = 2
        status = 'NOT_STARTED'
        architectureScope = 'shared'
        requiredArchitectures = @('x64', 'ARM64')
        parityRequired = $true
        parityRelatedTasks = @()
        parityGaps = @()
        prerequisites = @('P01')
        prerequisiteGates = @(
            [ordered]@{
                prerequisiteId = 'P01'
                type = 'capabilityEvidence'
                purpose = 'implementation'
                capabilityId = 'fixture.capability'
                architecture = 'ARM64'
                requiredEvidence = @('interface', 'implementation', 'build', 'emulatorRuntime', 'security')
            }
        )
        architectureStatus = [ordered]@{
            x64 = (New-ArchitectureStatus 'NOT_STARTED')
            ARM64 = (New-ArchitectureStatus 'NOT_STARTED')
        }
        implementationEligibility = [ordered]@{
            state = 'PENDING_REVIEW'
            reviewRequired = $true
            activationAuthorized = $false
        }
        activationPolicy = [ordered]@{
            state = 'DISABLED'
            eligibility = 'INELIGIBLE'
            requiredArchitectures = @('x64', 'ARM64')
            requiredEvidence = @('emulatorRuntime', 'security')
        }
    }

    $capabilityEvidence = [ordered]@{}
    $referenceKinds = [ordered]@{
        interface = 'code'
        implementation = 'code'
        build = 'build_record'
        synthetic = 'synthetic_test'
        emulatorRuntime = 'emulator_capture'
        physicalHardware = 'physical_capture'
        security = 'security_review'
        completeTask = 'task_record'
    }
    foreach ($level in $sourceManifest.verificationPolicy.evidenceLevels)
    {
        $capabilityEvidence[$level] = [ordered]@{ status = 'NOT_ASSESSED'; references = @() }
    }
    foreach ($level in @('interface', 'implementation', 'build', 'synthetic', 'emulatorRuntime', 'security'))
    {
        $capabilityEvidence[$level] = [ordered]@{
            status = 'PASS'
            references = @([ordered]@{ kind = $referenceKinds[$level]; path = 'docs/Tasks/P01-provider.md' })
        }
    }

    $capability = [ordered]@{
        id = 'fixture.capability'
        providerTaskId = 'P01'
        architecture = 'ARM64'
        evidence = $capabilityEvidence
        activation = [ordered]@{ state = 'DISABLED'; eligibility = 'INELIGIBLE'; requiredEvidence = @('security') }
    }
    $manifest = [ordered]@{
        baseline = $sourceManifest.baseline
        manifestSchemaVersion = $sourceManifest.manifestSchemaVersion
        parityPolicy = $sourceManifest.parityPolicy
        verificationPolicy = $sourceManifest.verificationPolicy
        tasks = @($provider, $consumer)
        capabilities = @($capability)
        deferredVerifications = @()
    }

    Set-Content -LiteralPath (Join-Path $taskDocsRoot 'P01-provider.md') -Value "# Fixture provider`n`n**Status:** VERIFIED`n" -Encoding utf8
    Set-Content -LiteralPath (Join-Path $taskDocsRoot 'C01-consumer.md') -Value "# Fixture consumer`n`n**Status:** NOT_STARTED`n" -Encoding utf8
    $indexPath = Join-Path $docsRoot 'TASK_INDEX.md'
    $indexLines = @(
        '| Wave | Task | Prerequisites | Status |',
        '|---:|---|---|---|',
        '| 1 | [P01 Fixture provider](Tasks/P01-provider.md) | — | VERIFIED |',
        '| 2 | [C01 Fixture consumer](Tasks/C01-consumer.md) | P01 | NOT_STARTED |'
    )
    Set-Content -LiteralPath $indexPath -Value $indexLines -Encoding utf8
    $manifestPath = Join-Path $docsRoot 'task-manifest.json'
    Save-FixtureManifest $manifestPath $manifest

    return [pscustomobject]@{
        Root = $fixtureRoot
        DocsRoot = $docsRoot
        ManifestPath = $manifestPath
        IndexPath = $indexPath
        Manifest = $manifest
        Provider = $provider
        Consumer = $consumer
        Capability = $capability
        IndexLines = $indexLines
    }
}

function Save-FixtureManifest([string]$Path, $Manifest)
{
    $Manifest | ConvertTo-Json -Depth 100 | Set-Content -LiteralPath $Path -Encoding utf8
}

function Set-ConsumerIndex([object[]]$Lines, $Consumer)
{
    $dependencies = if (@($Consumer.prerequisites).Count -eq 0) { '—' } else { @($Consumer.prerequisites) -join ', ' }
    $status = [string]$Consumer.status
    $wave = [int]$Consumer.wave
    $updated = @($Lines[0], $Lines[1], $Lines[2], "| $wave | [C01 Fixture consumer](Tasks/C01-consumer.md) | $dependencies | $status |")
    return $updated
}

function Invoke-Fixture([string]$Name, $Fixture, [bool]$ExpectSuccess, [string]$ExpectedText)
{
    Save-FixtureManifest $Fixture.ManifestPath $Fixture.Manifest
    $arguments = @(
        '-NoProfile',
        '-ExecutionPolicy', 'Bypass',
        '-File', $validatorPath,
        '-ManifestPath', $Fixture.ManifestPath,
        '-TaskIndexPath', $Fixture.IndexPath
    )
    $output = & (Get-Process -Id $PID).Path @arguments 2>&1 | Out-String
    $exitCode = $LASTEXITCODE
    $passed = if ($ExpectSuccess) { $exitCode -eq 0 } else { $exitCode -ne 0 }
    if (-not [string]::IsNullOrWhiteSpace($ExpectedText))
    {
        $passed = $passed -and $output.Contains($ExpectedText)
    }
    if (-not $passed)
    {
        throw "Self-test '$Name' failed (exit=$exitCode). Expected success=$ExpectSuccess and text '$ExpectedText'. Output:`n$output"
    }

    $script:TestCount++
    Write-Output "PASS $Name"
}

try
{
    New-Item -ItemType Directory -Path $temporaryRoot -Force | Out-Null

    $fixture = New-Fixture
    Invoke-Fixture 'unique IDs and repeated legitimate references' $fixture $true 'C01 implementation=PENDING_REVIEW; activation=INELIGIBLE/DISABLED; fullVerification=NOT_STARTED.'

    $fixture = New-Fixture
    $fixture.Consumer.implementationEligibility.state = 'ELIGIBLE'
    $fixture.Consumer.implementationEligibility.reviewRequired = $false
    Invoke-Fixture 'implementation eligible while activation remains disabled' $fixture $true 'C01 implementation=ELIGIBLE; activation=INELIGIBLE/DISABLED; fullVerification=NOT_STARTED.'

    $fixture = New-Fixture
    $duplicateProvider = $fixture.Provider | ConvertTo-Json -Depth 100 | ConvertFrom-Json
    $fixture.Manifest.tasks = @($fixture.Manifest.tasks) + @($duplicateProvider)
    Invoke-Fixture 'duplicate canonical task IDs' $fixture $false "Manifest contains duplicate task ID 'P01'."

    $fixture = New-Fixture
    $fixture.Consumer.prerequisites = @('P99')
    $fixture.IndexLines = Set-ConsumerIndex $fixture.IndexLines $fixture.Consumer
    Set-Content -LiteralPath $fixture.IndexPath -Value $fixture.IndexLines -Encoding utf8
    Invoke-Fixture 'missing prerequisite' $fixture $false "unresolved prerequisite 'P99'"

    $fixture = New-Fixture
    $fixture.Provider.architectureScope = 'exclusive'
    Invoke-Fixture 'invalid architecture scope' $fixture $false "invalid architectureScope 'exclusive'"

    $fixture = New-Fixture
    $fixture.Provider.architectureStatus.ARM64.build = 'BROKEN'
    Invoke-Fixture 'invalid architecture status' $fixture $false "invalid build/runtime status for 'ARM64'"

    $fixture = New-Fixture
    $fixture.Consumer.prerequisiteGates[0].capabilityId = 'unknown.capability'
    Invoke-Fixture 'invalid capability reference' $fixture $false "references unknown capability 'unknown.capability'"

    $fixture = New-Fixture
    $fixture.Consumer.prerequisiteGates[0].type = 'syntheticOnly'
    Invoke-Fixture 'invalid gate type' $fixture $false "invalid gate type 'syntheticOnly'"

    $fixture = New-Fixture
    $fixture.Consumer.prerequisiteGates[0].requiredEvidence = @()
    Invoke-Fixture 'missing gate evidence' $fixture $false 'invalid or empty requiredEvidence'

    $fixture = New-Fixture
    $fixture.Consumer.prerequisiteGates[0].architecture = 'x64'
    Invoke-Fixture 'wrong-architecture evidence' $fixture $false 'does not match the prerequisite provider and architecture'

    $fixture = New-Fixture
    $fixture.Consumer.prerequisiteGates[0].requiredEvidence = @('physicalHardware')
    Invoke-Fixture 'insufficient evidence level' $fixture $false 'implementation eligibility without all prerequisite gates passing'

    $fixture = New-Fixture
    $fixture.Provider.prerequisites = @('C01')
    $fixture.Consumer.wave = 3
    $fixture.IndexLines = @(
        '| Wave | Task | Prerequisites | Status |',
        '|---:|---|---|---|',
        '| 1 | [P01 Fixture provider](Tasks/P01-provider.md) | C01 | VERIFIED |',
        '| 3 | [C01 Fixture consumer](Tasks/C01-consumer.md) | P01 | NOT_STARTED |'
    )
    Set-Content -LiteralPath $fixture.IndexPath -Value $fixture.IndexLines -Encoding utf8
    Invoke-Fixture 'dependency cycle' $fixture $false 'contains a cycle'

    $fixture = New-Fixture
    $fixture.Provider.wave = 3
    $fixture.IndexLines[2] = '| 3 | [P01 Fixture provider](Tasks/P01-provider.md) | — | VERIFIED |'
    Set-Content -LiteralPath $fixture.IndexPath -Value $fixture.IndexLines -Encoding utf8
    Invoke-Fixture 'invalid prerequisite wave ordering' $fixture $false "later wave than task 'C01'"

    $fixture = New-Fixture
    $fixture.Provider.status = 'NOT_STARTED'
    $fixture.Provider.architectureStatus.x64.implementation = 'NOT_STARTED'
    $fixture.Provider.architectureStatus.ARM64.implementation = 'NOT_STARTED'
    $fixture.IndexLines[2] = '| 1 | [P01 Fixture provider](Tasks/P01-provider.md) | — | NOT_STARTED |'
    Set-Content -LiteralPath (Join-Path $fixture.DocsRoot 'Tasks\P01-provider.md') -Value "# Fixture provider`n`n**Status:** NOT_STARTED`n" -Encoding utf8
    Set-Content -LiteralPath $fixture.IndexPath -Value $fixture.IndexLines -Encoding utf8
    $fixture.Consumer.prerequisiteGates = @()
    Invoke-Fixture 'strict prerequisite failure' $fixture $false 'implementation eligibility without all prerequisite gates passing'

    $fixture = New-Fixture
    $fixture.Manifest.deferredVerifications = @([ordered]@{ recordId = 'D01'; verificationStatus = 'PASS' })
    Invoke-Fixture 'deferred verification cannot be PASS' $fixture $false "invalid or success-shaped verificationStatus 'PASS'"

    $fixture = New-Fixture
    $fixture.Consumer.activationPolicy.eligibility = 'ELIGIBLE'
    Invoke-Fixture 'activation eligibility requires full verification evidence' $fixture $false 'claims activation eligibility without VERIFIED status'

    $fixture = New-Fixture
    $fixture.Capability.activation.eligibility = 'ELIGIBLE'
    $fixture.Capability.activation.state = 'ENABLED'
    $fixture.Capability.activation.requiredEvidence = @('synthetic', 'security')
    Invoke-Fixture 'synthetic evidence cannot activate a capability' $fixture $false 'applicable runtime/security evidence passing'

    $fixture = New-Fixture
    $fixture.Capability.evidence.completeTask = [ordered]@{
        status = 'PASS'
        references = @([ordered]@{ kind = 'task_record'; path = 'docs/Tasks/P01-provider.md' })
    }
    $fixture.Provider.status = 'NOT_STARTED'
    $fixture.Provider.architectureStatus.x64.implementation = 'NOT_STARTED'
    $fixture.Provider.architectureStatus.ARM64.implementation = 'NOT_STARTED'
    $fixture.IndexLines[2] = '| 1 | [P01 Fixture provider](Tasks/P01-provider.md) | — | NOT_STARTED |'
    Set-Content -LiteralPath (Join-Path $fixture.DocsRoot 'Tasks\P01-provider.md') -Value "# Fixture provider`n`n**Status:** NOT_STARTED`n" -Encoding utf8
    Set-Content -LiteralPath $fixture.IndexPath -Value $fixture.IndexLines -Encoding utf8
    Invoke-Fixture 'unsupported complete-task promotion' $fixture $false 'promotes completeTask evidence beyond provider task status'

    Write-Output "Manifest validator self-tests passed: $script:TestCount cases."
}
finally
{
    if (Test-Path -LiteralPath $temporaryRoot)
    {
        Remove-Item -LiteralPath $temporaryRoot -Recurse -Force
    }
}
