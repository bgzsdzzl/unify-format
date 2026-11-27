$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$proj = Split-Path -Parent $root
$build = Join-Path $proj 'build'
New-Item -ItemType Directory -Force -Path $build | Out-Null

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (!(Test-Path $vswhere)) { throw "vswhere.exe not found" }
$install = & $vswhere -latest -property installationPath
$vcvars = Join-Path $install 'VC\Auxiliary\Build\vcvars64.bat'
if (!(Test-Path $vcvars)) { throw "vcvars64.bat not found: $vcvars" }

$sources = Get-ChildItem (Join-Path $proj 'src') -Filter *.cpp | ForEach-Object { '"' + $_.FullName + '"' }
$sourcesStr = $sources -join ' '
$inc = Join-Path $proj 'include'
$third = Join-Path $proj 'third_party'
$cli = Join-Path $proj 'cli\main.cpp'
$exe = Join-Path $build 'unify.exe'

$bat = @"
@echo off
call "$vcvars"
cl /nologo /std:c++17 /EHsc /O2 /I"$inc" /I"$third" $sourcesStr "$cli" /Fe:"$exe"
exit /b %ERRORLEVEL%
"@
$batPath = Join-Path $env:TEMP 'unify_build.bat'
Set-Content -Path $batPath -Value $bat -Encoding ASCII
& cmd.exe /c "`"$batPath`""
if ($LASTEXITCODE -ne 0) { throw "compile failed" }

# Self test: example -> pack -> validate -> unpack -> info
$exDir = Join-Path $proj 'examples\simple_mesh'
$packed = Join-Path $build 'simple.unify'
$unpacked = Join-Path $build 'unpacked'

& $exe example $exDir
if ($LASTEXITCODE -ne 0) { throw "example failed" }
& $exe pack $exDir $packed
if ($LASTEXITCODE -ne 0) { throw "pack failed" }
& $exe validate $packed
if ($LASTEXITCODE -ne 0) { throw "validate failed" }
& $exe unpack $packed $unpacked
if ($LASTEXITCODE -ne 0) { throw "unpack failed" }
& $exe info $packed
if ($LASTEXITCODE -ne 0) { throw "info failed" }

# Rigged example: skeleton + animation
$rigDir = Join-Path $proj 'examples\skinned_character'
$rigPacked = Join-Path $build 'rigged.unify'
$rigUnpacked = Join-Path $build 'rigged_unpacked'

& $exe example-rig $rigDir
if ($LASTEXITCODE -ne 0) { throw "example-rig failed" }
& $exe pack $rigDir $rigPacked
if ($LASTEXITCODE -ne 0) { throw "pack rigged failed" }
& $exe validate $rigPacked
if ($LASTEXITCODE -ne 0) { throw "validate rigged failed" }
& $exe unpack $rigPacked $rigUnpacked
if ($LASTEXITCODE -ne 0) { throw "unpack rigged failed" }
& $exe info $rigPacked
if ($LASTEXITCODE -ne 0) { throw "info rigged failed" }

Write-Host "SELF TEST OK -> $exe"
