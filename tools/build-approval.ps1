$ErrorActionPreference='Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    New-Item -ItemType Directory -Path .build -Force | Out-Null
    & g++ -std=c++20 -O2 -static -s -DTEST_CHOICES tools/codex_approval.cpp -o .build/approval_test.exe -loleaut32 -lole32 -luuid
    if ($LASTEXITCODE) { throw 'Approval test build failed' }
    & ./.build/approval_test.exe
    if ($LASTEXITCODE) { throw 'Approval test failed' }
    & g++ -std=c++20 -O2 -shared -static -s tools/codex_approval.cpp -o .build/codex_approval.dll -loleaut32 -lole32 -luuid
    if ($LASTEXITCODE) { throw 'Approval helper build failed' }
} finally { Pop-Location }
