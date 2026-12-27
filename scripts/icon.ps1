$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try {
    Add-Type -AssemblyName System.Drawing
    [void](New-Item -ItemType Directory -Force '.cache')
    # The language switcher reads a fixed resource even after a theme change.
    # A neutral midtone stays visible on either background without a plate.
    foreach($id in 101,104,105){
        $blocks=[ordered]@{}
        $sizes=if($id -eq 101){16,20,24,32,40,48,64,128,256}else{16,20,24,32,40,48,64}
        foreach($size in $sizes){
            $b=[Drawing.Bitmap]::new($size,$size,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
            $g=[Drawing.Graphics]::FromImage($b)
            $g.SmoothingMode='AntiAlias'
            $g.PixelOffsetMode='Half'
            $g.Clear([Drawing.Color]::Transparent)
            $g.ScaleTransform($size/100.0,$size/100.0)
            $path=[Drawing.Drawing2D.GraphicsPath]::new()
            $path.AddBezier(13,56,37,56,34,20,63,20)
            $path.StartFigure()
            $path.AddBezier(29,80,61,80,54,39,87,39)
            $color=if($id -eq 101){[Drawing.Color]::FromArgb(120,120,120)}elseif($id -eq 105){[Drawing.Color]::WhiteSmoke}else{[Drawing.Color]::FromArgb(33,33,33)}
            $stroke=[Drawing.Pen]::new($color,11.6)
            $stroke.StartCap=$stroke.EndCap='Round'
            $g.DrawPath($stroke,$path)
            $stroke.Dispose();$g.Dispose();$path.Dispose()
            $mem=[IO.MemoryStream]::new()
            $b.Save($mem,[Drawing.Imaging.ImageFormat]::Png)
            $blocks[[string]$size]=$mem.ToArray()
            $b.Dispose();$mem.Dispose()
        }
        $name=if($id -eq 101){'lite'}else{"tray$id"}
        $f=[IO.BinaryWriter]::new([IO.File]::Create("$PWD\.cache\$name.ico"))
        try{
            $f.Write([uint16]0);$f.Write([uint16]1);$f.Write([uint16]$blocks.Count)
            $offset=6+16*$blocks.Count
            foreach($key in $blocks.Keys){
                $f.Write([byte]([int]$key%256));$f.Write([byte]([int]$key%256))
                $f.Write([uint16]0);$f.Write([uint16]1);$f.Write([uint16]32)
                $f.Write([int]$blocks[$key].Length);$f.Write([int]$offset);$offset+=$blocks[$key].Length
            }
            foreach($key in $blocks.Keys){$f.Write([byte[]]$blocks[$key])}
        }finally{$f.Dispose()}
        $line=('{0} ICON ".cache/{1}.ico"' -f $id,$name)
        if($id -eq 101){$line|Set-Content .cache/lite.rc -Encoding ascii}else{$line|Add-Content .cache/lite.rc -Encoding ascii}
    }
    foreach($pair in @(@(102,'中'),@(103,'英'))){
        $blocks=[ordered]@{}
        foreach($size in 16,20,24,32,40,48,64){
            $b=[Drawing.Bitmap]::new($size,$size,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
            $g=[Drawing.Graphics]::FromImage($b)
            $g.TextRenderingHint=[Drawing.Text.TextRenderingHint]::AntiAliasGridFit
            $font=[Drawing.Font]::new('Microsoft YaHei UI',[float]($size*0.90),[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
            $fmt=[Drawing.StringFormat]::new([Drawing.StringFormat]::GenericTypographic)
            $fmt.Alignment='Center';$fmt.LineAlignment='Center'
            $g.DrawString($pair[1],$font,[Drawing.Brushes]::Black,[Drawing.PointF]::new($size*.5,$size*.48),$fmt)
            $font.Dispose();$fmt.Dispose();$g.Dispose()
            $mem=[IO.MemoryStream]::new()
            $b.Save($mem,[Drawing.Imaging.ImageFormat]::Png)
            $blocks[[string]$size]=$mem.ToArray()
            $mem.Dispose();$b.Dispose()
        }
        $id=$pair[0]
        $f=[IO.BinaryWriter]::new([IO.File]::Create("$PWD\.cache\mode$id.ico"))
        try{
            $f.Write([uint16]0);$f.Write([uint16]1);$f.Write([uint16]$blocks.Count)
            $offset=6+16*$blocks.Count
            foreach($key in $blocks.Keys){
                $f.Write([byte]$key);$f.Write([byte]$key);$f.Write([uint16]0);$f.Write([uint16]1);$f.Write([uint16]32)
                $f.Write([int]$blocks[$key].Length);$f.Write([int]$offset);$offset+=$blocks[$key].Length
            }
            foreach($key in $blocks.Keys){$f.Write([byte[]]$blocks[$key])}
        }finally{$f.Dispose()}
        ('{0} ICON ".cache/mode{0}.ico"' -f $id) |Add-Content .cache/lite.rc -Encoding ascii
    }
    zig rc .cache\lite.rc .cache\lite.res
    if($LASTEXITCODE){ throw 'Icon resource build failed' }
} finally {Pop-Location}
