$ErrorActionPreference="Stop"
Push-Location "$PSScriptRoot\.."
try {
    $env:PATH="$HOME\.zig\zig-windows-x86_64-0.14.0;$env:PATH"
    . .\scripts\layouts.ps1
    $work=New-Item -Type Directory -Path '.cache\deploy' -Force
    $destination=New-Item -Type Directory -Path 'artifacts\app\data\build' -Force
    & .\scripts\traditional.ps1
    zig c++ -target x86_64-windows-gnu -O2 -std=c++20 -s -fno-exceptions -fno-rtti -municode scripts\compile-dict.cpp -o .cache\compile-dict.exe
    if($LASTEXITCODE){throw 'Compiler failed'}
    & .\.cache\compile-dict.exe "$PWD\native\rime.dll" "$source" $work.FullName
    if($LASTEXITCODE){throw 'Dictionary build failed'}
    foreach($f in 'default.yaml','fluent_lite.schema.yaml','fluent_lite.prism.bin','fluent_lite.reverse.bin','fluent_lite.table.bin'){
        Copy-Item -LiteralPath "$work\build\$f" -Destination $destination.FullName
    }
    foreach($idx in 1..9){
        foreach($ext in 'schema.yaml','prism.bin'){
            Copy-Item -LiteralPath "$work\build\fluent_lite_$idx.$ext" -Destination $destination.FullName
        }
    }
    # A second, read-only translator returns the stock order for any
    # composition, using exactly the same prism/dictionary as the live one.
    foreach($idx in 0..9){
        $id=if($idx){"fluent_lite_$idx"}else{'fluent_lite'}
        $y=Get-Content -LiteralPath "$destination\$id.schema.yaml" -Encoding UTF8 -Raw
        $y=$y.Replace("schema_id: $id","schema_id: fluent_base_$idx").Replace("enable_user_dict: true","enable_user_dict: false")
        if(!$y.Contains('enable_user_dict: false') -or !$y.Contains("prism: $id")){throw "invalid stock schema: $id"}
        Set-Content -LiteralPath "$destination\fluent_base_$idx.schema.yaml" -Encoding utf8NoBOM -Value $y
        # Only a separate, read-only query may request longer phrases. The
        # normal and learned sessions never expose implicit whole-word suffixes.
        if(!$y.Contains('enable_completion: false')){throw "Expected strict schema: $id"}
        $extra=$y.Replace("schema_id: fluent_base_$idx","schema_id: fluent_suffix_$idx").Replace('enable_completion: false','enable_completion: true')
        Set-Content -LiteralPath "$destination\fluent_suffix_$idx.schema.yaml" -Encoding utf8NoBOM -Value $extra
    }
    Copy-Item -LiteralPath 'native\rime.dll','native\librime-LICENSE.txt','native\liquidglass-LICENSE.txt','assets\rime-ice-LICENSE.txt' -Destination 'artifacts\app'
} finally {Pop-Location}
