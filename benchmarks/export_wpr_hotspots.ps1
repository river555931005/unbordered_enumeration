[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Trace,

    [Parameter(Mandatory = $false)]
    [string]$Executable = "",

    [Parameter(Mandatory = $false)]
    [string]$Pdb = "",

    [Parameter(Mandatory = $false)]
    [string]$OutputCsv = "",

    [Parameter(Mandatory = $false)]
    [ValidateRange(1, 200)]
    [int]$Top = 30
)

$ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent $PSScriptRoot
$processName = "duval_k_output_stream_benchmark.exe"

if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $projectRoot "build-profile\$processName"
}
$Trace = [System.IO.Path]::GetFullPath($Trace)
$Executable = [System.IO.Path]::GetFullPath($Executable)

if ([string]::IsNullOrWhiteSpace($Pdb)) {
    $Pdb = [System.IO.Path]::ChangeExtension($Executable, ".pdb")
}
$Pdb = [System.IO.Path]::GetFullPath($Pdb)

if ([string]::IsNullOrWhiteSpace($OutputCsv)) {
    $traceDirectory = Split-Path -Parent $Trace
    $traceStem = [System.IO.Path]::GetFileNameWithoutExtension($Trace)
    $OutputCsv = Join-Path $traceDirectory "$traceStem.hotspots.csv"
}
$OutputCsv = [System.IO.Path]::GetFullPath($OutputCsv)

foreach ($requiredFile in @($Trace, $Executable, $Pdb)) {
    if (-not (Test-Path -LiteralPath $requiredFile -PathType Leaf)) {
        throw "Required file not found: $requiredFile"
    }
}

