$ErrorActionPreference = "Stop"

$RootDir = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $RootDir "Source\build"

Write-Host "==> Configuring SCMIR2 C++17 executables..."
cmake -S (Join-Path $RootDir "Source") -B $BuildDir -DCMAKE_BUILD_TYPE=Release

Write-Host "==> Building executables..."
cmake --build $BuildDir --config Release --parallel

Write-Host "==> Installing executables into scmirexec\..."
cmake --install $BuildDir --config Release

Remove-Item -Recurse -Force $BuildDir
Write-Host "==> Done! Binaries installed in $RootDir\scmirexec\"
