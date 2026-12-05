# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS
  Render assets/unify_logo.svg -> .ico + NSIS header/welcome BMPs.
  Windows/PowerShell-safe: NO binary piping. Requires ImageMagick 'magick'.
#>
param(
    [string]$Root = (Split-Path -Parent $PSScriptRoot)
)
$ErrorActionPreference = 'Stop'

$svg = Join-Path $Root 'assets/unify_logo.svg'
if (-not (Test-Path $svg)) { throw "missing $svg" }

$magick = (Get-Command magick -ErrorAction SilentlyContinue).Source
if (-not $magick) { throw "ImageMagick 'magick' not found. choco install imagemagick" }

$assets = Join-Path $Root 'assets'
$ico    = Join-Path $assets 'unify_logo.ico'
$header = Join-Path $assets 'unify_logo_header.bmp'
$welcome= Join-Path $assets 'unify_logo_welcome.bmp'

$tmp = Join-Path $env:TEMP ("unify_logo_{0}.png" -f ([guid]::NewGuid().ToString('N')))

try {
    # 1) SVG -> 方形透明 PNG 临时文件（不走 PowerShell 二进制管道）
    & $magick -background none "$svg" -gravity center -resize 512x512 -extent 512x512 "$tmp"
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $tmp)) { throw "magick svg->png failed ($LASTEXITCODE)" }

    # 2) PNG -> 多尺寸 ICO
    & $magick -background none "$tmp" -define icon:auto-resize=256,128,64,48,32,16 "$ico"
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $ico)) { throw "magick png->ico failed ($LASTEXITCODE)" }
} finally {
    if (Test-Path $tmp) { Remove-Item -Force $tmp }
}

# NSIS header (150x57) / welcome (164x314) BMP3，深色底不透明
& $magick -background '#0f0a1e' "$svg" -gravity center -resize 140x47  -extent 150x57  BMP3:"$header"
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $header)) { throw "magick header bmp failed ($LASTEXITCODE)" }

& $magick -background '#0f0a1e' "$svg" -gravity center -resize 154x154 -extent 164x314 BMP3:"$welcome"
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $welcome)) { throw "magick welcome bmp failed ($LASTEXITCODE)" }

Write-Host "icons -> $ico ; $header ; $welcome"
