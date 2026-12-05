# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later

param(
    [string]$Root = (Split-Path -Parent $PSScriptRoot),
    [string]$Copyright = 'bgzsdzzl',
    [string]$Year = '2026',
    [string]$License = 'LGPL-3.0-or-later'
)

$copy = "SPDX-FileCopyrightText: $Year $Copyright"
$lic  = "SPDX-License-Identifier: $License"

$cComments = @('.cpp','.c','.h','.hpp','.inl','.cs','.hlsl','.fx','.cu','.cuh')
$hComments = @('.py','.ps1','.psm1','.sh','.bash','.cmake','.pyw','.yml','.yaml')

$skipDirs = @('third_party', '.git', 'build', 'build_ci', 'obj', 'bin')

$files = Get-ChildItem -Recurse -File $Root |
    Where-Object {
        $full = $_.FullName
        foreach ($d in $skipDirs) { if ($full -match ([regex]::Escape((Join-Path $Root $d)) + '[\\/]')) { return $false } }
        if ($full -match '[\\/]third_party[\\/]' -or $full -match '[\\/]\.git[\\/]' -or $full -match '[\\/]build[\\/]' -or $full -match '[\\/]build_ci[\\/]') { return $false }
        return $true
    }

$added = 0; $skipped = 0
foreach ($f in $files) {
    $ext = $f.Extension.ToLower()
    $isCMake = $f.Name -eq 'CMakeLists.txt'

    $prefix = $null
    if ($cComments -contains $ext) { $prefix = '//' }
    elseif ($hComments -contains $ext -or $isCMake) { $prefix = '#' }
    if (-not $prefix) { $skipped++; continue }

    $raw = [System.IO.File]::ReadAllText($f.FullName)
    if ($raw -match 'SPDX-FileCopyrightText' -or $raw -match 'SPDX-License-Identifier') { $skipped++; continue }

    $lines = $raw -split "`n", 2
    $header = "$prefix $copy`n$prefix $lic`n"

    if ($lines.Count -eq 1) {
        $out = "$header$raw"
    } else {
        $first = $lines[0].TrimEnd("`r")
        $rest = $lines[1]
        # keep shebang first; XML declaration must remain line 1
        if ($first.StartsWith('#!')) {
            $out = "$first`n$header$rest"
        } elseif ($first.TrimStart().StartsWith('<?xml')) {
            $out = "$first`n$header$rest"
        } else {
            $out = "$header$first`n$rest"
        }
    }

    [System.IO.File]::WriteAllText($f.FullName, $out, (New-Object System.Text.UTF8Encoding($false)))
    $added++
}

Write-Host "SPDX added: $added ; skipped: $skipped"
