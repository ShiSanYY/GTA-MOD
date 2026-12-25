param([Parameter(Mandatory)][string]$OutputDir)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$font=[Drawing.FontFamily]::new('Microsoft YaHei')
$outline=[Drawing.Pen]::new([Drawing.Color]::Black,4.6)
$outline.LineJoin='Round'
$edge=[Drawing.Pen]::new([Drawing.Color]::Black,2)
$format=[Drawing.StringFormat]::GenericTypographic
function Add-KeyLabel($canvas,$text,$size,$x,$center) {
    $path=[Drawing.Drawing2D.GraphicsPath]::new()
    $matrix=[Drawing.Drawing2D.Matrix]::new()
    try {
        $path.AddString($text,$font,1,$size,[Drawing.PointF]::Empty,$format)
        $bounds=$path.GetBounds()
        if($bounds.Width+$x -gt 476 -or $bounds.Height -gt 40){throw "Clipped label $text"}
        $offset=if($center){$bounds.Width/2}else{0}
        $matrix.Translate(($x-$bounds.X-$offset),(24-$bounds.Y-$bounds.Height/2))
        $path.Transform($matrix)
        if($center){$canvas.FillPath([Drawing.Brushes]::Black,$path)}
        else {
            $canvas.DrawPath($outline,$path)
            $canvas.FillPath([Drawing.Brushes]::White,$path)
        }
    } finally {$matrix.Dispose();$path.Dispose()}
}
function New-KeyImage($file,$key,$label){
    $bitmap=[Drawing.Bitmap]::new(480,48)
    $canvas=[Drawing.Graphics]::FromImage($bitmap)
    $cap=[Drawing.Drawing2D.GraphicsPath]::new()
    try {
        $canvas.SmoothingMode='AntiAlias'
        $cap.AddArc(4,5,10,10,180,90)
        $cap.AddArc(32,5,10,10,270,90)
        $cap.AddArc(32,33,10,10,0,90)
        $cap.AddArc(4,33,10,10,90,90)
        $cap.CloseFigure()
        $canvas.FillPath([Drawing.Brushes]::WhiteSmoke,$cap)
        $canvas.DrawPath($edge,$cap)
        Add-KeyLabel $canvas $key 28 23 $true
        Add-KeyLabel $canvas $label 32 55 $false
        if($bitmap.GetPixel(0,0).A -ne 0 -or $bitmap.GetPixel(9,10).A -ne 255){throw 'Incorrect alpha'}
        $bitmap.Save($file,[Drawing.Imaging.ImageFormat]::Png)
    } finally {$cap.Dispose();$canvas.Dispose();$bitmap.Dispose()}
}
try {
    $seen=@{}
    foreach($line in Get-Content -LiteralPath "$PSScriptRoot\scripts\lib\lw_choices.luau" -Encoding utf8){
        if($line -match '^\s*(?:--.*|return \{|}|)$'){continue}
        if($line -cnotmatch '^\s*\["([^"]+)"\]=\{"([a-z0-9_]+)","([^"]+)"(?:,"([^"]+)")?\},$'){
            throw "Invalid binding $line"
        }
        $family,$stem,$first,$second=$Matches[1],$Matches[2],$Matches[3],$Matches[4]
        if($seen[$stem] -or $seen[$family]){throw "Duplicate $family / $stem"}
        $seen[$stem]=$seen[$family]=$true
        New-KeyImage "$OutputDir\${stem}_1.png" 'U' "$family · $first"
        if($second){New-KeyImage "$OutputDir\${stem}_2.png" 'O' "$family · $second"}
    }
} finally {$font.Dispose();$outline.Dispose();$edge.Dispose();$format.Dispose()}
