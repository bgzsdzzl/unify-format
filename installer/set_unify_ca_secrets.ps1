# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS 用 gh 把 UNIFY 代码签名 PFX(base64)+密码写成 GitHub Actions Repository secrets（不打印 secret）。无 gh 时自动下载临时 gh。
#>
param(
    [string]$Repo = 'bgzsdzzl/unify-format',
    [string]$LeafDir = (Join-Path $PSScriptRoot '..\.secrets-unify\leaf-0.1'),
    [string]$Gh = ''
)
$ErrorActionPreference='Stop'

# token（不打印）
$fill = "protocol=https`nhost=github.com`n`n" | git credential fill
$token = ($fill | Select-String 'password=').Line -replace 'password=',''
if(-not $token){ throw "no git credential token for github.com" }
$env:GH_TOKEN = $token

if(-not $Gh){ $Gh = (Get-Command gh -ErrorAction SilentlyContinue).Source }

# 下载临时 gh
if(-not $Gh){
    $tmp = Join-Path ([IO.Path]::GetTempPath()) ("gh_" + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Force -Path $tmp | Out-Null
    $rel = Invoke-RestMethod -Uri 'https://api.github.com/repos/cli/cli/releases/latest' -Headers @{'User-Agent'='opencode';Authorization="Bearer $token"}
    $asset = $rel.assets | Where-Object { $_.name -match 'windows_amd64\.zip$' } | Select-Object -First 1
    if(-not $asset){ throw "no gh windows_amd64 asset" }
    $zip = Join-Path $tmp 'gh.zip'
    Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zip -UseBasicParsing
    Expand-Archive -Path $zip -DestinationPath $tmp -Force
    $Gh = (Get-ChildItem -Recurse -Path $tmp -Filter 'gh.exe' | Select-Object -First 1).FullName
}
if(-not $Gh){ throw "gh not available" }

$b64 = Join-Path $LeafDir 'pfx.b64'
$pass = Join-Path $LeafDir 'pfx.pass'
if(-not (Test-Path $b64)){ throw "missing $b64" }
if(-not (Test-Path $pass)){ throw "missing $pass" }

# sanity: valid base64 PFX
$raw = ([IO.File]::ReadAllText($b64)).Trim()
$null = [Convert]::FromBase64String($raw)

Get-Content -Raw $b64 | & $Gh secret set UNIFY_CODESIGN_PFX_B64 --repo $Repo
Get-Content -Raw $pass | & $Gh secret set UNIFY_CODESIGN_PFX_PASS --repo $Repo
if($LASTEXITCODE -ne 0){ throw "gh secret set failed" }
Write-Host "set UNIFY_CODESIGN_PFX_B64 + UNIFY_CODESIGN_PFX_PASS on $Repo (no secret printed)"
