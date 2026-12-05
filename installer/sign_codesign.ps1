# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS 用每版本 ECC 子证书（由离线 UNIFY Root CA 签，CA=FALSE codeSigning 90 天）对产物 Authenticode 签名 + RFC3161 时间戳。
输入 PFX(base64)+密码从 env: UNIFY_CODESIGN_PFX_B64 / UNIFY_CODESIGN_PFX_PASS（GitHub Secret）。
RFC3161 时间戳必须有：仍要求 signature.Status==Valid 且 TimeStamperCertificate 非空；
但**每次时间戳尝试带超时**，且**多个 RFC3161 服务器自动重试/降级**，避免某个 TSA 拖死整条流水线（失败给出清晰错误，而不是无限 hang）。
#>
param(
    [Parameter(Mandatory=$true)][string[]]$Paths,
    [string]$PfxB64 = $env:UNIFY_CODESIGN_PFX_B64,
    [string]$PfxPass = $env:UNIFY_CODESIGN_PFX_PASS,
    [string]$TimestampServer = 'http://timestamp.digicert.com',   # 首选 RFC3161 TSA
    [string[]]$TimestampFallbacks = @('http://timestamp.sectigo.com','http://ts.ssl.com'),  # 失败/超时自动降级（不取消时间戳要求）
    [int]$TimeoutSec = 45,                                        # 单次 TSA 尝试超时
    [int]$MaxAttemptsPerServer = 2,                               # 每个 TSA 重试次数
    [string]$RootCer = ''   # UNIFY Root CA .cer；导入 CurrentUser\Root + TrustedPublisher 供校验/信任
)
$ErrorActionPreference='Stop'
if(-not $PfxB64){ throw "UNIFY_CODESIGN_PFX_B64 missing" }
if(-not $PfxPass){ throw "UNIFY_CODESIGN_PFX_PASS missing" }

$tmp = Join-Path ([IO.Path]::GetTempPath()) ("unify_cs_{0}" -f ([guid]::NewGuid().ToString('N')))
New-Item -ItemType Directory -Force -Path $tmp | Out-Null
$pfxPath = Join-Path $tmp 'leaf.pfx'
$cert = $null

# 单次带超时的 RFC3161 时间戳签名（在子作业里跑 Set-AuthenticodeSignature，超时 Stop-Job，不会无限 hang）
function Invoke-TimestampedSign {
    param([string]$File,[string]$Pfx,[string]$Pass,[string]$Tsa,[int]$TimeoutSeconds)
    $job = Start-Job -ScriptBlock {
        param($f,$pfx,$pass,$tsa)
        $c = New-Object System.Security.Cryptography.X509Certificates.X509Certificate2(
            $pfx, $pass, [System.Security.Cryptography.X509Certificates.X509KeyStorageFlags]::Exportable)
        Set-AuthenticodeSignature -FilePath $f -Certificate $c -HashAlgorithm SHA256 `
            -TimestampServer $tsa -ErrorAction Stop | Out-Null
    } -ArgumentList $File,$Pfx,$Pass,$Tsa
    $done = Wait-Job $job -Timeout $TimeoutSeconds
    $ok = $false
    if($done){
        try { Receive-Job $job -ErrorAction Stop; $ok = ($job.State -eq 'Completed') }
        catch { $ok = $false }
    } else {
        try { Stop-Job $job -ErrorAction SilentlyContinue } catch { }
    }
    Remove-Job $job -Force -ErrorAction SilentlyContinue
    return $ok
}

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

    # 时间戳服务器列表：首选 + 降级；时间戳仍必须成功，只是不再被单一 TSA 无限拖死
    $tsaList = @($TimestampServer) + @($TimestampFallbacks) | Where-Object { $_ } | Select-Object -Unique

    foreach($p in $Paths){
        if(-not (Test-Path $p)){ throw "not found: $p" }
        $resolved = (Resolve-Path $p).Path

        $stamped = $false
        $usedTsa = ''
        foreach($tsa in $tsaList){
            for($attempt=1; $attempt -le $MaxAttemptsPerServer; $attempt++){
                Write-Host ("[timestamp] trying {0} (attempt {1}/{2}) on {3}" -f $tsa,$attempt,$MaxAttemptsPerServer,(Split-Path $resolved -Leaf))
                if(Invoke-TimestampedSign -File $resolved -Pfx $pfxPath -Pass $PfxPass -Tsa $tsa -TimeoutSeconds $TimeoutSec){
                    # 父进程复核：Valid + 确实带 RFC3161 时间戳
                    $chk = Get-AuthenticodeSignature $resolved
                    if($chk.Status -eq 'Valid' -and $chk.TimeStamperCertificate){ $stamped=$true; $usedTsa=$tsa; break }
                }
            }
            if($stamped){ break }
        }
        if(-not $stamped){ throw "RFC3161 timestamped signing failed (no reachable timestamp server, or signature not Valid): $resolved ; tried: $($tsaList -join ', ')" }

        # 终验（时间戳必须有 + Valid）
        $s = Get-AuthenticodeSignature $resolved
        if($s.Status -ne 'Valid'){ throw "signature not Valid: $resolved -> $($s.Status) $($s.StatusMessage)" }
        if(-not $s.TimeStamperCertificate){ throw "no RFC3161 timestamp on $resolved" }
        Write-Host ("signed + RFC3161 timestamped via {0}: {1}" -f $usedTsa,(Split-Path $resolved -Leaf))
    }
} finally {
    if(Test-Path $tmp){ Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue }
}
Write-Host "signed $($Paths.Count) artifact(s) (ECC, SHA256, RFC3161 timestamp REQUIRED, timeout=${TimeoutSec}s, fallbacks=$($TimestampFallbacks.Count))"
