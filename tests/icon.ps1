$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$sizes=@(16,20,24,32,48,64)
$streams=foreach($n in $sizes){
    $b=[Drawing.Bitmap]::new($n,$n)
    $g=[Drawing.Graphics]::FromImage($b)
    $g.SmoothingMode='AntiAlias'
    $g.ScaleTransform($n/64,$n/64)
    $g.Clear([Drawing.Color]::Transparent)
    $shape=[Drawing.Drawing2D.GraphicsPath]::new()
    $shape.AddArc(1,1,32,32,180,90)
    $shape.AddArc(31,1,32,32,270,90)
    $shape.AddArc(31,31,32,32,0,90)
    $shape.AddArc(1,31,32,32,90,90)
    $shape.CloseFigure()
    $bg=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Point]::new(8,0),[Drawing.Point]::new(50,64),[Drawing.Color]::FromArgb(74,125,205),[Drawing.Color]::FromArgb(16,21,69))
    $g.FillPath($bg,$shape)
    $rim=[Drawing.Pen]::new([Drawing.Color]::FromArgb(140,215,245,255),1.6)
    $g.DrawPath($rim,$shape)
    $g.FillEllipse([Drawing.Brushes]::Cornsilk,25,25,14,14)
    $rays=if($n -le 24){8}else{12}
    for($i=0;$i -lt $rays;$i++){
        $a=2*[math]::PI*$i/$rays
        $u=[math]::Cos($a)
        $v=[math]::Sin($a)
        $c=[Drawing.Color]::FromArgb((214-41*$v),(231+9*$v),(211+44*$v))
        $p=[Drawing.Pen]::new($c,$(if($rays -eq 8){5.8}else{4.4}))
        $p.StartCap=$p.EndCap='Round'
        $g.DrawLine($p,[single](32+$u*14),[single](32+$v*14),[single](32+$u*23),[single](32+$v*23))
        $p.Dispose()
    }
    $mem=[IO.MemoryStream]::new()
    $b.Save($mem,[Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose();$b.Dispose();$rim.Dispose();$bg.Dispose();$shape.Dispose()
    ,$mem.ToArray()
    $mem.Dispose()
}
$dest=[IO.BinaryWriter]::new([IO.File]::Create("$PSScriptRoot\..\lumen.ico"))
$dest.Write([uint16]0);$dest.Write([uint16]1);$dest.Write([uint16]$sizes.Count)
$offset=6+$sizes.Count*16
for($i=0;$i -lt $sizes.Count;$i++){
    $dest.Write([byte]$sizes[$i]);$dest.Write([byte]$sizes[$i]);$dest.Write([uint16]0)
    $dest.Write([uint16]1);$dest.Write([uint16]32)
    $dest.Write([uint32]$streams[$i].Length);$dest.Write([uint32]$offset)
    $offset+=$streams[$i].Length
}
foreach($bytes in $streams){$dest.Write([byte[]]$bytes)}
$dest.Dispose()
