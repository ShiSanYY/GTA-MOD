# Original Wuming phone UI. Render at build time so the overlay needs no CJK font file.
param([Parameter(Mandatory)][string]$Dest)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$null=New-Item -ItemType Directory -Path $Dest -Force
function Start-Art([int]$w,[int]$h){
    $script:canvas=[Drawing.Bitmap]::new($w*2,$h*2)
    $script:g=[Drawing.Graphics]::FromImage($canvas)
    $g.ScaleTransform(2,2)
    $g.SmoothingMode='AntiAlias'
    $g.TextRenderingHint='AntiAliasGridFit'
}
function Save-Art([string]$key){
    $canvas.Save((Join-Path $Dest "$key.png"),[Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $canvas.Dispose()
}
function Ink($c){[Drawing.ColorTranslator]::FromHtml("#$c")}
function Panel($x,$y,$w,$h,$c,$r=0){
    $b=[Drawing.SolidBrush]::new((Ink $c))
    if(!$r){$g.FillRectangle($b,[float]$x,$y,$w,$h)}
    else{
        $q=[Drawing.Drawing2D.GraphicsPath]::new()
        $d=2*$r
        $q.AddArc($x,$y,$d,$d,180,90);$q.AddArc(($x+$w-$d),$y,$d,$d,270,90)
        $q.AddArc(($x+$w-$d),($y+$h-$d),$d,$d,0,90);$q.AddArc($x,($y+$h-$d),$d,$d,90,90)
        $q.CloseFigure();$g.FillPath($b,$q);$q.Dispose()
    }
    $b.Dispose()
}
function Caption($s,$x,$y,$px,$color,$style='Regular',$face='Microsoft YaHei UI',$anchor='Near'){
    $font=[Drawing.Font]::new($face,[float]$px,[Drawing.FontStyle]$style,[Drawing.GraphicsUnit]::Pixel)
    $fmt=[Drawing.StringFormat]::new();$fmt.Alignment=$anchor
    $b=[Drawing.SolidBrush]::new((Ink $color))
    $g.DrawString($s,$font,$b,[Drawing.PointF]::new($x,$y),$fmt)
    $font.Dispose();$fmt.Dispose();$b.Dispose()
}
function Mark($x,$y,$scale,$color){
    $state=$g.Save();$g.TranslateTransform($x,$y);$g.ScaleTransform($scale,$scale)
    $pen=[Drawing.Pen]::new((Ink $color),7)
    foreach($angle in 15,105,195,285){$g.DrawArc($pen,-40,-40,80,80,$angle,60)}
    $pen.Width=5
    foreach($i in 1..4){$g.DrawLine($pen,0,-51,0,-28);$g.RotateTransform(90)}
    $b=[Drawing.SolidBrush]::new((Ink $color))
    $g.FillPolygon($b,[Drawing.Point[]]@([Drawing.Point]::new(-16,-12),[Drawing.Point]::new(0,-6),[Drawing.Point]::new(16,-12),[Drawing.Point]::new(11,9),[Drawing.Point]::new(0,17),[Drawing.Point]::new(-11,9)))
    $pen.Dispose();$b.Dispose();$g.Restore($state)
}
$ink='10151D';$white='F5F3ED';$red='FF755D';$grey='B2BBC6'
Start-Art 128 128
$disk=[Drawing.SolidBrush]::new((Ink $ink))
$g.FillEllipse($disk,0.5,0.5,127,127)
$disk.Dispose()
Mark 64 64 0.94 $red
foreach($corner in @(@(0,0),@(16,16),@(239,16),@(16,239),@(239,239))){
    if($canvas.GetPixel($corner[0],$corner[1]).A -ne 0){throw 'Icon corners must be transparent'}
}
if($canvas.GetPixel(128,128).A -ne 255 -or $canvas.GetPixel(128,4).A -ne 255){throw 'Incomplete icon'}
Save-Art 'wuming'
