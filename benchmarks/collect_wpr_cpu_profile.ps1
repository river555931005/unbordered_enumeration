[CmdletBinding()]
param(
    [Parameter(Mandatory = $false)]
    [string]$Executable = "",

    [Parameter(Mandatory = $false)]
    [ValidateRange(2, 2147483647)]
    [int]$N = 16384,

    [Parameter(Mandatory = $false)]
    [ValidateRange(1, [long]::MaxValue)]
    [long]$K = 1024,

    [Parameter(Mandatory = $false)]
    [ValidateRange(2, 52)]
    [int]$Sigma = 3,

    [Parameter(Mandatory = $false)]
    [int]$Seed = 104729,

    [Parameter(Mandatory = $false)]
    [ValidateSet(
        "nielsen",
        "main",
        "nss",
        "master",
        "master-no-lcp",
        "master-shared-crossing",
        "master-sparse-transitions"
    )]
    [string]$Method = "master-shared-crossing",

    [Parameter(Mandatory = $false)]
    [ValidateRange(0, [long]::MaxValue)]
    [long]$PreparedWords = 0,

    [Parameter(Mandatory = $false)]
    [string]$OutputDirectory = "",

    [switch]$SkipWarmup,
    [switch]$SkipHotspotExport,
    [switch]$OpenInWpa,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"

if (($N % 2) -ne 0) {
    throw "N must be even because the streaming benchmark requires an even parent length."
}

$projectRoot = Split-Path -Parent $PSScriptRoot
$wprProfilePath = Join-Path $PSScriptRoot "unbordered_cpu_sampling.wprp"
if (-not (Test-Path -LiteralPath $wprProfilePath -PathType Leaf)) {
    throw "WPR profile not found: $wprProfilePath"
}
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $projectRoot "build-profile\duval_k_output_stream_benchmark.exe"
}
$Executable = [System.IO.Path]::GetFullPath($Executable)
if (-not (Test-Path -LiteralPath $Executable -PathType Leaf)) {
    throw "Benchmark executable not found: $Executable"
}
$executableDirectory = Split-Path -Parent $Executable
$pdbFileName = [System.IO.Path]::GetFileNameWithoutExtension($Executable) + ".pdb"
$pdbPath = Join-Path $executableDirectory $pdbFileName

if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $OutputDirectory = Join-Path $PSScriptRoot "profiles"
}
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)

function Invoke-CapturedProcess {
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [Parameter(Mandatory = $true)][string[]]$ArgumentList
    )

    $quotedArguments = foreach ($argument in $ArgumentList) {
        if ($argument -match '[\s"]') {
            '"' + $argument.Replace('"', '\"') + '"'
        } else {
            $argument
        }
    }

    $startInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $startInfo.FileName = $FilePath
    $startInfo.Arguments = $quotedArguments -join ' '
    $startInfo.WorkingDirectory = $projectRoot
    $startInfo.UseShellExecute = $false
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true
    $startInfo.CreateNoWindow = $true

    $process = [System.Diagnostics.Process]::new()
    $process.StartInfo = $startInfo
    [void]$process.Start()
    $stdout = $process.StandardOutput.ReadToEnd()
    $stderr = $process.StandardError.ReadToEnd()
    $process.WaitForExit()

    [pscustomobject]@{
        ExitCode = $process.ExitCode
        Stdout = $stdout.Trim()
        Stderr = $stderr.Trim()
    }
}

if ($PreparedWords -eq 0) {
    $prepareArguments = @(
        "$N", "$K", "$Seed", "--sigma", "$Sigma", "--method", "prepare"
    )
    $prepare = Invoke-CapturedProcess -FilePath $Executable -ArgumentList $prepareArguments
    if ($prepare.ExitCode -ne 0) {
        throw "Preparing the workload failed: $($prepare.Stderr)"
    }
    $prepareLine = ($prepare.Stdout -split "`r?`n")[-1]
    $prepareFields = $prepareLine.Split(',')
    if ($prepareFields.Count -lt 6) {
        throw "Unexpected prepare output: $prepareLine"
    }
    $PreparedWords = [long]$prepareFields[-1]
}

$benchmarkArguments = @(
    "$N", "$K", "$Seed",
    "--sigma", "$Sigma",
    "--method", $Method,
    "--prepared-words", "$PreparedWords"
)

$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$baseName = "wpr-$Method-sigma$Sigma-n$N-k$K-$stamp"
$etlPath = Join-Path $OutputDirectory "$baseName.etl"
$resultPath = Join-Path $OutputDirectory "$baseName.benchmark.csv"
$metadataPath = Join-Path $OutputDirectory "$baseName.metadata.json"