function Resolve-Tool {
    param([Parameter(Mandatory = $true)][string]$Name)

    $command = Get-Command "$Name.exe" -ErrorAction SilentlyContinue
    if ($null -ne $command) {
        return $command.Source
    }

    $whereResult = @(& where.exe "$Name.exe" 2>$null)
    if ($whereResult.Count -gt 0) {
        return $whereResult[0]
    }

    $cachePath = Join-Path $projectRoot "build-profile\CMakeCache.txt"
    if (Test-Path -LiteralPath $cachePath -PathType Leaf) {
        $linkerLine = Select-String -Path $cachePath `
            -Pattern '^CMAKE_LINKER:[^=]+=(.+)$' | Select-Object -First 1
        if ($null -ne $linkerLine) {
            $linkerPath = $linkerLine.Matches[0].Groups[1].Value
            $candidate = Join-Path (Split-Path -Parent $linkerPath) "$Name.exe"
            if (Test-Path -LiteralPath $candidate -PathType Leaf) {
                return $candidate
            }
        }
    }

    throw "Unable to locate $Name.exe. Install the Windows Performance Toolkit/LLVM or add it to PATH."
}

function Convert-ToUInt64Hex {
    param([Parameter(Mandatory = $true)][string]$Text)
    $digits = $Text -replace '^0x', ''
    return [Convert]::ToUInt64($digits, 16)
}

$xperf = Resolve-Tool "xperf"
$pdbutil = Resolve-Tool "llvm-pdbutil"
$cxxfilt = Resolve-Tool "llvm-cxxfilt"

# The PDB stores addresses as section:offset. Recover each section's RVA so
# those addresses can be matched to the ASLR-adjusted program counters in ETL.
$sectionRvas = @{}
$currentSection = $null
foreach ($line in @(& $pdbutil dump -section-headers $Pdb)) {
    if ($line -match '^\s*SECTION HEADER #(\d+)\s*$') {
        $currentSection = [int]$matches[1]
    } elseif ($null -ne $currentSection -and
              $line -match '^\s*([0-9A-Fa-f]+) virtual address\s*$') {
        $sectionRvas[$currentSection] = Convert-ToUInt64Hex $matches[1]
        $currentSection = $null
    }
}
if ($sectionRvas.Count -eq 0) {
    throw "No PE section addresses could be read from $Pdb"
}

$exactProcedures = [System.Collections.Generic.List[object]]::new()
$pendingName = $null
foreach ($line in @(& $pdbutil dump -symbols $Pdb)) {
    if ($line -match 'S_[GL]PROC32(?:_ID)? .*`([^`]+)`') {
        $pendingName = $matches[1]
        continue
    }
    if ($null -ne $pendingName -and
        $line -match 'addr = ([0-9A-Fa-f]+):(\d+), code size = (\d+)') {
        $section = [Convert]::ToInt32($matches[1], 16)
        if ($sectionRvas.ContainsKey($section)) {
            $start = [uint64]$sectionRvas[$section] + [uint64]$matches[2]
            $exactProcedures.Add([pscustomobject]@{
                Name = $pendingName
                Start = $start
                End = $start + [uint64]$matches[3]
                Exact = $true
            })
        }
        $pendingName = $null
    }
}

# LLVM/MinGW currently emits full procedure records for libsais but only
# public records for several C++ translation units. Public function starts are
# still sufficient for an exclusive sampled-hotspot report.
$publicProcedures = [System.Collections.Generic.List[object]]::new()
$pendingName = $null
$pendingIsFunction = $false
foreach ($line in @(& $pdbutil dump -publics $Pdb)) {
    if ($line -match 'S_PUB32 .*`([^`]+)`') {
        $pendingName = $matches[1]
        $pendingIsFunction = $false
        continue
    }
    if ($null -ne $pendingName -and $line -match '^\s*flags = (.+)$') {
        $pendingIsFunction = $matches[1] -match 'function'
    }
    if ($null -ne $pendingName -and
        $line -match 'addr = ([0-9A-Fa-f]+):(\d+)') {
        $section = [Convert]::ToInt32($matches[1], 16)
        if ($pendingIsFunction -and $sectionRvas.ContainsKey($section)) {
            $start = [uint64]$sectionRvas[$section] + [uint64]$matches[2]
            $publicProcedures.Add([pscustomobject]@{
                Name = $pendingName
                Start = $start
                End = [uint64]::MaxValue
                Exact = $false
            })
        }
        $pendingName = $null
        $pendingIsFunction = $false
    }
}

$procedureStarts = @($exactProcedures + $publicProcedures |
    Sort-Object Start, Exact -Descending |
    Group-Object Start |
    ForEach-Object { $_.Group[0] } |
    Sort-Object Start)

if ($procedureStarts.Count -eq 0) {
    throw "No function symbols could be read from $Pdb"
}

$moduleBase = $null
$moduleSize = $null
$pendingImageBase = $null
$pendingImageSize = $null
$samplePcs = [System.Collections.Generic.List[uint64]]::new()
$samplePattern = ('^\s*SampledProfile,\s+\d+,\s+' +
    [regex]::Escape($processName) +
    '\s+\(\s*\d+\),\s+\d+,\s+(0x[0-9A-Fa-f]+),')
$imagePattern = ('^\s*ImageId,\s+\d+,\s+' +
    [regex]::Escape($processName) +
    '\s+\(\s*\d+\),\s+(0x[0-9A-Fa-f]+),\s+(0x[0-9A-Fa-f]+),')

Write-Host "Reading sampled program counters from $Trace ..."
$savedErrorActionPreference = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& $xperf -i $Trace -a dumper -stacktimeshifting -add_rawdata 2>$null |
    ForEach-Object {
        if ($_ -match $imagePattern) {
            $pendingImageBase = Convert-ToUInt64Hex $matches[1]
            $pendingImageSize = Convert-ToUInt64Hex $matches[2]
            if ($_ -match ('"' + [regex]::Escape($processName) + '"')) {
                $moduleBase = $pendingImageBase
                $moduleSize = $pendingImageSize
                $pendingImageBase = $null
                $pendingImageSize = $null
            }
        } elseif ($null -ne $pendingImageBase) {
            # xperf wraps long ImageId records. The image filename is normally
            # on the continuation line, so only accept the load record whose
            # filename is the benchmark itself rather than one of its DLLs.
            if ($_ -match ('"' + [regex]::Escape($processName) + '"')) {
                $moduleBase = $pendingImageBase
                $moduleSize = $pendingImageSize
            }
            $pendingImageBase = $null
            $pendingImageSize = $null
        } elseif ($_ -match $samplePattern) {
            $samplePcs.Add((Convert-ToUInt64Hex $matches[1]))
        }
    }
$xperfExitCode = $LASTEXITCODE
$ErrorActionPreference = $savedErrorActionPreference
if ($xperfExitCode -ne 0) {
    throw "xperf could not read $Trace"
}
if ($null -eq $moduleBase -or $null -eq $moduleSize) {
    throw "The benchmark image load address was not found in $Trace"
}
if ($samplePcs.Count -eq 0) {
    throw "No CPU samples for $processName were found in $Trace"
}

$counts = @{}
$ownSamples = 0
$moduleEnd = [uint64]$moduleBase + [uint64]$moduleSize
foreach ($pc in $samplePcs) {
    if ($pc -lt $moduleBase -or $pc -ge $moduleEnd) {
        continue
    }
    $ownSamples++
    $rva = [uint64]$pc - [uint64]$moduleBase

    $name = $null
    # Prefer exact CodeView ranges when available.
    foreach ($procedure in $exactProcedures) {
        if ($rva -ge $procedure.Start -and $rva -lt $procedure.End) {
            $name = $procedure.Name
            break
        }
    }
    if ($null -eq $name) {
        # Binary search for the nearest public function start at or below RVA.
        $low = 0
        $high = $procedureStarts.Count - 1
        $best = -1
        while ($low -le $high) {
            $middle = [int](($low + $high) / 2)
            if ($procedureStarts[$middle].Start -le $rva) {
                $best = $middle
                $low = $middle + 1
            } else {
                $high = $middle - 1
            }
        }
        if ($best -ge 0) {
            $name = $procedureStarts[$best].Name
        } else {
            $name = ('<module+0x{0:x}>' -f $rva)
        }
    }

    if ($counts.ContainsKey($name)) {
        $counts[$name]++
    } else {
        $counts[$name] = 1
    }
}

if ($ownSamples -eq 0) {
    throw "CPU samples were found for the process, but none executed inside $processName"
}

$rows = foreach ($entry in $counts.GetEnumerator()) {
    $demangled = (& $cxxfilt $entry.Key | Out-String).Trim()
    if ([string]::IsNullOrWhiteSpace($demangled)) {
        $demangled = $entry.Key
    }
    [pscustomobject]@{
        function = $demangled
        samples = [long]$entry.Value
        percent_of_module_samples = [math]::Round(
            100.0 * [long]$entry.Value / $ownSamples, 3)
        percent_of_process_samples = [math]::Round(
            100.0 * [long]$entry.Value / $samplePcs.Count, 3)
    }
}
$rows = @($rows | Sort-Object `
    @{Expression = 'samples'; Descending = $true}, `
    @{Expression = 'function'; Descending = $false})

$outputDirectory = Split-Path -Parent $OutputCsv
[System.IO.Directory]::CreateDirectory($outputDirectory) | Out-Null
$rows | Export-Csv -LiteralPath $OutputCsv -NoTypeInformation -Encoding UTF8

$modulePercent = [math]::Round(100.0 * $ownSamples / $samplePcs.Count, 2)
Write-Host "Process samples: $($samplePcs.Count)"
Write-Host "Benchmark-module samples: $ownSamples ($modulePercent%)"
Write-Host "Top exclusive CPU hotspots:"
$rows | Select-Object -First $Top | Format-Table `
    @{Label = 'samples'; Expression = { $_.samples }}, `
    @{Label = '% module'; Expression = { $_.percent_of_module_samples }}, `
    function -AutoSize
Write-Host "Saved hotspot report: $OutputCsv"
