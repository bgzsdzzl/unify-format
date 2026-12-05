# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS osslsigncode 签名 + **本地 built-in RFC3161 TSA（无远端时间戳、不 hang）**。
代码签名证书: PFX(base64)+密码 env: UNIFY_CODESIGN_PFX_B64 / UNIFY_CODESIGN_PFX_PASS。
TSA（你用离线 UNIFY Root CA 签的 EKU=timeStamping 证书 + 私钥）base64 env: UNIFY_TSA_KEY_B64 / UNIFY_TSA_CERT_B64（也可给文件路径）。
终验 osslsigncode verify -CAfile root -TSA-CAfile root；root CA .cer 默认 assets\unify-root-ca.cer。
#>
param(
    [Parameter(Mandatory=$true)][string[]]$Paths,
    [string]$PfxB64 = $env:UNIFY_CODESIGN_PFX_B64,
    [string]$PfxPass = $env:UNIFY_CODESIGN_PFX_PASS,
    [string]$TsaKeyB64 = $env:UNIFY_TSA_KEY_B64,
    [string]$TsaCertB64 = $env:UNIFY_TSA_CERT_B64,
    [string]$TsaKeyPass = $env:UNIFY_TSA_KEY_PASS,
    [string]$RootCer = '',
    [int]$TimeoutSec = 60,
    [string]$OsslSigncode = $env:UNIFY_OSSLSIGNCODE
)
$ErrorActionPreference='Stop'
if(-not $PfxB64){ throw "UNIFY_CODESIGN_PFX_B64 missing" }
if(-not $PfxPass){ throw "UNIFY_CODESIGN_PFX_PASS missing" }
if(-not $TsaKeyB64){ throw "UNIFY_TSA_KEY_B64 missing" }
if(-not $TsaCertB64){ throw "UNIFY_TSA_CERT_B64 missing" }

function Find-OsslSigncode {
    if($OsslSigncode -and (Test-Path $OsslSigncode)){ return $OsslSigncode }
    $c = Get-Command osslsigncode.exe,osslsigncode -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source
    if($c){ return $c }
    # winget machine-scope install location
    $wg = 'C:\Program Files\WinGet\Packages'
    if(Test-Path $wg){
        $f = Get-ChildItem -Path $wg -Filter osslsigncode.exe -ErrorAction SilentlyContinue -Recurse | Select-Object -First 1 -ExpandProperty FullName
        if($f){ return $f }
    }
    throw "osslsigncode.exe not found (install: choco install osslsigncode / winget install MichalTrojnara.osslsigncode)"
}
$ossl = Find-OsslSigncode

$tmp = Join-Path ([IO.Path]::GetTempPath()) ("unify_ossl_{0}" -f ([guid]::NewGuid().ToString('N')))
New-Item -ItemType Directory -Force -Path $tmp | Out-Null

function ConvertTo-ArgString { param([string[]]$ArgList)
    (@($ArgList) | ForEach-Object { if($_ -match '\s'){ '"' + $_ + '"' } else { $_ } }) -join ' '
}
function Invoke-Ossl {
    param([string[]]$ArgList,[int]$TimeoutSeconds=60)
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $ossl; $psi.Arguments = ConvertTo-ArgString $ArgList
    $psi.UseShellExecute=$false; $psi.RedirectStandardOutput=$true; $psi.RedirectStandardError=$true; $psi.CreateNoWindow=$true
    $proc = [System.Diagnostics.Process]::Start($psi)
    $o = $proc.StandardOutput.ReadToEndAsync(); $e = $proc.StandardError.ReadToEndAsync()
    if(-not $proc.WaitForExit($TimeoutSeconds*1000)){ try{$proc.Kill()}catch{}; return @{ok=$false; out='timeout'} }
    try { [void]$proc.WaitForExit() } catch {}
    return @{ ok=($proc.ExitCode -eq 0); out=($o.Result + $e.Result); code=$proc.ExitCode }
}

function Decode-SecretToFile { param([string]$Value,[string]$OutPath)
    if(Test-Path -LiteralPath $Value -ErrorAction SilentlyContinue){ Copy-Item $Value $OutPath -Force; return }
    $s = ($Value -replace '\s','')
    try { [IO.File]::WriteAllBytes($OutPath, [Convert]::FromBase64String($s)) }
    catch { [IO.File]::WriteAllText($OutPath, $Value) }   # allow raw PEM
}

try {
    Write-Host "[ossl] osslsigncode=$ossl"
    # decode code-signing PFX (robust base64)
    $b64 = $PfxB64.Trim()
    if((Test-Path -LiteralPath $b64 -ErrorAction SilentlyContinue)){ $b64 = ([IO.File]::ReadAllText($b64)).Trim() }
    $b64 = (($b64 -replace '\s','') -replace '-','+' -replace '_','/') -replace '[^A-Za-z0-9+/=]',''
    switch($b64.Length % 4){ 2 { $b64 += '==' } 3 { $b64 += '=' } }
    $pfxPath = Join-Path $tmp 'leaf.pfx'; [IO.File]::WriteAllBytes($pfxPath, [Convert]::FromBase64String($b64))

    # decode TSA key + cert
    $tsaKeyPath = Join-Path $tmp 'tsa.key'; $tsaCertPath = Join-Path $tmp 'tsa.crt'
    Decode-SecretToFile -Value $TsaKeyB64 -OutPath $tsaKeyPath
    Decode-SecretToFile -Value $TsaCertB64 -OutPath $tsaCertPath

    # trusted root CA
    if(-not $RootCer){ $RootCer = Join-Path $PSScriptRoot '..\assets\unify-root-ca.cer' }
    $rootCerPath = (Resolve-Path $RootCer).Path
    $cafile = $rootCerPath

    foreach($p in $Paths){
        if(-not (Test-Path $p)){ throw "not found: $p" }
        $resolved = (Resolve-Path $p).Path
        $signedTmp = Join-Path $tmp ((Split-Path $resolved -Leaf) + '.signed')
        # -pkcs12 + -pass for PFX; TSA key (ours) is unencrypted PEM
        $args = @('sign','-pkcs12',$pfxPath,'-pass',$PfxPass,'-h','sha256',
                  '-TSA-key',$tsaKeyPath,'-TSA-certs',$tsaCertPath,'-in',$resolved,'-out',$signedTmp)
        Write-Host ("[ossl] signing + built-in RFC3161 timestamp: {0}" -f (Split-Path $resolved -Leaf))
        $r = Invoke-Ossl -ArgList $args -TimeoutSeconds $TimeoutSec
        if(-not $r.ok){ throw "osslsigncode sign failed: $($r.out)" }
        Copy-Item $signedTmp $resolved -Force

        # verify signature + TSA timestamp (no remote); root trusted
        $v = Invoke-Ossl -ArgList @('verify','-in',$resolved,'-CAfile',$cafile,'-TSA-CAfile',$cafile) -TimeoutSeconds $TimeoutSec
        if(-not $v.ok){ throw "osslsigncode verify failed: $($v.out)" }
        if($v.out -notmatch 'Signature verification:\s*ok'){ throw "signature not ok: $($v.out)" }
        if($v.out -notmatch 'Timestamp Server Signature verification:\s*ok'){ throw "RFC3161 timestamp verify failed: $($v.out)" }
        Write-Host ("signed + RFC3161 timestamped (local TSA, no remote): {0}" -f (Split-Path $resolved -Leaf))
    }
} finally {
    if(Test-Path $tmp){ Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue }
}
Write-Host "signed $($Paths.Count) artifact(s) (osslsigncode, ECC/SHA256, built-in RFC3161 TSA, no remote timestamp, verified)"
