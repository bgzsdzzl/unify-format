# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS 生成 UNIFY 离线根 CA（ECC，5 年）。只把公钥 .cer 提交进仓库；私钥留在 .secrets-unify，永不提交。
#>
param([string]$Root = '')
if(-not $Root){ $Root = Split-Path -Parent $PSScriptRoot }
$ErrorActionPreference='Stop'
$ossl = (Get-Command openssl -ErrorAction SilentlyContinue).Source
foreach($p in @("$env:ProgramFiles\Git\usr\bin\openssl.exe","$env:ProgramFiles(x86)\Git\usr\bin\openssl.exe","$env:ProgramFiles\Git\mingw64\bin\openssl.exe")){
    if(-not $ossl -and (Test-Path $p)){ $ossl=$p; break }
}
if(-not $ossl){ throw "openssl not found" }

$sec = Join-Path $Root '.secrets-unify'
New-Item -ItemType Directory -Force -Path $sec | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $Root 'assets') | Out-Null

$rootKey = Join-Path $sec 'unify-root-ca.key'
$rootCer = Join-Path $Root 'assets\unify-root-ca.cer'
if(Test-Path $rootKey){ throw "root key already exists: $rootKey (won't overwrite)" }

# ECC P-384 root CA（“新点的”；root 5 年）
& $ossl ecparam -name secp384r1 -genkey -noout -out $rootKey
& $ossl req -new -x509 -key $rootKey -sha384 -days 1826 `
    -subj "/CN=UNIFY Root CA/O=UNIFY" `
    -addext "basicConstraints=critical,CA:TRUE,pathlen:0" `
    -addext "keyUsage=critical,keyCertSign,cRLSign" `
    -addext "subjectKeyIdentifier=hash" `
    -out $rootCer

Write-Host "root public cert -> $rootCer"
Write-Host "root PRIVATE key (offline, NOT commit) -> $rootKey"
