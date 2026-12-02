# Rebuild ShibaKit PNG and multi-size ICO assets from a square source PNG.
param(
    [Parameter(Mandatory = $true)]
    [string]$Source
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

if (-not (Test-Path -LiteralPath $Source -PathType Leaf)) {
    throw "Source PNG not found: $Source"
}

$sourceImage = [Drawing.Bitmap]::new((Resolve-Path -LiteralPath $Source).Path)
if ($sourceImage.Width -ne $sourceImage.Height) {
    $sourceImage.Dispose()
    throw "Source image must be square, got $($sourceImage.Width)x$($sourceImage.Height)."
}

function New-ResizedIcon([Drawing.Bitmap]$src, [int]$size) {
    $image = [Drawing.Bitmap]::new($size, $size, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [Drawing.Graphics]::FromImage($image)
    try {
        $g.Clear([Drawing.Color]::Transparent)
        $g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $g.CompositingQuality = [Drawing.Drawing2D.CompositingQuality]::HighQuality
        $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::HighQuality
        $g.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $g.DrawImage($src, 0, 0, $size, $size)
    } finally {
        $g.Dispose()
    }
    return $image
}

try {
    $sizes = @(16, 20, 24, 32, 40, 48, 64, 128, 256)
    $entries = @()
    $previewPath = Join-Path (Split-Path $PSScriptRoot -Parent) 'docs\previews\shibakit-icon.png'
    foreach ($size in $sizes) {
        $image = New-ResizedIcon $sourceImage $size
        $stream = [IO.MemoryStream]::new()
        try {
            $image.Save($stream, [Drawing.Imaging.ImageFormat]::Png)
            $entries += ,$stream.ToArray()
            if ($size -eq 256) {
                $image.Save((Join-Path $PSScriptRoot 'ShibaKit.png'), [Drawing.Imaging.ImageFormat]::Png)
                $image.Save($previewPath, [Drawing.Imaging.ImageFormat]::Png)
            }
        } finally {
            $image.Dispose()
            $stream.Dispose()
        }
    }

    $file = [IO.File]::Create((Join-Path $PSScriptRoot 'ShibaKit.ico'))
    $writer = [IO.BinaryWriter]::new($file)
    try {
        $writer.Write([uint16]0); $writer.Write([uint16]1); $writer.Write([uint16]$sizes.Count)
        $offset = 6 + 16 * $sizes.Count
        for ($i = 0; $i -lt $sizes.Count; $i++) {
            $dimension = if ($sizes[$i] -eq 256) { 0 } else { $sizes[$i] }
            $writer.Write([byte]$dimension); $writer.Write([byte]$dimension)
            $writer.Write([byte]0); $writer.Write([byte]0)
            $writer.Write([uint16]1); $writer.Write([uint16]32)
            $writer.Write([uint32]$entries[$i].Length); $writer.Write([uint32]$offset)
            $offset += $entries[$i].Length
        }
        foreach ($entry in $entries) { $writer.Write([byte[]]$entry) }
    } finally {
        $writer.Dispose()
    }

    foreach ($item in @(@('Logo.png', 150), @('SmallLogo.png', 44))) {
        $image = New-ResizedIcon $sourceImage ([int]$item[1])
        try {
            $image.Save((Join-Path $PSScriptRoot $item[0]), [Drawing.Imaging.ImageFormat]::Png)
        } finally {
            $image.Dispose()
        }
    }
} finally {
    $sourceImage.Dispose()
}
