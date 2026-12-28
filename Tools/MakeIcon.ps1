# Build the game's original paper plane mark as a multi-resolution Win32 icon.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$Sizes=16,24,32,48,64,128,256
$File=Join-Path $PSScriptRoot '..\Build\Windows\Application.ico'
New-Item -ItemType Directory -Force (Split-Path $File) | Out-Null
$Stream=[IO.File]::Create($File)
$Output=[IO.BinaryWriter]::new($Stream)
function New-PlanePolygon([Drawing.Graphics]$Canvas,[string]$Ink,[single[]]$XY) {
    $Points=for($I=0;$I -lt $XY.Count;$I+=2){[Drawing.PointF]::new($XY[$I],$XY[$I+1])}
    $Brush=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml($Ink))
    $Canvas.FillPolygon($Brush,[Drawing.PointF[]]$Points)
    $Brush.Dispose()
}
try{
    $Output.Write([uint16]0)
    $Output.Write([uint16]1)
    $Output.Write([uint16]$Sizes.Count)
    $Offset=6+16*$Sizes.Count
    foreach($Size in $Sizes){
        $MaskStride=[int][Math]::Ceiling($Size/32.0)*4
        $Length=40+4*$Size*$Size+$Size*$MaskStride
        $Output.Write([byte]($Size%256))
        $Output.Write([byte]($Size%256))
        $Output.Write([uint16]0)
        $Output.Write([uint16]1)
        $Output.Write([uint16]32)
        $Output.Write([uint32]$Length)
        $Output.Write([uint32]$Offset)
        $Offset+=$Length
    }
    foreach($Size in $Sizes){
        $Icon=[Drawing.Bitmap]::new($Size,$Size)
        $G=[Drawing.Graphics]::FromImage($Icon)
        $G.ScaleTransform($Size/256.0,$Size/256.0)
        $G.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
        $Shape=[Drawing.Drawing2D.GraphicsPath]::new()
        $Shape.AddArc(4,4,104,104,180,90)
        $Shape.AddArc(148,4,104,104,270,90)
        $Shape.AddArc(148,148,104,104,0,90)
        $Shape.AddArc(4,148,104,104,90,90)
        $Shape.CloseFigure()
        $Bg=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new(0,0,256,256),[Drawing.Color]::FromArgb(44,51,52),[Drawing.Color]::FromArgb(15,18,19),90.0)
        $G.FillPath($Bg,$Shape)
        $Bg.Dispose()
        $Shape.Dispose()
        New-PlanePolygon $G '#F18E34' @(86,142,224,47,119,167,91,191)
        New-PlanePolygon $G '#FFF1C2' @(29,113,225,44,87,139)
        New-PlanePolygon $G '#FFC354' @(111,151,225,44,164,215)
        New-PlanePolygon $G '#BE6627' @(99,156,120,166,91,191)
        if($Size -ge 32){
            $Dot=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(255,189,84))
            $G.FillEllipse($Dot,43,193,10,10)
            $G.FillEllipse($Dot,57,172,8,8)
            $G.FillEllipse($Dot,72,159,6,6)
            $Dot.Dispose()
        }
        $G.Dispose()
        $Output.Write([int]40)
        $Output.Write([int]$Size)
        $Output.Write([int](2*$Size))
        $Output.Write([uint16]1)
        $Output.Write([uint16]32)
        $Output.Write([int]0)
        $Output.Write([int]($Size*$Size*4))
        foreach($I in 1..4){$Output.Write([int]0)}
        $MaskStride=[int][Math]::Ceiling($Size/32.0)*4
        $Mask=[byte[]]::new($MaskStride*$Size)
        for($Y=$Size-1;$Y -ge 0;--$Y){
            for($X=0;$X -lt $Size;++$X){
                $Px=$Icon.GetPixel($X,$Y)
                $Output.Write([int]$Px.ToArgb())
                if(!$Px.A){
                    $Ix=($Size-1-$Y)*$MaskStride+($X -shr 3)
                    $Mask[$Ix]=$Mask[$Ix] -bor (128 -shr ($X%8))
                }
            }
        }
        $Output.Write($Mask)
        $Icon.Dispose()
    }
}finally{$Output.Dispose();$Stream.Dispose()}
