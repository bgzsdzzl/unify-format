# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<# 一次性信任 UNIFY 根证书。需管理员。不自动执行（安装包本身已用叶子证书签名，信任根在前）。 #>
param([string]$Cer = '')
if(-not $Cer){ $Cer = Join-Path (Split-Path -Parent $PSScriptRoot) 'assets\unify-root-ca.cer' }
$ErrorActionPreference='Stop'
if(-not (Test-Path $Cer)){ throw "root cert missing: $Cer" }
certutil -addstore -f Root $Cer | Out-Null
certutil -addstore -f TrustedPublisher $Cer | Out-Null
Write-Host "trusted UNIFY root CA: $Cer"
Write-Output '提示：SmartScreen 声誉是独立的；首次下载仍可能提示，但证书链不再“未知发布者”。'
