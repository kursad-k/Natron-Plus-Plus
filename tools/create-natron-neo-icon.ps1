param(
    [string]$SourceRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$imagesDirectory = Join-Path $SourceRoot 'Gui\Resources\Images'
$sourcePng = Join-Path $imagesDirectory 'natronIcon256_linux.png'
$sourceSvg = Join-Path $imagesDirectory 'natronIcon.svg'
$outputPng = Join-Path $imagesDirectory 'natronNeoIcon256.png'
$outputIco = Join-Path $imagesDirectory 'natronNeoIcon256_windows.ico'
$outputSvg = Join-Path $imagesDirectory 'natronNeoIcon.svg'

if (-not (Test-Path -LiteralPath $sourcePng) -or -not (Test-Path -LiteralPath $sourceSvg)) {
    throw 'The original Natron icon sources were not found.'
}

$sourceImage = [Drawing.Image]::FromFile($sourcePng)

function New-NatronNeoBitmap {
    param([Parameter(Mandatory)][int]$Size)

    $bitmap = [Drawing.Bitmap]::new($Size, $Size, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics = [Drawing.Graphics]::FromImage($bitmap)
    $graphics.Clear([Drawing.Color]::Transparent)
    $graphics.CompositingMode = [Drawing.Drawing2D.CompositingMode]::SourceOver
    $graphics.CompositingQuality = [Drawing.Drawing2D.CompositingQuality]::HighQuality
    $graphics.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $graphics.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $graphics.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $graphics.DrawImage($sourceImage, [Drawing.Rectangle]::new(0, 0, $Size, $Size))

    # A dark badge protects the turquoise N from the mixed light/dark logo.
    # Its 38% diameter stays legible at 16px without dominating the icon.
    [single]$centerX = $Size * 0.79
    [single]$centerY = $Size * 0.21
    [single]$radius = $Size * 0.19
    [single]$diameter = $radius * 2
    [single]$badgeX = $centerX - $radius
    [single]$badgeY = $centerY - $radius

    $badgeBrush = [Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(238, 26, 31, 34))
    $borderWidth = [Math]::Max(1.0, $Size * 0.016)
    $borderPen = [Drawing.Pen]::new([Drawing.Color]::FromArgb(210, 220, 225, 226), $borderWidth)
    $graphics.FillEllipse($badgeBrush, $badgeX, $badgeY, $diameter, $diameter)
    $graphics.DrawEllipse($borderPen, $badgeX, $badgeY, $diameter, $diameter)

    $nWidth = [Math]::Max(1.15, $Size * 0.052)
    $nPen = [Drawing.Pen]::new([Drawing.Color]::FromArgb(255, 34, 220, 203), $nWidth)
    $nPen.StartCap = [Drawing.Drawing2D.LineCap]::Round
    $nPen.EndCap = [Drawing.Drawing2D.LineCap]::Round
    $nPen.LineJoin = [Drawing.Drawing2D.LineJoin]::Round

    [single]$left = $centerX - ($radius * 0.42)
    [single]$right = $centerX + ($radius * 0.42)
    [single]$top = $centerY - ($radius * 0.48)
    [single]$bottom = $centerY + ($radius * 0.48)
    $graphics.DrawLine($nPen, $left, $bottom, $left, $top)
    $graphics.DrawLine($nPen, $left, $top, $right, $bottom)
    $graphics.DrawLine($nPen, $right, $bottom, $right, $top)

    $nPen.Dispose()
    $borderPen.Dispose()
    $badgeBrush.Dispose()
    $graphics.Dispose()
    return $bitmap
}

try {
    $preview = New-NatronNeoBitmap -Size 256
    try {
        $preview.Save($outputPng, [Drawing.Imaging.ImageFormat]::Png)
    } finally {
        $preview.Dispose()
    }

    $sizes = @(256, 64, 48, 32, 16)
    $entries = @()
    foreach ($size in $sizes) {
        $bitmap = New-NatronNeoBitmap -Size $size
        $stream = [IO.MemoryStream]::new()
        try {
            $bitmap.Save($stream, [Drawing.Imaging.ImageFormat]::Png)
            $entries += [pscustomobject]@{
                Size = $size
                Bytes = $stream.ToArray()
            }
        } finally {
            $stream.Dispose()
            $bitmap.Dispose()
        }
    }

    $file = [IO.File]::Open($outputIco, [IO.FileMode]::Create, [IO.FileAccess]::Write)
    $writer = [IO.BinaryWriter]::new($file)
    try {
        $writer.Write([uint16]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]$entries.Count)

        [uint32]$offset = 6 + (16 * $entries.Count)
        foreach ($entry in $entries) {
            [byte]$sizeByte = if ($entry.Size -eq 256) { 0 } else { $entry.Size }
            $writer.Write($sizeByte)
            $writer.Write($sizeByte)
            $writer.Write([byte]0)
            $writer.Write([byte]0)
            $writer.Write([uint16]1)
            $writer.Write([uint16]32)
            $writer.Write([uint32]$entry.Bytes.Length)
            $writer.Write($offset)
            $offset += [uint32]$entry.Bytes.Length
        }
        foreach ($entry in $entries) {
            $writer.Write([byte[]]$entry.Bytes)
        }
    } finally {
        $writer.Dispose()
        $file.Dispose()
    }

    $badgeSvg = @'

	<!-- Natron Neo badge: dark field with a turquoise N. -->
	<g id="NATRON_NEO_BADGE">
		<circle cx="404.48" cy="107.52" r="97.28" fill="#1A1F22" fill-opacity="0.933" stroke="#DCE1E2" stroke-opacity="0.824" stroke-width="8.192"/>
		<path d="M363.622 157.133V57.907L445.338 157.133V57.907" fill="none" stroke="#22DCCB" stroke-width="26.624" stroke-linecap="round" stroke-linejoin="round"/>
	</g>
'@
    $originalSvg = [IO.File]::ReadAllText($sourceSvg, [Text.Encoding]::GetEncoding(28591))
    $neoSvg = $originalSvg.Replace('</svg>', $badgeSvg + [Environment]::NewLine + '</svg>')
    [IO.File]::WriteAllText($outputSvg, $neoSvg, [Text.Encoding]::GetEncoding(28591))

    Write-Output "Created $outputSvg"
    Write-Output "Created $outputPng"
    Write-Output "Created $outputIco"
} finally {
    $sourceImage.Dispose()
}
