# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS 用每版本 ECC 子证书（由离线 UNIFY Root CA 签，CA=FALSE codeSigning 90 天）对产物 Authenticode 签名 + RFC3161 时间戳。
输入 PFX(base64)+密码从 env: UNIFY_CODESIGN_PFX_B64 / UNIFY_CODESIGN_PFX_PASS（GitHub Secret）。
#>
param(
    [Parameter(Mandatory=$true)][string[]]$Paths,
    [string]$PfxB64 = $env:UNIFY_CODESIGN_PFX_B64,
    [string]$PfxPass = $env:UNIFY_CODESIGN_PFX_PASS,
    [string]$TimestampServer = 'http://timestamp.digicert.com',
    [string]$RootCer = ''   # UNIFY Root CA .cer；导入 CurrentUser\Root + TrustedPublisher 供校验/信任
)
$ErrorActionPreference='Stop'
if(-not $PfxB64){ throw "UNIFY_CODESIGN_PFX_B64 missing" }
if(-not $PfxPass){ throw "UNIFY_CODESIGN_PFX_PASS missing" }

$tmp = Join-Path ([IO.Path]::GetTempPath()) ("unify_cs_{0}" -f ([guid]::NewGuid().ToString('N')))
New-Item -ItemType Directory -Force -Path $tmp | Out-Null
$pfxPath = Join-Path $tmp 'leaf.pfx'
$cert = $null
try {
    # robust base64: trim whitespace, support URL-safe, re-pad, or read from file path
    $b64 = $PfxB64.Trim()
    if((Test-Path -LiteralPath $b64 -ErrorAction SilentlyContinue)){ $b64 = ([IO.File]::ReadAllText($b64)).Trim() }
    $b64 = (($b64 -replace '\s','') -replace '-','+' -replace '_','/') -replace '[^A-Za-z0-9+/=]',''
    switch($b64.Length % 4){ 2 { $b64 += '==' } 3 { $b64 += '=' } }
    try { $pfxBytes = [Convert]::FromBase64String($b64) }
    catch { throw "UNIFY_CODESIGN_PFX_B64 invalid base64 (len=$($b64.Length)). Copy pfx.b64 entire single line (no quotes/path/extra chars). $($_.Exception.Message)" }
    [IO.File]::WriteAllBytes($pfxPath, $pfxBytes)
    $cert = New-Object System.Security.Cryptography.X509Certificates.X509Certificate2(
        $pfxPath, $PfxPass,
        [System.Security.Cryptography.X509Certificates.X509KeyStorageFlags]::Exportable)
    if(-not $cert.HasPrivateKey){ throw "PFX has no private key" }

    if($RootCer -and (Test-Path $RootCer)){
        Import-Certificate -FilePath $RootCer -CertStoreLocation 'Cert:\CurrentUser\Root' | Out-Null
        Import-Certificate -FilePath $RootCer -CertStoreLocation 'Cert:\CurrentUser\TrustedPublisher' | Out-Null
    }

    foreach($p in $Paths){
        if(-not (Test-Path $p)){ throw "not found: $p" }
        Set-AuthenticodeSignature -FilePath (Resolve-Path $p).Path -Certificate $cert `
            -HashAlgorithm SHA256 -TimestampServer $TimestampServer | Out-Null
        $s = Get-AuthenticodeSignature $p
        if($s.Status -ne 'Valid'){ throw "signature not Valid: $p -> $($s.Status) $($s.StatusMessage)" }
    }
} finally {
    if(Test-Path $tmp){ Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue }
}
Write-Host "signed $($Paths.Count) artifact(s) (ECC, SHA256, RFC3161 $TimestampServer)"
