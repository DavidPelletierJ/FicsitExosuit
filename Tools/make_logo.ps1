# Draws the FICSIT Exosuit logo (Publishing/Logo512.png) and mod icon (Resources/Icon128.png) from the mod's red suit
# icon. The suit icon is the one the mod recolors in game; it's saved to
# %LOCALAPPDATA%\FactoryGame\Saved\FicsitPowerArmor\Icons\Suit.png when the game runs with the mod.
#
#   powershell -ExecutionPolicy Bypass -File Tools\make_logo.ps1
param(
	[string]$SuitIcon = "$env:LOCALAPPDATA\FactoryGame\Saved\FicsitPowerArmor\Icons\Suit.png",
	[string]$ModDir = (Split-Path $PSScriptRoot -Parent),
	[string]$MasterDir = ""
)
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = "Stop"
$S = 1024

function C([int]$a, [int]$r, [int]$g, [int]$b) { [Drawing.Color]::FromArgb($a, $r, $g, $b) }

function New-Canvas {
	$bmp = New-Object Drawing.Bitmap $S, $S, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
	$g = [Drawing.Graphics]::FromImage($bmp)
	$g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
	$g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
	$g.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
	$g.CompositingQuality = [Drawing.Drawing2D.CompositingQuality]::HighQuality
	$g.TextRenderingHint = [Drawing.Text.TextRenderingHint]::AntiAliasGridFit
	return , @($bmp, $g)
}

# Pointy-top hexagon.
function Hex([float]$cx, [float]$cy, [float]$r) {
	$pts = New-Object 'Drawing.PointF[]' 6
	for ($i = 0; $i -lt 6; $i++) {
		$a = [Math]::PI / 180 * (60 * $i - 90)
		$pts[$i] = New-Object Drawing.PointF ([float]($cx + $r * [Math]::Cos($a))), ([float]($cy + $r * [Math]::Sin($a)))
	}
	return , $pts
}

function HexPath([float]$cx, [float]$cy, [float]$r) {
	$p = New-Object Drawing.Drawing2D.GraphicsPath
	$p.AddPolygon((Hex $cx $cy $r))
	return $p
}

function Glow-Pen($g, $path, [Drawing.Color]$color, [int]$maxWidth, [int]$steps, [int]$alpha) {
	for ($i = $steps; $i -ge 1; $i--) {
		$w = [float]($maxWidth * $i / $steps)
		$pen = New-Object Drawing.Pen (C $alpha $color.R $color.G $color.B), $w
		$pen.LineJoin = [Drawing.Drawing2D.LineJoin]::Round
		$g.DrawPath($pen, $path)
		$pen.Dispose()
	}
}

function Radial-Glow($g, [float]$cx, [float]$cy, [float]$rx, [float]$ry, [Drawing.Color]$center) {
	$p = New-Object Drawing.Drawing2D.GraphicsPath
	$p.AddEllipse($cx - $rx, $cy - $ry, 2 * $rx, 2 * $ry)
	$b = New-Object Drawing.Drawing2D.PathGradientBrush $p
	$b.CenterColor = $center
	$b.SurroundColors = @((C 0 $center.R $center.G $center.B))
	$g.FillPath($b, $p)
	$b.Dispose(); $p.Dispose()
}

# Text as a path with extra letter spacing, centered on cx with its top at top.
function Text-Path([string]$text, [string]$family, [Drawing.FontStyle]$style, [float]$em, [float]$spacing, [float]$cx, [float]$top) {
	$ff = New-Object Drawing.FontFamily $family
	$fmt = [Drawing.StringFormat]::GenericTypographic
	$all = New-Object Drawing.Drawing2D.GraphicsPath
	$all.FillMode = [Drawing.Drawing2D.FillMode]::Winding  # overlapping glyph contours would punch holes
	$x = 0.0
	foreach ($ch in $text.ToCharArray()) {
		$one = New-Object Drawing.Drawing2D.GraphicsPath
		$one.FillMode = [Drawing.Drawing2D.FillMode]::Winding
		$one.AddString([string]$ch, $ff, [int]$style, $em, (New-Object Drawing.PointF 0, 0), $fmt)
		$bounds = $one.GetBounds()
		$m = New-Object Drawing.Drawing2D.Matrix
		$m.Translate([float]($x - $bounds.X), 0)
		$one.Transform($m)
		$all.AddPath($one, $false)
		$x += $bounds.Width + $spacing
		$one.Dispose()
	}
	$b = $all.GetBounds()
	$m = New-Object Drawing.Drawing2D.Matrix
	$m.Translate([float]($cx - $b.X - $b.Width / 2), [float]($top - $b.Y))
	$all.Transform($m)
	return $all
}

