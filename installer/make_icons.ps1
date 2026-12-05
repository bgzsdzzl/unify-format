# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
<#
.SYNOPSIS
  Render assets/unify_logo.svg -> .ico + NSIS header/welcome BMPs.
  Requires ImageMagick (magick). Used on CI before makensis.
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
$ico = Join-Path $assets 'unify_logo.ico'
$header = Join-Path $assets 'unify_logo_header.bmp'
$welcome = Join-Path $assets 'unify_logo_welcome.bmp'

# 方形 ICO（多尺寸），透明底居中
& $magick -background none $svg -gravity center -resize 512x512 -extent 512x512 PNG32:- |
    & $magick -background none - -define icon:auto-resize=256,128,64,48,32,16 $ico

# NSIS header (150x57) / welcome (164x314) BMP3，深色底不透明
& $magick -background '#0f0a1e' $svg -gravity center -resize 140x47 -extent 150x57 BMP3:$header
& $magick -background '#0f0a1e' $svg -gravity center -resize 154x154 -extent 164x314 BMP3:$welcome

Write-Host "icons -> $ico ; $header ; $welcome"
