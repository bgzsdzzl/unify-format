# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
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
$lzmaC = Join-Path $proj 'third_party\lzma\C'
$lzmaNames = @('LzmaLib','LzmaEnc','LzmaDec','LzFind','LzFindMt','LzFindOpt','Threads','CpuArch','7zCrc','7zCrcOpt','Alloc')
$lzmaSources = $lzmaNames | ForEach-Object { '"' + (Join-Path $lzmaC "$_.c") + '"' }
$lzmaStr = $lzmaSources -join ' '
$sourcesStr = $sources -join ' '
$inc = Join-Path $proj 'include'
$third = Join-Path $proj 'third_party'
$cli = Join-Path $proj 'cli\main.cpp'
$exe = Join-Path $build 'unify.exe'

$bat = @"
@echo off
call "$vcvars"
cl /nologo /std:c++17 /EHsc /O2 /I"$inc" /I"$third" /I"$lzmaC" /Fo"$build\\" $sourcesStr $lzmaStr "$cli" /Fe:"$exe"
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

# SDK example: compile and run a host-style adapter integration
$sdkExample = Join-Path $proj 'examples\sdk_hello\main.cpp'
$sdkExe = Join-Path $build 'sdk_hello.exe'
& cmd.exe /c "call `"$vcvars`" && cl /nologo /std:c++17 /EHsc /O2 /I`"$inc`" /I`"$third`" /I`"$lzmaC`" /Fo`"$build\\`" $sourcesStr $lzmaStr `"$sdkExample`" /Fe:`"$sdkExe`""
if ($LASTEXITCODE -ne 0) { throw "sdk example compile failed" }
$sdkIn = Join-Path $build 'sdk_tri.mymesh'
$sdkOut = Join-Path $build 'sdk_tri.unify'
$sdkBack = Join-Path $build 'sdk_tri_out.mymesh'
"dummy" | Set-Content $sdkIn
& $sdkExe $sdkIn $sdkOut
if ($LASTEXITCODE -ne 0) { throw "sdk export failed" }
& $exe validate $sdkOut
if ($LASTEXITCODE -ne 0) { throw "sdk exported file invalid" }
& $sdkExe $sdkOut $sdkBack
if ($LASTEXITCODE -ne 0) { throw "sdk import failed" }
try { Get-Content $sdkBack -TotalCount 3 } catch { Write-Host "(sdk import output read skipped)" }

# Shader variants: list and export for the advanced-material compare model
$shaderOut = Join-Path $build 'shaders'
& $exe shaders $packed $shaderOut
if ($LASTEXITCODE -ne 0) { throw "shader variants failed" }
Get-ChildItem $shaderOut -Filter '*.hlsl' | Select-Object Name,Length | Format-Table -AutoSize

Write-Host "SELF TEST OK -> $exe"