function Draw-Logo([bool]$withBanner) {
	$canvas = New-Canvas; $bmp = $canvas[0]; $g = $canvas[1]
	$suit = [Drawing.Image]::FromFile($SuitIcon)

	if ($withBanner) { $cx = 512; $cy = 430; $R = 372; $suitSize = 540; $suitY = 405 }
	else { $cx = 512; $cy = 512; $R = 470; $suitSize = 700; $suitY = 500 }

	# Background: deep blue-black, warm light behind the emblem, faint hex grid, dark vignette.
	$bg = New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.Point 0, 0), (New-Object Drawing.Point 0, $S), (C 255 20 27 40), (C 255 5 7 11)
	$g.FillRectangle($bg, 0, 0, $S, $S); $bg.Dispose()
	Radial-Glow $g $cx $cy 560 520 (C 55 255 110 40)
	$gridPen = New-Object Drawing.Pen (C 22 255 255 255), 1.5
	$hr = 36.0; $dx = [Math]::Sqrt(3) * $hr; $dy = 1.5 * $hr
	for ($row = -1; $row -lt ($S / $dy + 2); $row++) {
		for ($col = -1; $col -lt ($S / $dx + 2); $col++) {
			$x = $col * $dx + (($row % 2) * $dx / 2); $y = $row * $dy
			$g.DrawPolygon($gridPen, (Hex $x $y $hr))
		}
	}
	$gridPen.Dispose()
	$vp = New-Object Drawing.Drawing2D.GraphicsPath
	$vp.AddEllipse(-320, -320, $S + 640, $S + 640)
	$vb = New-Object Drawing.Drawing2D.PathGradientBrush $vp
	$vb.CenterColor = (C 0 0 0 0); $vb.SurroundColors = @((C 255 0 0 0)); $vb.FocusScales = New-Object Drawing.PointF 0.45, 0.45
	$g.FillPath($vb, $vp); $vb.Dispose(); $vp.Dispose()

	# Emblem: orange glow, dark plate, rings, red energy behind the suit.
	$hex = HexPath $cx $cy $R
	Glow-Pen $g $hex (C 255 255 120 30) 90 14 9
	$plate = New-Object Drawing.Drawing2D.PathGradientBrush $hex
	$plate.CenterColor = (C 255 30 40 56); $plate.SurroundColors = @((C 255 9 12 18))
	$g.FillPath($plate, $hex); $plate.Dispose()
	$g.SetClip($hex)
	foreach ($k in @(0.86, 0.68, 0.5)) {
		$ring = New-Object Drawing.Pen (C 28 255 150 60), 2
		$g.DrawPolygon($ring, (Hex $cx $cy ($R * $k))); $ring.Dispose()
	}
	# Diagonal scan lines across the plate.
	$scan = New-Object Drawing.Pen (C 10 255 255 255), 2
	for ($i = -$S; $i -lt 2 * $S; $i += 14) { $g.DrawLine($scan, $i, 0, $i + $S, $S) }
	$scan.Dispose()
	# Sunburst behind the suit: thin warm rays, then a soft amber halo.
	$ray = New-Object Drawing.SolidBrush (C 20 255 180 90)
	for ($i = 0; $i -lt 36; $i += 2) {
		$g.FillPie($ray, [float]($cx - $S), [float]($suitY - $S), [float](2 * $S), [float](2 * $S), [float]($i * 10), [float]5)
	}
	$ray.Dispose()
	Radial-Glow $g $cx ($suitY + 10) ($suitSize * 0.62) ($suitSize * 0.55) (C 110 255 130 40)
	Radial-Glow $g $cx ($suitY + 10) ($suitSize * 0.34) ($suitSize * 0.3) (C 90 255 215 150)
	# Soft shadow under the suit so it sits on the light.
	Radial-Glow $g ($cx + $suitSize * 0.02) ($suitY + $suitSize * 0.2) ($suitSize * 0.38) ($suitSize * 0.1) (C 120 0 0 0)
	$g.ResetClip()

	$g.DrawImage($suit, [float]($cx - $suitSize / 2), [float]($suitY - $suitSize / 2), [float]$suitSize, [float]$suitSize)

	# Border: orange-to-red gradient frame, thin inner ring, bolts on the corners.
	$frameBrush = New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.PointF $cx, ($cy - $R)), (New-Object Drawing.PointF $cx, ($cy + $R)), (C 255 255 190 80), (C 255 230 50 35)
	$frame = New-Object Drawing.Pen $frameBrush, ([float]($R * 0.045))
	$frame.LineJoin = [Drawing.Drawing2D.LineJoin]::Miter
	$g.DrawPath($frame, $hex); $frame.Dispose(); $frameBrush.Dispose()
	$inner = New-Object Drawing.Pen (C 170 255 175 90), 3
	$g.DrawPolygon($inner, (Hex $cx $cy ($R * 0.93))); $inner.Dispose()
	foreach ($pt in (Hex $cx $cy $R)) {
		$boltR = $R * 0.032
		Radial-Glow $g $pt.X $pt.Y ($boltR * 3.5) ($boltR * 3.5) (C 160 255 200 110)
		$bolt = New-Object Drawing.SolidBrush (C 255 255 226 170)
		$g.FillEllipse($bolt, $pt.X - $boltR, $pt.Y - $boltR, 2 * $boltR, 2 * $boltR); $bolt.Dispose()
	}

	if ($withBanner) {
		# Banner across the bottom, slanted ends, hazard stripes, then the name.
		$top = 742; $bottom = 938; $left = 96; $right = 928; $slant = 46
		$banner = New-Object Drawing.Drawing2D.GraphicsPath
		$banner.AddPolygon(@(
			(New-Object Drawing.PointF ($left + $slant), $top), (New-Object Drawing.PointF $right, $top),
			(New-Object Drawing.PointF ($right - $slant), $bottom), (New-Object Drawing.PointF $left, $bottom)))
		Glow-Pen $g $banner (C 255 255 110 30) 40 8 10
		$bb = New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.Point 0, $top), (New-Object Drawing.Point 0, $bottom), (C 250 24 30 42), (C 250 8 10 15)
		$g.FillPath($bb, $banner); $bb.Dispose()
		$g.SetClip($banner)
		$stripe = New-Object Drawing.SolidBrush (C 255 255 150 40)
		foreach ($sx in @(($left + 18), ($left + 58), ($right - 98), ($right - 58))) {
			$g.FillPolygon($stripe, @(
				(New-Object Drawing.PointF ($sx + $slant), $top), (New-Object Drawing.PointF ($sx + $slant + 20), $top),
				(New-Object Drawing.PointF ($sx + 20), $bottom), (New-Object Drawing.PointF $sx, $bottom)))
		}
		$stripe.Dispose()
		$g.ResetClip()
		$edge = New-Object Drawing.Pen (C 255 255 150 50), 5
		$g.DrawPath($edge, $banner); $edge.Dispose()

		$ficsit = Text-Path "FICSIT" "Bahnschrift" ([Drawing.FontStyle]::Bold) 60 24 512 762
		$fb = New-Object Drawing.SolidBrush (C 255 255 160 60)
		$g.FillPath($fb, $ficsit); $fb.Dispose()

		$exo = Text-Path "EXOSUIT" "Bahnschrift" ([Drawing.FontStyle]::Bold) 152 16 512 816
		Glow-Pen $g $exo (C 255 255 100 30) 30 8 14
		$eb = New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.Point 0, 816), (New-Object Drawing.Point 0, 924), (C 255 255 255 255), (C 255 255 205 160)
		$g.FillPath($eb, $exo); $eb.Dispose()
		# No outline stroke: Bahnschrift glyphs have overlapping contours, and a pen would trace them inside the letters.
	}

	$suit.Dispose(); $g.Dispose()
	return $bmp
}

function Save-Scaled($bmp, [int]$size, [string]$path) {
	$out = New-Object Drawing.Bitmap $size, $size, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
	$g = [Drawing.Graphics]::FromImage($out)
	$g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
	$g.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
	$g.CompositingQuality = [Drawing.Drawing2D.CompositingQuality]::HighQuality
	$g.DrawImage($bmp, 0, 0, $size, $size)
	$g.Dispose()
	$out.Save($path, [Drawing.Imaging.ImageFormat]::Png); $out.Dispose()
	Write-Output "$path ($size x $size)"
}

$logo = Draw-Logo $true
Save-Scaled $logo 512 (Join-Path $ModDir "Publishing\Logo512.png")
if ($MasterDir) { $logo.Save((Join-Path $MasterDir "Logo1024.png"), [Drawing.Imaging.ImageFormat]::Png) }
$logo.Dispose()

$icon = Draw-Logo $false
Save-Scaled $icon 128 (Join-Path $ModDir "Resources\Icon128.png")
if ($MasterDir) { $icon.Save((Join-Path $MasterDir "Icon1024.png"), [Drawing.Imaging.ImageFormat]::Png) }
$icon.Dispose()
