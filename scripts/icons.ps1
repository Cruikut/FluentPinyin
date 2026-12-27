# Convert only the paths used on the native surface. The build machine has WPF;
# the input host only consumes contours, and doesn't load a managed runtime.
$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try {
    Add-Type -AssemblyName PresentationCore
    [void](New-Item -Type Directory -Force '.cache','artifacts/app')
    $output=[Collections.Generic.List[string]]::new()
    $output.Add('// Phosphor regular, MIT. 1/16 SVG unit coordinates in a 256-unit square.')
    $output.Add('namespace Phosphor {')
    foreach($name in 'keyboard','chat-circle-dots','gear-six','list','sliders-horizontal','smiley','caret-left-fill','caret-right-fill','x','image','caret-down'){
        $svg=[xml](Get-Content "assets/phosphor/$name.svg" -Raw -Encoding utf8)
        $path=[Windows.Media.Geometry]::Parse('F1 '+$svg.svg.path.d)
        $flat=$path.GetFlattenedPathGeometry(0.28,[Windows.Media.ToleranceType]::Absolute)
        $id=$name.Replace('-','_')
        $output.Add("constexpr short $id[] = {")
        foreach($fig in $flat.Figures){
            $points=[Collections.Generic.List[string]]::new()
            $all=@($fig.StartPoint)
            foreach($seg in $fig.Segments){
                if($seg -is [Windows.Media.PolyLineSegment]){$all+=$seg.Points}
                elseif($seg -is [Windows.Media.LineSegment]){$all+=$seg.Point}
                else{throw "Unexpected path segment $name"}
            }
            $all+=$fig.StartPoint
            foreach($point in $all){$points.Add("$([int]($point.X*16)),$([int]($point.Y*16))")}
            $output.Add(($points -join ',')+',-32768,0,')
        }
        $output.Add('};')
    }
    $output.Add('}')
    [IO.File]::WriteAllLines("$PWD\.cache\phosphor.inc",$output,[Text.UTF8Encoding]::new($false))
    Copy-Item -LiteralPath 'assets/phosphor/LICENSE' -Destination 'artifacts/app/phosphor-LICENSE.txt'
}finally{Pop-Location}
