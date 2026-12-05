# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS
  Self-sign code artifacts with an ephemeral self-signed CodeSigning certificate.
  NOTE: self-signed != trusted. SmartScreen still warns unless recipients import
  the exported .cer into Trusted Root + Trusted Publishers. For public trust use a CA.
#>
param(
    [Parameter(Mandatory=$true)][string[]]$Paths,
    [string]$Subject = 'CN=UNIFY (self-signed)',
    [string]$CerOut = '',
    [int]$Years = 5,
    [string]$TimestampServer = ''   # 可选；自签名+时间戳仍不等于被信任
)
$ErrorActionPreference = 'Stop'

$cert = New-SelfSignedCertificate `
    -Type CodeSigningCert `
    -Subject $Subject `
    -FriendlyName 'UNIFY self-signed code signing' `
    -CertStoreLocation 'Cert:\CurrentUser\My' `
    -KeyUsage DigitalSignature `
    -KeyExportPolicy Exportable `
    -KeyLength 2048 `
    -HashAlgorithm SHA256 `
    -NotAfter (Get-Date).AddYears($Years)

foreach ($p in $Paths) {
    if (-not (Test-Path $p)) { throw "not found: $p" }
    $splat = @{ FilePath = (Resolve-Path $p).Path; Certificate = $cert; HashAlgorithm = 'SHA256' }
    if ($TimestampServer) { $splat['TimestampServer'] = $TimestampServer }
    Set-AuthenticodeSignature @splat | Out-Null
    if ((Get-AuthenticodeSignature $p).Status -eq 'NotSigned') { throw "signing failed: $p" }
}

if ($CerOut) { Export-Certificate -Cert $cert -FilePath $CerOut -Force | Out-Null }

# 从个人存储清理（不留私钥）
Remove-Item -Path ("Cert:\CurrentUser\My\" + $cert.Thumbprint) -Force -ErrorAction SilentlyContinue
Write-Host "self-signed $($Paths.Count) artifact(s); subject=$Subject"
