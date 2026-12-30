param(
    [ValidateSet('A','B','C','D','All')][string]$Role = 'All',
    [string]$Qt = 'D:\Qt\6.8.3\mingw_64',
    [string]$MinGW = 'D:\Qt\Tools\mingw1310_64'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$compiler = Join-Path $MinGW 'bin/g++.exe'
if (!(Test-Path -LiteralPath $compiler) -or !(Test-Path -LiteralPath (Join-Path $Qt 'bin/Qt6Core.dll'))) {
    throw 'Check the -Qt and -MinGW paths.'
}
$previous = $env:Path
$env:Path = "$MinGW\bin;$Qt\bin;$previous"
$modules = [ordered]@{ A='.'; B='src/ui/acceptance'; C='src/core'; D='src/storage' }
try {
    foreach ($key in $modules.Keys) {
        if ($Role -ne 'All' -and $Role -ne $key) { continue }
        $source = Join-Path $root $modules[$key]
        $build = Join-Path $root "build-s3-$key"
        $extra = @()
        if ($key -eq 'A') { $extra += '-DP3_BUILD_APP_TESTS=ON' }
        Write-Host "Checking $key in $build"
        cmake -S $source -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$Qt" "-DCMAKE_CXX_COMPILER=$compiler" @extra
        if ($LASTEXITCODE -ne 0) { throw "Configure failed for $key" }
        cmake --build $build --parallel 3
        if ($LASTEXITCODE -ne 0) { throw "Build failed for $key" }
        ctest --test-dir $build --output-on-failure --no-tests=error
        if ($LASTEXITCODE -ne 0) { throw "Tests failed for $key" }
    }
} finally {
    $env:Path = $previous
}
