# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS 每版本签发一个 ECC 子证书（CA=FALSE，codeSigning，90 天），由离线根 CA 签；导出 PFX + base64 + passphrase（放 GitHub Secret，勿提交）。
#>
param(
    [string]$Root = '',
    [Parameter(Mandatory=$true)][string]$Version
)
if(-not $Root){ $Root = Split-Path -Parent $PSScriptRoot }
$ErrorActionPreference='Stop'
$ossl = (Get-Command openssl -ErrorAction SilentlyContinue).Source
foreach($p in @("$env:ProgramFiles\Git\usr\bin\openssl.exe","$env:ProgramFiles(x86)\Git\usr\bin\openssl.exe","$env:ProgramFiles\Git\mingw64\bin\openssl.exe")){
    if(-not $ossl -and (Test-Path $p)){ $ossl=$p; break }
}
if(-not $ossl){ throw "openssl not found" }

$sec = Join-Path $Root '.secrets-unify'
$rootKey = Join-Path $sec 'unify-root-ca.key'
$rootCer = Join-Path $Root 'assets\unify-root-ca.cer'
if(-not (Test-Path $rootKey)){ throw "root key missing: $rootKey" }
if(-not (Test-Path $rootCer)){ throw "root cert missing: $rootCer" }

$work = Join-Path $sec ("leaf-$Version"); New-Item -ItemType Directory -Force -Path $work | Out-Null
$leafKey = Join-Path $work 'leaf.key'
$leafCsr = Join-Path $work 'leaf.csr'
$leafCrt = Join-Path $work 'leaf.crt'
$leafExt = Join-Path $work 'leaf.ext'
$leafPfx = Join-Path $work 'leaf.pfx'
$serial  = Join-Path $work 'ca.srl'

@"
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature
extendedKeyUsage=codeSigning
subjectKeyIdentifier=hash
authorityKeyIdentifier=keyid
"@ | Set-Content -Path $leafExt -Encoding ascii

# ECC P-256 leaf（“新点的”；leaf 3 个月）
& $ossl ecparam -name secp256r1 -genkey -noout -out $leafKey
& $ossl req -new -key $leafKey -sha256 -subj "/CN=UNIFY $Version/O=UNIFY" -out $leafCsr
& $ossl x509 -req -in $leafCsr -CA $rootCer -CAkey $rootKey -CAcreateserial -CAserial $serial `
    -days 90 -sha256 -extfile $leafExt -out $leafCrt

# 随机 PFX 密码；存 Secret UNIFY_CODESIGN_PFX_PASS
$pass = -join ((1..24) | ForEach-Object { '{0:X}' -f (Get-Random -Maximum 16) })
Set-Content -Path (Join-Path $work 'pfx.pass') -Value $pass -NoNewline

& $ossl pkcs12 -export -inkey $leafKey -in $leafCrt -certfile $rootCer -out $leafPfx -passout "pass:$pass"

# base64 PFX；存 Secret UNIFY_CODESIGN_PFX_B64
[Convert]::ToBase64String([IO.File]::ReadAllBytes($leafPfx)) | Set-Content -Path (Join-Path $work 'pfx.b64') -NoNewline

Write-Host "leaf crt -> $leafCrt"
Write-Host "PFX -> $leafPfx ; base64 -> $(Join-Path $work 'pfx.b64') ; pass -> $(Join-Path $work 'pfx.pass')"
Write-Host "Upload secrets: UNIFY_CODESIGN_PFX_B64 + UNIFY_CODESIGN_PFX_PASS (do NOT commit $work)"
