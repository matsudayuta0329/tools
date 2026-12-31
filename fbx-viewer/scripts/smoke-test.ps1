param([ValidateSet('Debug','Release')][string]$Configuration = 'Release', [switch]$Hover, [string]$OutputDirectory, [string]$ModelPath)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$executable = Join-Path $root "build\x64\$Configuration\FbxViewer.exe"
if ($OutputDirectory) { $executable = Join-Path ([IO.Path]::GetFullPath($OutputDirectory)) 'FbxViewer.exe' }
if (!(Test-Path -LiteralPath $executable)) { throw "Build the $Configuration application first." }
$argument = if ($Hover) { '--hover-test' } else { '--smoke-test' }
if ($ModelPath) {
    if ($Hover) { throw 'Use -ModelPath and -Hover separately.' }
    $argument += ' "' + (Resolve-Path -LiteralPath $ModelPath).Path + '"'
}
$process = Start-Process -FilePath $executable -ArgumentList $argument -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(30000)) {
    $process.Kill()
    throw "Application test timed out ($argument)."
}
if ($process.ExitCode -ne 0) {
    $log = Join-Path (Split-Path $executable -Parent) 'startup.log'
    if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Tail 12 }
    throw "Application test failed ($argument, exit $($process.ExitCode))."
}
Write-Output "PASS: $Configuration application test ($argument)."
