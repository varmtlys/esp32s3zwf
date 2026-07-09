# pio_test.ps1 — Run PlatformIO native tests with MinGW PATH fix
# Usage: .\pio_test.ps1

$ErrorActionPreference = "Stop"

$mingwRoot = "C:\ProgramData\mingw64\mingw64"
$gccLibExec = Get-ChildItem "$mingwRoot\libexec\gcc\x86_64-w64-mingw32" -Directory -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending | Select-Object -First 1

if ($gccLibExec) {
    $env:Path = "$mingwRoot\bin;$($gccLibExec.FullName);$env:Path"
} else {
    Write-Warning "MinGW GCC libexec not found at $mingwRoot\libexec\gcc\x86_64-w64-mingw32"
}

platformio test -e native_test