Write-Host "Executable:     $Executable"
Write-Host "Method:         $Method"
Write-Host "sigma / n / K: $Sigma / $N / $K"
Write-Host "Prepared words: $PreparedWords"
Write-Host "WPR profile:    $wprProfilePath"
if (Test-Path -LiteralPath $pdbPath -PathType Leaf) {
    Write-Host "Symbols:       $pdbPath"
} else {
    Write-Warning (
        "No matching PDB was found next to the executable. WPA will show " +
        "<PDB not found>; rebuild with -DUNBORDERED_SAMPLING_PROFILE=ON."
    )
}
Write-Host "Trace:          $etlPath"

if ($DryRun) {
    Write-Host "Dry run: no benchmark or WPR session was started."
    exit 0
}

[System.IO.Directory]::CreateDirectory($OutputDirectory) | Out-Null

if (-not $SkipWarmup) {
    Write-Host "Running one unrecorded warm-up..."
    $warmup = Invoke-CapturedProcess -FilePath $Executable -ArgumentList $benchmarkArguments
    if ($warmup.ExitCode -ne 0) {
        throw "Warm-up failed: $($warmup.Stderr)"
    }
}

$recordingStarted = $false
try {
    Write-Host "Starting WPR CPU sampling..."
    $profileSpecification = "$wprProfilePath!UnborderedCpuSampling"
    & wpr.exe -start $profileSpecification -filemode
    if ($LASTEXITCODE -ne 0) {
        throw "WPR could not start. Run this script from an elevated PowerShell session."
    }
    $recordingStarted = $true

    $measured = Invoke-CapturedProcess -FilePath $Executable -ArgumentList $benchmarkArguments
    if ($measured.ExitCode -ne 0) {
        throw "Profiled benchmark failed: $($measured.Stderr)"
    }

    Write-Host "Stopping WPR and saving the trace..."
    & wpr.exe -stop $etlPath
    if ($LASTEXITCODE -ne 0) {
        throw "WPR could not save the trace to $etlPath"
    }
    $recordingStarted = $false

    $lostEvents = $null
    $xperf = Get-Command "xperf.exe" -ErrorAction SilentlyContinue
    if ($null -ne $xperf) {
        $traceStatistics = (& $xperf.Source -i $etlPath -a tracestats 2>&1 | Out-String)
        $lostMatch = [regex]::Match(
            $traceStatistics,
            '(?im)^\s*([0-9]+)\s+Events were lost in this trace'
        )
        if ($lostMatch.Success) {
            $lostEvents = [long]$lostMatch.Groups[1].Value
        } else {
            $lostEvents = 0
        }
    }

    [System.IO.File]::WriteAllText(
        $resultPath,
        $measured.Stdout + [Environment]::NewLine,
        [System.Text.UTF8Encoding]::new($false)
    )
    $metadata = [ordered]@{
        collected_at = (Get-Date).ToString("o")
        executable = $Executable
        method = $Method
        sigma = $Sigma
        n = $N
        target_k = $K
        seed = $Seed
        prepared_words = $PreparedWords
        warmup = (-not $SkipWarmup)
        wpr_profile = $wprProfilePath
        pdb = if (Test-Path -LiteralPath $pdbPath -PathType Leaf) {
            $pdbPath
        } else {
            $null
        }
        lost_events = $lostEvents
        trace = $etlPath
        benchmark_result = $resultPath
    } | ConvertTo-Json
    [System.IO.File]::WriteAllText(
        $metadataPath,
        $metadata + [Environment]::NewLine,
        [System.Text.UTF8Encoding]::new($false)
    )

    if ($null -ne $lostEvents -and $lostEvents -ne 0) {
        throw "The trace lost $lostEvents events and must not be used. " +
              "Close high-I/O applications and record it again."
    }
} finally {
    if ($recordingStarted) {
        # This session was started by this script; cancel it if the benchmark
        # or trace save failed so no global recorder is left running.
        & wpr.exe -cancel | Out-Null
    }
}

Write-Host "Saved trace:    $etlPath"
Write-Host "Saved result:   $resultPath"
Write-Host "Saved metadata: $metadataPath"

if (-not $SkipHotspotExport -and
    (Test-Path -LiteralPath $pdbPath -PathType Leaf)) {
    $hotspotExporter = Join-Path $PSScriptRoot "export_wpr_hotspots.ps1"
    if (Test-Path -LiteralPath $hotspotExporter -PathType Leaf) {
        & $hotspotExporter `
            -Trace $etlPath `
            -Executable $Executable `
            -Pdb $pdbPath
    }
}

if ($OpenInWpa) {
    # WPA inherits this path and can resolve the Clang-generated PDB without a
    # machine-wide symbol-path change. Preserve any public symbol server/cache
    # already configured by the user.
    if ([string]::IsNullOrWhiteSpace($env:_NT_SYMBOL_PATH)) {
        $env:_NT_SYMBOL_PATH = $executableDirectory
    } else {
        $env:_NT_SYMBOL_PATH = "$executableDirectory;$env:_NT_SYMBOL_PATH"
    }
    Start-Process -FilePath "wpa.exe" -ArgumentList @($etlPath)
}
