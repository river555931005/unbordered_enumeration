param(
    [string]$BuildDir = "build-win",
    [string]$Output = "build-win/nielsen_native_lz_implicit_original.exe"
)

$ErrorActionPreference = "Stop"
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..\")).Path
$OriginalCommit = "6195eca"
$Worktree = Join-Path $Root ".worktrees\original"
$GitArgs = @("-c", "safe.directory=$Root")

if (-not (Test-Path -LiteralPath (Join-Path $Worktree "src\enumeration.h"))) {
    & git @GitArgs worktree add $Worktree $OriginalCommit
    if ($LASTEXITCODE -ne 0) { throw "git worktree add failed" }
}

$BuildPath = Join-Path $Root $BuildDir
$OutputPath = Join-Path $Root $Output
$SaisHeader = Get-ChildItem -LiteralPath $BuildPath -Filter "libsais.h" -Recurse |
    Select-Object -First 1
$SaisLibrary = Get-ChildItem -LiteralPath $BuildPath -Filter "liblibsais.a" -Recurse |
    Select-Object -First 1
if ($null -eq $SaisLibrary) {
    $SaisLibrary = Get-ChildItem -LiteralPath $BuildPath -Filter "libsais.a" -Recurse |
        Select-Object -First 1
}
if ($null -eq $SaisHeader -or $null -eq $SaisLibrary) {
    throw "libsais.h and libsais.a must already exist below $BuildDir"
}

$Clang = (Get-Command clang++).Source
$IncludeArgs = @(
    "-I$($Worktree)\src",
    "-I$Root\src",
    "-I$Root\benchmarks",
    "-I$($SaisHeader.DirectoryName)",
    "-I$Root\benchmarks\compat"
)
$Sources = @(
    "$Root\benchmarks\nielsen_native_lz_implicit.cpp",
    "$Worktree\src\enumeration.cc",
    "$Worktree\src\run_structure\repetition.cpp",
    "$Worktree\src\string_utils\KMP_LP.cpp",
    "$Worktree\src\string_utils\KMP_unbordered.cpp",
    "$Worktree\src\string_utils\sa_construction.cpp",
    "$Worktree\src\string_utils\suffix_tree.cpp",
    $SaisLibrary.FullName,
    "-o", $OutputPath
)
& $Clang -O3 -std=c++17 -DORIGINAL_BACKEND @IncludeArgs @Sources
if ($LASTEXITCODE -ne 0) { throw "Original benchmark build failed" }
Write-Output "built $OutputPath from $OriginalCommit"
