# Builds every visualizer in viz\ into build\<Name>.scr using MinGW g++ (static, no DLLs needed).
param([string[]]$Only)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
New-Item -ItemType Directory -Force "$root\build" | Out-Null
$glad = "$root\third_party\glad"
& gcc -c -O2 -I"$glad\include" "$glad\src\gl.c" -o "$root\build\glad.o"
if ($LASTEXITCODE) { throw "GLAD build failed" }
Get-ChildItem "$root\viz\*.cpp" | Where-Object { !$Only -or $Only -contains $_.BaseName } | ForEach-Object {
    $out = "$root\build\$($_.BaseName).scr"
    $extra = @()
    $rc = "$root\assets\$($_.BaseName).rc"
    if (Test-Path $rc) {
        $resource = "$root\build\$($_.BaseName)-resource.o"
        & windres -I "$root\assets" -i $rc -o $resource
        if ($LASTEXITCODE) { throw "resource build failed: $($_.Name)" }
        $extra = @($resource, '-lgdiplus', '-lole32')
    }
    Write-Host "Building $($_.BaseName)"
    & g++ -std=c++17 -O2 -mwindows -static -I"$glad\include" -I"$root\common" `
        $_.FullName "$root\common\main.cpp" "$root\build\glad.o" -o $out $extra -lopengl32 -lgdi32 -luser32 -lshell32
    if ($LASTEXITCODE) { throw "build failed: $($_.Name)" }
}
if (!$Only -or $Only -contains 'galaxy') {
    Write-Host "Building galaxy-index"
    & g++ -std=c++17 -O2 -static -I"$root\common" "$root\tools\galaxy_index.cpp" -o "$root\build\galaxy-index.exe"
    if ($LASTEXITCODE) { throw "build failed: galaxy-index" }
}
