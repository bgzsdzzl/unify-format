# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS 用每版本 ECC 子证书（由离线 UNIFY Root CA 签，CA=FALSE codeSigning 90 天）对产物 Authenticode 签名 + RFC3161 时间戳。
输入 PFX(base64)+密码从 env: UNIFY_CODESIGN_PFX_B64 / UNIFY_CODESIGN_PFX_PASS（GitHub Secret）。
RFC3161 时间戳必须有：终验 signature.Status==Valid 且 TimeStamperCertificate 非空；
但**每次时间戳尝试带超时**，且**多个 RFC3161 服务器自动重试/降级**，避免某个 TSA 拖死整条流水线（失败给出清晰错误，而不是无限 hang）。
签名直接调 signtool.exe 原生进程 + WaitForExit(timeout)+Kill()，超时一定杀掉，不会无限卡。
#>
param(
    [Parameter(Mandatory=$true)][string[]]$Paths,
    [string]$PfxB64 = $env:UNIFY_CODESIGN_PFX_B64,
    [string]$PfxPass = $env:UNIFY_CODESIGN_PFX_PASS,
    [string]$TimestampServer = 'http://timestamp.digicert.com',   # 首选 RFC3161 TSA
    [string[]]$TimestampFallbacks = @('http://timestamp.sectigo.com','http://ts.ssl.com'),  # 失败/超时自动降级（不取消时间戳要求）
    [int]$TimeoutSec = 15,                                        # 单次 TSA 尝试超时
    [int]$MaxAttemptsPerServer = 1,                               # 每个 TSA 重试次数
    [string]$RootCer = ''   # UNIFY Root CA .cer；导入 CurrentUser\Root + TrustedPublisher 供校验/信任
)
$ErrorActionPreference='Stop'
if(-not $PfxB64){ throw "UNIFY_CODESIGN_PFX_B64 missing" }
if(-not $PfxPass){ throw "UNIFY_CODESIGN_PFX_PASS missing" }

$tmp = Join-Path ([IO.Path]::GetTempPath()) ("unify_cs_{0}" -f ([guid]::NewGuid().ToString('N')))
New-Item -ItemType Directory -Force -Path $tmp | Out-Null
$pfxPath = Join-Path $tmp 'leaf.pfx'
$cert = $null

function Find-Signtool {
    $st = Get-Command signtool.exe -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
    if($st){ return $st }
    $roots = @("${env:ProgramFiles(x86)}\Windows Kits\10", "${env:ProgramFiles}\Windows Kits\10",
               "${env:ProgramFiles(x86)}\Windows Kits", "${env:ProgramFiles}\Windows Kits", $env:WindowsSdkDir)
    foreach($root in $roots){
        if(-not $root -or -not (Test-Path $root)){ continue }
        $f = Get-ChildItem -Path $root -Recurse -Filter signtool.exe -ErrorAction SilentlyContinue |
             Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
        if($f){ return $f }
    }
    throw "signtool.exe not found (need Windows SDK / signtool)"
}

function ConvertTo-ArgString { param([string[]]$ArgList)
    (@($ArgList) | ForEach-Object { if($_ -match '\s'){ '"' + $_ + '"' } else { $_ } }) -join ' '
}

# 单次带超时的 RFC3161 时间戳签名：signtool.exe 原生进程 + WaitForExit(ms)+Kill()
function Invoke-SigntoolSign {
    param([string]$Signtool,[string]$File,[string]$Pfx,[string]$Pass,[string]$Tsa,[int]$TimeoutSeconds)
    $argString = ConvertTo-ArgString @('sign','/fd','SHA256','/f',$Pfx,'/p',$Pass,'/tr',$Tsa,'/td','SHA256',$File)
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Signtool
    $psi.Arguments = $argString
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.CreateNoWindow = $true
    $proc = [System.Diagnostics.Process]::Start($psi)
    $outTask = $proc.StandardOutput.ReadToEndAsync()
    $errTask = $proc.StandardError.ReadToEndAsync()
    if(-not $proc.WaitForExit($TimeoutSeconds * 1000)){
        try { $proc.Kill() } catch { }
        try { [void]$proc.WaitForExit(1000) } catch { }
        return $false   # timed out -> killed; caller tries next TSA
    }
    try { [void]$proc.WaitForExit() } catch { }
    $exit = $proc.ExitCode
    return ($exit -eq 0)
}

try {
    $signtool = Find-Signtool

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
                Write-Host ("[timestamp] signtool /tr {0} (attempt {1}/{2}) on {3}" -f $tsa,$attempt,$MaxAttemptsPerServer,(Split-Path $resolved -Leaf))
                if(Invoke-SigntoolSign -Signtool $signtool -File $resolved -Pfx $pfxPath -Pass $PfxPass -Tsa $tsa -TimeoutSeconds $TimeoutSec){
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
Write-Host "signed $($Paths.Count) artifact(s) (ECC, SHA256, RFC3161 timestamp REQUIRED, timeout=${TimeoutSec}s, attempts=${MaxAttemptsPerServer}, fallbacks=$($TimestampFallbacks.Count))"
