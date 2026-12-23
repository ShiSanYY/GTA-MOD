# Build the transparent HUD once. Coordinates are pixels on a 1440p screen.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$cn=[Drawing.FontFamily]::new('Microsoft YaHei')
$en=[Drawing.FontFamily]::new('Segoe UI')
$ink=[Drawing.Brushes]::Black
$paper=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(250,250,250))
$muted=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(146,146,146))
$edge=[Drawing.Pen]::new([Drawing.Color]::Black,4.2)
$edge.LineJoin=[Drawing.Drawing2D.LineJoin]::Round
$track=[Drawing.Pen]::new([Drawing.Color]::FromArgb(134,134,134),6)
$outer=[Drawing.Pen]::new([Drawing.Color]::FromArgb(20,20,20),9)
$progress=[Drawing.Pen]::new([Drawing.Color]::White,6)
function New-Layer([int]$width,[int]$height) {
    $bitmap=[Drawing.Bitmap]::new(2*$width,2*$height,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics=[Drawing.Graphics]::FromImage($bitmap)
    $graphics.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $graphics.PixelOffsetMode=[Drawing.Drawing2D.PixelOffsetMode]::Half
    $graphics.ScaleTransform(2,2)
    return $bitmap,$graphics
}
function Write-Label([string]$text,$font,[float]$x,[float]$y,[float]$w,[float]$h,$brush,[bool]$outline=$true) {
    $path=[Drawing.Drawing2D.GraphicsPath]::new()
    $path.AddString($text,$font,1,40,[Drawing.PointF]::Empty,[Drawing.StringFormat]::GenericTypographic)
    $b=$path.GetBounds()
    $sx=$w/$b.Width
    $sy=$h/$b.Height
    $m=[Drawing.Drawing2D.Matrix]::new($sx,0,0,$sy,($x-$sx*$b.X),($y-$sy*$b.Y))
    $path.Transform($m)
    if($outline){$g.DrawPath($edge,$path)}
    $g.FillPath($brush,$path)
    $path.Dispose()
    $m.Dispose()
}
function Write-Cap([string]$label,[int]$x,[int]$y) {
    $cap=[Drawing.Drawing2D.GraphicsPath]::new()
    $cap.AddArc($x,$y,12,12,180,90)
    $cap.AddArc(($x+25),$y,12,12,270,90)
    $cap.AddArc(($x+25),($y+25),12,12,0,90)
    $cap.AddArc($x,($y+25),12,12,90,90)
    $cap.CloseFigure()
    $g.FillPath($paper,$cap)
    $cap.Dispose()
    if($label -eq 'X'){Write-Label $label $en ($x+10) ($y+9) 17 19 $ink $false}
    else{Write-Label $label $en ($x+6) ($y+14) 25 9 $ink $false}
}
$header=[Text.StringBuilder]::new()
function Save-Layer($bitmap,[string]$name) {
    $bitmap.Save("$PSScriptRoot\..\build\$name.png",[Drawing.Imaging.ImageFormat]::Png)
    $data=$bitmap.LockBits([Drawing.Rectangle]::new(0,0,$bitmap.Width,$bitmap.Height),[Drawing.Imaging.ImageLockMode]::ReadOnly,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
    # All pixels are grayscale. BGRA and RGBA are identical.
    $bytes=[byte[]]::new($data.Stride*$data.Height)
    [Runtime.InteropServices.Marshal]::Copy($data.Scan0,$bytes,0,$bytes.Length)
    $bitmap.UnlockBits($data)
    [void]$header.AppendLine("alignas(4) static const char $name[] =")
    for($i=0;$i -lt $bytes.Length;$i+=512){
        $hex=[Convert]::ToHexString($bytes,$i,[Math]::Min(512,($bytes.Length-$i)))
        [void]$header.AppendLine('"'+($hex -creplace '..','\x$&')+'"')
    }
    [void]$header.AppendLine(';')
    $bitmap.Dispose()
}
foreach($speed in 1,2,3) {
    $bmp,$g=New-Layer 278 116
    Write-Label '速度' $cn 2.5 5.5 67 31 $paper
    $digits=@($muted,$muted,$muted)
    $digits[$speed-1]=$paper
    Write-Label '1' $en 73 8 12 26 $digits[0]
    Write-Label '/' $en 91 6 11 33 $paper
    Write-Label '2' $en 105 8 16 26 $digits[1]
    Write-Label '/' $en 125 6 11 33 $paper
    Write-Label '3' $en 140 8 16 26 $digits[2]
    Write-Cap 'RMB' 171 0
    Write-Cap 'LMB' 231 0
    Write-Label '禁用自动驾驶' $cn 4 73 208 32 $paper
    Write-Cap 'X' 231 69
    $g.Dispose()
    Save-Layer $bmp "gear$speed"
}
foreach($step in 0..12) {
    $bmp,$g=New-Layer 58 58
    $g.DrawEllipse($outer,5,5,48,48)
    $g.DrawEllipse($track,5,5,48,48)
    if($step){$g.DrawArc($progress,5,5,48,48,-90,($step*30))}
    $g.Dispose()
    Save-Layer $bmp "ring$step"
}
[void]$header.AppendLine('static const char* const gears[]={gear1,gear2,gear3};')
[void]$header.AppendLine('static const char* const rings[]={'+((0..12 | ForEach-Object {"ring$_"}) -join ',')+'};')
[IO.File]::WriteAllText("$PSScriptRoot\..\build\hud.hpp",$header.ToString(),[Text.Encoding]::ASCII)
foreach($obj in $cn,$en,$paper,$muted,$edge,$track,$outer,$progress){$obj.Dispose()}
