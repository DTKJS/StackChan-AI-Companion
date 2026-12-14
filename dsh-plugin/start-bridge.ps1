param(
    [ValidatePattern('^COM[1-9][0-9]*$')][string]$Port = 'COM3'
)
# Standalone launcher for the StackChan bridge that ships inside this package.
$ErrorActionPreference = 'Stop'
$candidates = @(
    (Get-Command python.exe -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source -ErrorAction SilentlyContinue),
    (Join-Path $env:USERPROFILE '.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe')
) | Where-Object { $_ -and (Test-Path -LiteralPath $_ -PathType Leaf) }
$python = $candidates | Select-Object -First 1
if (-not $python) { throw 'Python 3 with pyserial is required (pip install pyserial).' }
$localDeps = Join-Path $PSScriptRoot '.build\python'
$previousPath = $env:PYTHONPATH
try {
    if (Test-Path -LiteralPath (Join-Path $localDeps 'serial') -PathType Container) {
        $env:PYTHONPATH = if ($previousPath) { "$localDeps;$previousPath" } else { $localDeps }
    }
    & $python -B (Join-Path $PSScriptRoot 'bridge\bridge.py') --port $Port
    $code = $LASTEXITCODE
} finally {
    $env:PYTHONPATH = $previousPath
}
exit $code
