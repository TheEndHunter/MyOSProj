[CmdletBinding()]
param(
    [string]$ManifestPath = (Join-Path $PSScriptRoot '..\docs\task-manifest.json'),
    [string]$TaskIndexPath = (Join-Path $PSScriptRoot '..\docs\TASK_INDEX.md'),
    [string[]]$TaskId = @()
)

$ErrorActionPreference = 'Stop'

function Add-ValidationError([string]$Message)
{
    if (-not $script:ValidationErrors.Contains($Message))
    {
        $script:ValidationErrors.Add($Message)
    }
}

function Resolve-RepositoryPath([string]$Path, [string]$RepositoryRoot)
{
    if ([string]::IsNullOrWhiteSpace($Path) -or [IO.Path]::IsPathRooted($Path))
    {
        return $null
    }

    $candidate = [IO.Path]::GetFullPath((Join-Path $RepositoryRoot ($Path.Replace('/', '\'))))
    $rootPrefix = [IO.Path]::GetFullPath($RepositoryRoot).TrimEnd('\') + '\'
    if (-not $candidate.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase))
    {
        return $null
    }

    return $candidate
}

function Get-TaskIndexRecords([string[]]$Lines)
{
    $records = @{}
    $pattern = '^\|\s*(?<wave>\d+)\s*\|\s*\[(?<id>[A-Za-z0-9-]+)\s+[^]]*\]\((?<path>Tasks/[^)#]+\.md)(?:#[^)]*)?\)\s*\|\s*(?<dependencies>[^|]*)\|\s*(?<status>[^|]*)\|'

    foreach ($line in $Lines)
    {
        if ($line -notmatch $pattern)
        {
            continue
        }

        $id = $Matches.id
        $wave = [int]$Matches.wave
        $path = $Matches.path
        $dependenciesText = $Matches.dependencies.Trim()
        $status = $Matches.status.Trim()
        if ($records.ContainsKey($id))
        {
            Add-ValidationError "TASK_INDEX.md contains duplicate task ID '$id'."
            continue
        }

        $dependencies = @()
        if ($dependenciesText -notmatch '^(—|–|-)$')
        {
            $dependencies = @($dependenciesText.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne '' })
        }

        $records[$id] = [pscustomobject]@{
            Id = $id
            Wave = $wave
            Path = $path
            Dependencies = $dependencies
            Status = $status
        }
    }

    return $records
}

function Test-TaskDocumentVerified([string]$TaskIdValue, $IndexRecords, [string]$DocsRoot)
{
    if (-not $IndexRecords.ContainsKey($TaskIdValue))
    {
        return $false
    }

    $record = $IndexRecords[$TaskIdValue]
    if ($record.Status -notmatch '(?i)\bVERIFIED\b')
    {
        return $false
    }

    $taskPath = Join-Path $DocsRoot ($record.Path.Replace('/', '\'))
    if (-not (Test-Path -LiteralPath $taskPath -PathType Leaf))
    {
        return $false
    }

    $text = Get-Content -LiteralPath $taskPath -Raw
    return $text -match '(?is)\*\*Status:\*\*[^\r\n]*\bVERIFIED\b'
}

function Get-TaskStatus([string]$TaskIdValue, $Task, $IndexRecords, [string]$DocsRoot)
{
    if ($null -ne $Task)
    {
        return [string]$Task.status
    }

    if (Test-TaskDocumentVerified $TaskIdValue $IndexRecords $DocsRoot)
    {
        return 'VERIFIED'
    }

    if ($IndexRecords.ContainsKey($TaskIdValue))
    {
        return $IndexRecords[$TaskIdValue].Status
    }

    return 'UNRESOLVED'
}

function Test-RequiredEvidence($Capability, [string[]]$Levels)
{
    if ($null -eq $Capability -or $null -eq $Capability.evidence)
    {
        return $false
    }

    foreach ($level in $Levels)
    {
        $evidenceProperty = $Capability.evidence.PSObject.Properties[$level]
        if ($null -eq $evidenceProperty -or $evidenceProperty.Value.status -ne 'PASS')
        {
            return $false
        }
    }

    return $true
}

function Test-ActivationEvidenceRequirements([string[]]$Levels)
{
    return 'security' -in $Levels -and
        (@('emulatorRuntime', 'physicalHardware') | Where-Object { $_ -in $Levels }).Count -gt 0 -and
        @($Levels | Where-Object { $_ -notin $evidenceLevels }).Count -eq 0
}

function Test-ArchitectureEvidence($Task, [string]$Architecture, [string[]]$Levels)
{
    if ($null -eq $Task -or $null -eq $Task.architectureStatus)
    {
        return $false
    }

    $architectureRecord = $Task.architectureStatus.PSObject.Properties[$Architecture]
    if ($null -eq $architectureRecord)
    {
        return $false
    }
    if ($null -eq $architectureRecord.Value.verificationEvidence)
    {
        return $false
    }

    foreach ($level in $Levels)
    {
        $evidenceProperty = $architectureRecord.Value.verificationEvidence.PSObject.Properties[$level]
        if ($null -eq $evidenceProperty -or $evidenceProperty.Value -ne 'PASS')
        {
            return $false
        }
    }

    return $true
}

$script:ValidationErrors = New-Object 'System.Collections.Generic.List[string]'
$manifestResolved = Resolve-Path -LiteralPath $ManifestPath
$indexResolved = Resolve-Path -LiteralPath $TaskIndexPath
$docsRoot = Split-Path -Parent $manifestResolved.Path
$repositoryRoot = Split-Path -Parent $docsRoot
$manifest = Get-Content -LiteralPath $manifestResolved.Path -Raw | ConvertFrom-Json
$indexLines = Get-Content -LiteralPath $indexResolved.Path
$indexRecords = Get-TaskIndexRecords $indexLines
$tasks = @($manifest.tasks)
$taskById = @{}
$taskIds = @{}

if ($null -eq $manifest.tasks -or $tasks.Count -eq 0)
{
    Add-ValidationError 'Manifest must contain a non-empty tasks array.'
}

foreach ($task in $tasks)
{
    $id = [string]$task.id
    if ([string]::IsNullOrWhiteSpace($id))
    {
        Add-ValidationError 'A manifest task has no ID.'
        continue
    }

    if ($taskIds.ContainsKey($id))
    {
        Add-ValidationError "Manifest contains duplicate task ID '$id'."
        continue
    }

    $taskIds[$id] = $true
    $taskById[$id] = $task
}

$policy = $manifest.verificationPolicy
$validGateTypes = @('completeTask', 'capabilityEvidence')
$validGatePurposes = @($policy.gatePurposes)
$validDeferredVerificationStatuses = @($policy.deferredVerificationStatuses)
$evidenceLevels = @('interface', 'implementation', 'build', 'synthetic', 'emulatorRuntime', 'physicalHardware', 'security', 'completeTask')
$evidenceStates = @('PASS', 'PARTIAL', 'FAIL', 'BLOCKED', 'NOT_ASSESSED', 'NOT_REQUIRED', 'SKIP_UNSUPPORTED_HARDWARE', 'SKIP_ARCHITECTURE_EXCLUSIVE', 'IMPLEMENTED_UNVALIDATED')
$validTaskStatuses = @('VERIFIED', 'VERIFICATION_REQUIRED', 'NOT_STARTED')
$validScopes = @($manifest.parityPolicy.scopeDefinitions.PSObject.Properties.Name)
$validArchitectures = @($manifest.parityPolicy.primaryArchitectures) + @($manifest.parityPolicy.otherArchitectures)
$validImplementationStates = @($manifest.parityPolicy.statusDefinitions.implementation)
$validBuildRuntimeStates = @($manifest.parityPolicy.statusDefinitions.buildAndRuntime)
$validEvidenceKinds = @('code', 'task_record', 'build_record', 'synthetic_test', 'emulator_capture', 'physical_capture', 'security_review')
$capabilityById = @{}

foreach ($task in $tasks)
{
    if ($task.status -notin $validTaskStatuses)
    {
        Add-ValidationError "Task '$($task.id)' has invalid task status '$($task.status)'."
    }

    if ($task.architectureScope -notin $validScopes)
    {
        Add-ValidationError "Task '$($task.id)' has invalid architectureScope '$($task.architectureScope)'."
    }

    $requiredArchitectures = @()
    if ($null -ne $task.requiredArchitectures) { $requiredArchitectures = @($task.requiredArchitectures) }
    foreach ($architecture in $requiredArchitectures)
    {
        if ($architecture -notin $validArchitectures)
        {
            Add-ValidationError "Task '$($task.id)' requires unknown architecture '$architecture'."
        }

    $taskFile = [string]$task.file
    $resolvedTaskFile = Resolve-RepositoryPath ("docs/$taskFile") $repositoryRoot
    if ($null -eq $resolvedTaskFile -or -not (Test-Path -LiteralPath $resolvedTaskFile -PathType Leaf) -or
        [IO.Path]::GetFileName($taskFile) -notlike "$($task.id)-*.md")
    {
        Add-ValidationError "Task '$($task.id)' has a missing, unsafe or mismatched task document '$taskFile'."
    }

    if (-not $indexRecords.ContainsKey([string]$task.id))
    {
        Add-ValidationError "Task '$($task.id)' is missing from TASK_INDEX.md."
    }
    else
    {
        $indexRecord = $indexRecords[[string]$task.id]
        if ($indexRecord.Path -ne $taskFile -or [int]$indexRecord.Wave -ne [int]$task.wave)
        {
            Add-ValidationError "Task '$($task.id)' document or wave differs between the manifest and TASK_INDEX.md."
        }
        $manifestDependencies = @($task.prerequisites | ForEach-Object { [string]$_ } | Sort-Object -Unique)
        $indexDependencies = @($indexRecord.Dependencies | ForEach-Object { [string]$_ } | Sort-Object -Unique)
        if (Compare-Object $manifestDependencies $indexDependencies)
        {
            Add-ValidationError "Task '$($task.id)' prerequisites differ between the manifest and TASK_INDEX.md."
        }
    }
    }

foreach ($taskIdValue in $taskIds.Keys)
{
    if (-not $indexRecords.ContainsKey($taskIdValue))
    {
        Add-ValidationError "Manifest task '$taskIdValue' is missing from TASK_INDEX.md."
    }
}
foreach ($taskIdValue in $indexRecords.Keys)
{
    if (-not $taskIds.ContainsKey($taskIdValue))
    {
        Add-ValidationError "Indexed task '$taskIdValue' is missing from the canonical manifest task array."
    }
}

    if ($task.wave -isnot [int] -and $task.wave -isnot [long])
    {
        Add-ValidationError "Task '$($task.id)' has no numeric wave."
    }
}

foreach ($capability in @($manifest.capabilities))
{
    $capabilityId = [string]$capability.id
    if ([string]::IsNullOrWhiteSpace($capabilityId) -or $capabilityById.ContainsKey($capabilityId))
    {
        Add-ValidationError "Capability ID '$capabilityId' is missing or duplicated."
        continue
    }

    $capabilityById[$capabilityId] = $capability
    if (-not $taskById.ContainsKey([string]$capability.providerTaskId))
    {
        Add-ValidationError "Capability '$capabilityId' has unknown provider task '$($capability.providerTaskId)'."
    }
    if ($capability.architecture -notin $validArchitectures)
    {
        Add-ValidationError "Capability '$capabilityId' has unknown architecture '$($capability.architecture)'."
    }

    foreach ($level in $evidenceLevels)
    {
        $evidenceProperty = $capability.evidence.PSObject.Properties[$level]
        if ($null -eq $evidenceProperty)
        {
            Add-ValidationError "Capability '$capabilityId' is missing evidence level '$level'."
            continue
        }

        $evidence = $evidenceProperty.Value
        if ($evidence.status -notin $evidenceStates)
        {
            Add-ValidationError "Capability '$capabilityId' has invalid '$level' evidence status '$($evidence.status)'."
        }

        foreach ($reference in @($evidence.references))
        {
            if ($reference.kind -notin $validEvidenceKinds)
            {
                Add-ValidationError "Capability '$capabilityId' has invalid evidence reference kind '$($reference.kind)'."
            }
            $referencePath = Resolve-RepositoryPath ([string]$reference.path) $repositoryRoot
            if ($null -eq $referencePath -or -not (Test-Path -LiteralPath $referencePath -PathType Leaf))
            {
                Add-ValidationError "Capability '$capabilityId' references missing or unsafe evidence path '$($reference.path)'."
            }
        }

        if ($evidence.status -eq 'PASS')
        {
            $compatibleKinds = switch ($level)
            {
                'interface' { @('code', 'task_record') }
                'implementation' { @('code', 'task_record') }
                'build' { @('build_record') }
                'synthetic' { @('synthetic_test') }
                'emulatorRuntime' { @('emulator_capture') }
                'physicalHardware' { @('physical_capture') }
                'security' { @('security_review') }
                'completeTask' { @('task_record') }
            }
            $matchingReferences = @($evidence.references | Where-Object { $_.kind -in $compatibleKinds })
            if ($matchingReferences.Count -eq 0)
            {
                Add-ValidationError "Capability '$capabilityId' claims '$level' PASS without a level-appropriate evidence reference."
            }
        }
    }

    if ($capability.evidence.completeTask.status -eq 'PASS' -and
        $taskById.ContainsKey([string]$capability.providerTaskId) -and
        $taskById[[string]$capability.providerTaskId].status -ne 'VERIFIED')
    {
        Add-ValidationError "Capability '$capabilityId' promotes completeTask evidence beyond provider task status."
    }

    if ($capability.activation.state -notin @('DISABLED', 'ENABLED') -or
        $capability.activation.eligibility -notin @('NOT_ASSESSED', 'INELIGIBLE', 'ELIGIBLE'))
    {
        Add-ValidationError "Capability '$capabilityId' has invalid activation state or eligibility."
    }
    if ($capability.activation.eligibility -eq 'ELIGIBLE')
    {
        $requiredActivationEvidence = @($capability.activation.requiredEvidence)
        $providerTask = $taskById[[string]$capability.providerTaskId]
        if (-not (Test-ActivationEvidenceRequirements $requiredActivationEvidence) -or
            $null -eq $providerTask -or $providerTask.status -ne 'VERIFIED' -or
            -not (Test-RequiredEvidence $capability $requiredActivationEvidence))
        {
            Add-ValidationError "Capability '$capabilityId' claims activation eligibility without VERIFIED provider status and applicable runtime/security evidence passing."
        }
    }
    if ($capability.activation.state -eq 'ENABLED')
    {
        $requiredActivationEvidence = @($capability.activation.requiredEvidence)
        $providerTask = $taskById[[string]$capability.providerTaskId]
        if ($capability.activation.eligibility -ne 'ELIGIBLE' -or
            -not (Test-ActivationEvidenceRequirements $requiredActivationEvidence) -or
            $null -eq $providerTask -or $providerTask.status -ne 'VERIFIED' -or
            -not (Test-RequiredEvidence $capability $requiredActivationEvidence))
        {
            Add-ValidationError "Capability '$capabilityId' is enabled without VERIFIED provider status and applicable runtime/security evidence passing."
        }
    }
}

$recordIds = @{}
foreach ($record in @($manifest.deferredVerifications))
{
    $recordId = [string]$record.recordId
    if ([string]::IsNullOrWhiteSpace($recordId) -or $recordIds.ContainsKey($recordId))
    {
        Add-ValidationError "Deferred verification record ID '$recordId' is missing or duplicated."
        continue
    }
    $recordIds[$recordId] = $true

    if (-not $taskById.ContainsKey([string]$record.taskId) -or
        -not $capabilityById.ContainsKey([string]$record.capabilityId))
    {
        Add-ValidationError "Deferred record '$recordId' references an unknown task or capability."
    }
    else
    {
        $recordCapability = $capabilityById[[string]$record.capabilityId]
        if ($recordCapability.providerTaskId -ne $record.taskId -or
            $recordCapability.architecture -ne $record.architecture)
        {
            Add-ValidationError "Deferred record '$recordId' does not match its capability provider and architecture."
        }
    }
    if ($record.architecture -notin $validArchitectures)
    {
        Add-ValidationError "Deferred record '$recordId' has invalid architecture '$($record.architecture)'."
    }
    if ($record.currentImplementationStatus -notin $validImplementationStates)
    {
        Add-ValidationError "Deferred record '$recordId' has invalid current implementation status '$($record.currentImplementationStatus)'."
    }
    if ($record.verificationStatus -notin $validDeferredVerificationStatuses)
    {
        Add-ValidationError "Deferred record '$recordId' has invalid or success-shaped verificationStatus '$($record.verificationStatus)'."
    }
    if ([string]::IsNullOrWhiteSpace([string]$record.reasonUnavailable) -or
        [string]::IsNullOrWhiteSpace([string]$record.requiredTestEnvironment) -or
        @($record.missingEvidence).Count -eq 0 -or
        @($record.missingEvidenceLevels).Count -eq 0 -or
        @($record.acceptanceCriteria).Count -eq 0 -or
        @($record.affectedDependentFunctionality).Count -eq 0 -or
        @($record.activationRestrictions).Count -eq 0 -or
        [string]::IsNullOrWhiteSpace([string]$record.followUp.status))
    {
        Add-ValidationError "Deferred record '$recordId' is missing required environment, missing evidence, criteria, dependency, activation or follow-up detail."
    }

    $recordCapability = $null
    if ($capabilityById.ContainsKey([string]$record.capabilityId))
    {
        $recordCapability = $capabilityById[[string]$record.capabilityId]
    }
    foreach ($level in @($record.missingEvidenceLevels))
    {
        if ($level -notin $evidenceLevels)
        {
            Add-ValidationError "Deferred record '$recordId' names invalid missing-evidence level '$level'."
        }
        elseif ($null -ne $recordCapability -and $recordCapability.evidence.$level.status -eq 'PASS')
        {
            Add-ValidationError "Deferred record '$recordId' still marks '$level' as missing although capability evidence is PASS."
        }
    }

    $owningTask = $taskById[[string]$record.taskId]
    if ($null -ne $owningTask)
    {
        $taskPath = Resolve-RepositoryPath (Join-Path 'docs' ([string]$owningTask.file)) $repositoryRoot
        if ($null -eq $taskPath -or -not (Test-Path -LiteralPath $taskPath -PathType Leaf))
        {
            Add-ValidationError "Deferred record '$recordId' has no owning task document."
        }
        else
        {
            $taskText = Get-Content -LiteralPath $taskPath -Raw
            if ([string]::IsNullOrWhiteSpace([string]$record.acceptanceCriteriaRef) -or
                $taskText -notmatch [regex]::Escape([string]$record.acceptanceCriteriaRef))
            {
                Add-ValidationError "Deferred record '$recordId' acceptance reference is absent from its task document."
            }
        }
    }

    foreach ($evidence in @($record.existingEvidence))
    {
        if ($evidence.level -notin $evidenceLevels -or $evidence.status -notin $evidenceStates)
        {
            Add-ValidationError "Deferred record '$recordId' has an invalid existing-evidence level or status."
        }
        $evidencePath = Resolve-RepositoryPath ([string]$evidence.reference) $repositoryRoot
        if ($null -eq $evidencePath -or -not (Test-Path -LiteralPath $evidencePath -PathType Leaf))
        {
            Add-ValidationError "Deferred record '$recordId' references missing evidence '$($evidence.reference)'."
        }
    }
}

$allTaskIds = @{}
foreach ($id in $taskById.Keys) { $allTaskIds[$id] = $true }
foreach ($id in $indexRecords.Keys) { $allTaskIds[$id] = $true }
$dependenciesById = @{}
$wavesById = @{}
foreach ($id in $allTaskIds.Keys)
{
    if ($taskById.ContainsKey($id))
    {
        $dependenciesById[$id] = @($taskById[$id].prerequisites)
        $wavesById[$id] = [int]$taskById[$id].wave
    }
    else
    {
        $dependenciesById[$id] = @($indexRecords[$id].Dependencies)
        $wavesById[$id] = [int]$indexRecords[$id].Wave
    }
}

$dependents = @{}
$remainingPrerequisites = @{}
foreach ($id in $allTaskIds.Keys)
{
    $dependents[$id] = New-Object 'System.Collections.Generic.List[string]'
    $remainingPrerequisites[$id] = 0
}

foreach ($id in $dependenciesById.Keys)
{
    $seenPrerequisites = @{}
    foreach ($prerequisiteId in @($dependenciesById[$id]))
    {
        if ([string]::IsNullOrWhiteSpace([string]$prerequisiteId)) { continue }
        if ($seenPrerequisites.ContainsKey([string]$prerequisiteId))
        {
            Add-ValidationError "Task '$id' contains duplicate prerequisite '$prerequisiteId'."
            continue
        }
        $seenPrerequisites[[string]$prerequisiteId] = $true

        if (-not $allTaskIds.ContainsKey([string]$prerequisiteId))
        {
            Add-ValidationError "Task '$id' has unresolved prerequisite '$prerequisiteId'."
            continue
        }

        if ($wavesById[[string]$prerequisiteId] -gt $wavesById[$id])
        {
            Add-ValidationError "Prerequisite '$prerequisiteId' is in a later wave than task '$id'."
        }

        if (-not $taskById.ContainsKey([string]$prerequisiteId))
        {
            $indexRecord = $indexRecords[[string]$prerequisiteId]
            $indexTaskPath = Join-Path $docsRoot ($indexRecord.Path.Replace('/', '\'))
            if (-not (Test-Path -LiteralPath $indexTaskPath -PathType Leaf) -or
                [IO.Path]::GetFileName($indexTaskPath) -notlike "$prerequisiteId-*.md")
            {
                Add-ValidationError "External prerequisite '$prerequisiteId' has no matching indexed task document."
            }
        }

        $dependents[[string]$prerequisiteId].Add([string]$id)
        $remainingPrerequisites[$id]++
    }
}

$ready = New-Object 'System.Collections.Generic.Queue[string]'
foreach ($id in $allTaskIds.Keys)
{
    if ($remainingPrerequisites[$id] -eq 0) { $ready.Enqueue([string]$id) }
}
$visitedCount = 0
while ($ready.Count -gt 0)
{
    $id = $ready.Dequeue()
    $visitedCount++
    foreach ($dependentId in $dependents[$id])
    {
        $remainingPrerequisites[$dependentId]--
        if ($remainingPrerequisites[$dependentId] -eq 0) { $ready.Enqueue($dependentId) }
    }
}
if ($visitedCount -ne $allTaskIds.Count)
{
    Add-ValidationError 'The combined manifest/TASK_INDEX prerequisite graph contains a cycle.'
}

foreach ($task in $tasks)
{
    $declaredPrerequisites = @($task.prerequisites)
    $gateByPrerequisite = @{}
    $taskGates = @()
    if ($null -ne $task.prerequisiteGates) { $taskGates = @($task.prerequisiteGates) }
    foreach ($gate in $taskGates)
    {
        $prerequisiteId = [string]$gate.prerequisiteId
        if ($prerequisiteId -notin $declaredPrerequisites)
        {
            Add-ValidationError "Task '$($task.id)' gates '$prerequisiteId', which is not an existing prerequisite edge."
        }
        if ($gateByPrerequisite.ContainsKey($prerequisiteId))
        {
            Add-ValidationError "Task '$($task.id)' has duplicate gates for prerequisite '$prerequisiteId'."
        }
        $gateByPrerequisite[$prerequisiteId] = $gate
        if ($gate.type -notin $validGateTypes)
        {
            Add-ValidationError "Task '$($task.id)' has invalid gate type '$($gate.type)'."
            continue
        }

        if ($gate.type -eq 'completeTask')
        {
            if ($gate.requiredStatus -ne 'VERIFIED')
            {
                Add-ValidationError "Task '$($task.id)' completeTask gate for '$prerequisiteId' must require VERIFIED."
            }
        }
        else
        {
            $capabilityId = [string]$gate.capabilityId
            if (-not $capabilityById.ContainsKey($capabilityId))
            {
                Add-ValidationError "Task '$($task.id)' references unknown capability '$capabilityId'."
                continue
            }
            $capability = $capabilityById[$capabilityId]
            if ($capability.providerTaskId -ne $prerequisiteId -or
                $capability.architecture -ne $gate.architecture)
            {
                Add-ValidationError "Task '$($task.id)' gate '$capabilityId' does not match the prerequisite provider and architecture."
            }
            if (@($gate.requiredEvidence).Count -eq 0 -or
                @($gate.requiredEvidence | Where-Object { $_ -notin $evidenceLevels }).Count -gt 0)
            {
                Add-ValidationError "Task '$($task.id)' capability gate '$capabilityId' has invalid or empty requiredEvidence."
            }
        }

        $gateArchitectures = @()
        if ($null -ne $gate.architectures) { $gateArchitectures = @($gate.architectures) }
        foreach ($architecture in $gateArchitectures)
        {
            if ($architecture -notin $validArchitectures)
            {
                Add-ValidationError "Task '$($task.id)' gate for '$prerequisiteId' names invalid architecture '$architecture'."
            }
        }

    if ($gate.purpose -notin $validGatePurposes)
    {
        Add-ValidationError "Task '$($task.id)' gate for '$prerequisiteId' has invalid purpose '$($gate.purpose)'."
    }
    }

    if ($null -ne $task.architectureStatus)
    {
        foreach ($architectureProperty in $task.architectureStatus.PSObject.Properties)
        {
            $architecture = [string]$architectureProperty.Name
            $architectureRecord = $architectureProperty.Value
            if ($architecture -notin $validArchitectures)
            {
                Add-ValidationError "Task '$($task.id)' has unknown architectureStatus key '$architecture'."
            }
            if ($architectureRecord.implementation -notin $validImplementationStates)
            {
                Add-ValidationError "Task '$($task.id)' has invalid implementation status for '$architecture'."
            }
            if ($architectureRecord.build -notin $validBuildRuntimeStates -or
                $architectureRecord.runtime -notin $validBuildRuntimeStates)
            {
                Add-ValidationError "Task '$($task.id)' has invalid build/runtime status for '$architecture'."
            }
        }
    }

    $requiredArchitectures = @()
    if ($null -ne $task.requiredArchitectures) { $requiredArchitectures = @($task.requiredArchitectures) }
    foreach ($architecture in $requiredArchitectures)
    {
        if ($null -eq $task.architectureStatus)
        {
            Add-ValidationError "Task '$($task.id)' is missing architectureStatus for required architecture '$architecture'."
            continue
        }

        $architectureRecord = $task.architectureStatus.PSObject.Properties[$architecture]
        if ($null -eq $architectureRecord)
        {
            Add-ValidationError "Task '$($task.id)' is missing architectureStatus for required architecture '$architecture'."
            continue
        }
        if ($null -ne $architectureRecord.Value.verificationEvidence)
        {
            $verificationEvidence = $architectureRecord.Value.verificationEvidence
            if ($verificationEvidence.completeTask -eq 'PASS' -and $task.status -ne 'VERIFIED')
            {
                Add-ValidationError "Task '$($task.id)' promotes completeTask evidence for '$architecture' beyond task status '$($task.status)'."
            }
            if ($verificationEvidence.implementation -eq 'PASS' -and
                $architectureRecord.Value.implementation -notin @('IMPLEMENTED', 'VERIFIED'))
            {
                Add-ValidationError "Task '$($task.id)' promotes implementation evidence for '$architecture' beyond its implementation status."
            }
            if ($verificationEvidence.build -eq 'PASS' -and $architectureRecord.Value.build -ne 'PASS')
            {
                Add-ValidationError "Task '$($task.id)' promotes build evidence for '$architecture' beyond its build status."
            }
            if ($verificationEvidence.emulatorRuntime -eq 'PASS' -and $architectureRecord.Value.runtime -ne 'PASS')
            {
                Add-ValidationError "Task '$($task.id)' promotes emulatorRuntime evidence for '$architecture' beyond its runtime status."
            }

            foreach ($level in $evidenceLevels)
            {
                $evidenceProperty = $architectureRecord.Value.verificationEvidence.PSObject.Properties[$level]
                if ($null -ne $evidenceProperty -and $evidenceProperty.Value -notin $evidenceStates)
                {
                    Add-ValidationError "Task '$($task.id)' has invalid '$level' verificationEvidence for '$architecture'."
                }
            }
        }
    }

    if ($null -ne $task.implementationEligibility -and
        $task.implementationEligibility.state -notin @('NOT_ASSESSED', 'BLOCKED', 'PENDING_REVIEW', 'ELIGIBLE'))
    {
        Add-ValidationError "Task '$($task.id)' has invalid implementationEligibility state."
    }

    if ($null -ne $task.activationPolicy)
    {
        if ($task.activationPolicy.state -notin @('DISABLED', 'ENABLED') -or
            $task.activationPolicy.eligibility -notin @('NOT_ASSESSED', 'INELIGIBLE', 'ELIGIBLE'))
        {
            Add-ValidationError "Task '$($task.id)' has invalid activation state or eligibility."
        }
        $requiredEvidence = @($task.activationPolicy.requiredEvidence)
        if (@($requiredEvidence | Where-Object { $_ -notin $evidenceLevels }).Count -gt 0)
        {
            Add-ValidationError "Task '$($task.id)' has invalid activation evidence requirements."
        }
        $activationArchitectures = @($task.activationPolicy.requiredArchitectures)
        foreach ($architecture in $activationArchitectures)
        {
            if ($architecture -notin $validArchitectures)
            {
                Add-ValidationError "Task '$($task.id)' has invalid activation architecture '$architecture'."
            }
        }
        if ($task.activationPolicy.eligibility -eq 'ELIGIBLE')
        {
            if ($task.status -ne 'VERIFIED' -or -not (Test-ActivationEvidenceRequirements $requiredEvidence))
            {
                Add-ValidationError "Task '$($task.id)' claims activation eligibility without VERIFIED status and runtime/security evidence requirements."
            }
            foreach ($architecture in $activationArchitectures)
            {
                if (-not (Test-ArchitectureEvidence $task $architecture $requiredEvidence))
                {
                    Add-ValidationError "Task '$($task.id)' claims activation eligibility without passing evidence for '$architecture'."
                }
            }
        }
        if ($task.activationPolicy.state -eq 'ENABLED')
        {
            if ($task.status -ne 'VERIFIED' -or
                $task.activationPolicy.eligibility -ne 'ELIGIBLE' -or
                -not (Test-ActivationEvidenceRequirements $requiredEvidence))
            {
                Add-ValidationError "Task '$($task.id)' is activated without VERIFIED status and runtime/security evidence gates."
            }
            foreach ($architecture in @($task.activationPolicy.requiredArchitectures))
            {
                if (-not (Test-ArchitectureEvidence $task $architecture $requiredEvidence))
                {
                    Add-ValidationError "Task '$($task.id)' is activated without passing evidence for '$architecture'."
                }
            }
        }
    }
}

$gateResults = New-Object 'System.Collections.Generic.List[object]'
$evaluationTaskIds = New-Object 'System.Collections.Generic.List[string]'
foreach ($requestedTaskId in $TaskId)
{
    if (-not $evaluationTaskIds.Contains($requestedTaskId)) { $evaluationTaskIds.Add($requestedTaskId) }
}
foreach ($task in $tasks)
{
    if ($null -ne $task.implementationEligibility -and
        -not $evaluationTaskIds.Contains([string]$task.id))
    {
        $evaluationTaskIds.Add([string]$task.id)
    }
}

foreach ($selectedTaskId in $evaluationTaskIds)
{
    if (-not $taskById.ContainsKey($selectedTaskId))
    {
        Add-ValidationError "Requested gate-evaluation task '$selectedTaskId' is not in the manifest."
        continue
    }

    $selectedTask = $taskById[$selectedTaskId]
    $selectedGates = @($selectedTask.prerequisiteGates)
    foreach ($prerequisiteId in @($selectedTask.prerequisites))
    {
        $gate = $selectedGates | Where-Object prerequisiteId -eq $prerequisiteId | Select-Object -First 1
        if ($null -eq $gate)
        {
            $gate = [pscustomobject]@{ prerequisiteId = $prerequisiteId; type = 'completeTask'; purpose = 'implementation'; requiredStatus = 'VERIFIED'; architectures = @() }
        }

        $passed = $false
        $details = ''
        if ($gate.type -eq 'completeTask')
        {
            $dependency = $null
            if ($taskById.ContainsKey($prerequisiteId)) { $dependency = $taskById[$prerequisiteId] }
            $status = Get-TaskStatus $prerequisiteId $dependency $indexRecords $docsRoot
            $passed = $status -eq $gate.requiredStatus -and $gate.purpose -eq 'implementation'
            foreach ($architecture in @($gate.architectures))
            {
                if ($null -ne $dependency)
                {
                    $archRecord = $null
                    if ($null -ne $dependency.architectureStatus)
                    {
                        $archRecord = $dependency.architectureStatus.PSObject.Properties[$architecture]
                    }
                    if ($null -eq $archRecord -or
                        $archRecord.Value.implementation -notin @('IMPLEMENTED', 'VERIFIED', 'NOT_REQUIRED_FOR_TASK') -or
                        $archRecord.Value.build -notin @('PASS', 'NOT_REQUIRED') -or
                        $archRecord.Value.runtime -notin @('PASS', 'NOT_REQUIRED', 'SKIP_UNSUPPORTED_HARDWARE', 'SKIP_ARCHITECTURE_EXCLUSIVE'))
                    {
                        $passed = $false
                    }
                }
                elseif ($indexRecords.ContainsKey($prerequisiteId))
                {
                    $doc = Get-Content -LiteralPath (Join-Path $docsRoot ($indexRecords[$prerequisiteId].Path.Replace('/', '\'))) -Raw
                    if ($doc -notmatch [regex]::Escape($architecture)) { $passed = $false }
                }
            }
            $details = "completeTask status=$status"
        }
        elseif ($gate.type -eq 'capabilityEvidence' -and $capabilityById.ContainsKey([string]$gate.capabilityId))
        {
            $capability = $capabilityById[[string]$gate.capabilityId]
            $passed = $gate.purpose -eq 'implementation' -and
                $capability.providerTaskId -eq $prerequisiteId -and
                $capability.architecture -eq $gate.architecture -and
                (Test-RequiredEvidence $capability @($gate.requiredEvidence))
            $details = "capability=$($gate.capabilityId); architecture=$($gate.architecture); evidence=$(@($gate.requiredEvidence) -join ',')"
        }
        else
        {
            $details = "unsupported or unresolved gate type '$($gate.type)'"
        }

        $gateResults.Add([pscustomobject]@{
            Task = $selectedTaskId
            Prerequisite = $prerequisiteId
            Type = $gate.type
            Purpose = $gate.purpose
            Passed = $passed
            Details = $details
        })
    }
}

foreach ($result in $gateResults)
{
    $gateStatus = if ($result.Passed) { 'PASS' } else { 'BLOCKED' }
    Write-Host "$($result.Task) <- $($result.Prerequisite) [$($result.Purpose)]: $gateStatus ($($result.Details))"
}
foreach ($selectedTaskId in $evaluationTaskIds)
{
    $selectedTask = $taskById[$selectedTaskId]
    if ($null -eq $selectedTask) { continue }
    $results = @($gateResults | Where-Object Task -eq $selectedTaskId)
    $allGatesPassed = $results.Count -eq @($selectedTask.prerequisites).Count -and
        @($results | Where-Object { -not $_.Passed }).Count -eq 0
    $eligibility = $selectedTask.implementationEligibility
    if ($null -ne $eligibility -and $eligibility.state -in @('PENDING_REVIEW', 'ELIGIBLE') -and -not $allGatesPassed)
    {
        Add-ValidationError "Task '$selectedTaskId' claims implementation eligibility without all prerequisite gates passing."
    }
    if ($null -ne $eligibility -and
        (($eligibility.state -eq 'PENDING_REVIEW' -and $eligibility.reviewRequired -ne $true) -or
         ($eligibility.state -eq 'ELIGIBLE' -and $eligibility.reviewRequired -eq $true) -or
         $eligibility.activationAuthorized -eq $true))
    {
        Add-ValidationError "Task '$selectedTaskId' has inconsistent implementation-review or activation authorization state."
    }

    $activation = $selectedTask.activationPolicy
    if ($null -eq $activation)
    {
        $activationState = 'NOT_DECLARED'
    }
    else
    {
        $activationEligibility = [string]$activation.eligibility
        if ($activationEligibility -eq 'ELIGIBLE')
        {
            $activationEvidence = @($activation.requiredEvidence)
            $activationEligible = $selectedTask.status -eq 'VERIFIED' -and
                (Test-ActivationEvidenceRequirements $activationEvidence)
            foreach ($architecture in @($activation.requiredArchitectures))
            {
                if (-not (Test-ArchitectureEvidence $selectedTask $architecture $activationEvidence))
                {
                    $activationEligible = $false
                }
            }
            if (-not $activationEligible) { $activationEligibility = 'INELIGIBLE' }
        }
        $activationState = "$activationEligibility/$($activation.state)"
    }
    if ($null -eq $eligibility)
    {
        $implementationState = if ($allGatesPassed) { 'GATES_PASS' } else { 'BLOCKED' }
    }
    elseif (-not $allGatesPassed)
    {
        $implementationState = 'BLOCKED'
    }
    else
    {
        $implementationState = [string]$eligibility.state
    }
    Write-Host "$selectedTaskId implementation=$implementationState; activation=$activationState; fullVerification=$($selectedTask.status)."
}

if ($script:ValidationErrors.Count -gt 0)
{
    Write-Host 'Manifest validation failed:' -ForegroundColor Red
    foreach ($errorMessage in $script:ValidationErrors) { Write-Host " - $errorMessage" }
    exit 1
}

Write-Host "Manifest validation passed: $($taskById.Count) manifest tasks; $($indexRecords.Count) indexed tasks; prerequisite references, gate schemas, waves, DAG, capabilities, evidence and deferred records checked."
