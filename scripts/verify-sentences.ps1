# Reproducible small regression corpus. Never access the running host or user dictionary.
$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
$old=$env:FLUENT_LITE_ISOLATED_TEST
try{
    $env:FLUENT_LITE_ISOLATED_TEST='1'
    $temp=New-Item -ItemType Directory -Path ".cache\sentences-$([guid]::NewGuid().ToString('N'))"
    $exe=Join-Path $temp.FullName "Compare.exe"
    & "$HOME\.zig\zig-windows-x86_64-0.14.0\zig.exe" c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE -municode tests/sentences.cpp -ldwrite -lwindowscodecs -lcomdlg32 -ldwmapi -luser32 -lgdi32 -ladvapi32 -lcrypt32 -lpsapi -lshell32 -lole32 -o $exe
    if($LASTEXITCODE){throw "Sentence test compile failed"}
    & $exe "$PWD\artifacts\app" $temp.FullName "$PWD\tests\sentences.txt" |Set-Content -LiteralPath artifacts/test/sentences.psv -Encoding utf8NoBOM
    if($LASTEXITCODE){throw 'Sentence test run failed'}
    $rows=@(Import-Csv -Delimiter '|' -LiteralPath artifacts/test/sentences.psv -Encoding utf8)
    foreach($col in 'native','fluent'){
        $exact=@($rows|Where-Object {$_.$col -eq $_.expected})
        $alternates=@($rows|Where-Object {$_.$col -ne $_.expected -and $_.$col -in $_.aliases.Split(',')})
        "$col exact $($exact.Count) alternate $($alternates.Count) total $($rows.Count)"
    }
    $missing=@($rows |Where-Object {[int]$_.fluentRank -ne 1})
    if($rows.Count -ne 40 -or $missing.Count){throw "Expected phrase not first: $($missing.code)"}
    $set="$PWD\tests\sentences-heldout.txt"
    if((Get-FileHash -LiteralPath $set).Hash -ne '3B1A6DC07314DFBE5B75CCCE7758BADF74D97BEA6FC904BCD4DC7984231C73F1'){throw 'Independent evaluation set changed'}
    $second=New-Item -ItemType Directory -Path "$temp\independent"
    & $exe "$PWD\artifacts\app" $second.FullName $set |Set-Content -LiteralPath artifacts/test/heldout.psv -Encoding utf8NoBOM
    if($LASTEXITCODE){throw 'Independent sentence test failed'}
    $held=@(Import-Csv -Delimiter '|' -LiteralPath artifacts/test/heldout.psv -Encoding utf8)
    if($held.Count -ne 120){throw 'Independent test count mismatch'}
    $hit=@($held|Where-Object {$_.fluent -eq $_.expected})
    $alt=@($held|Where-Object {$_.fluent -ne $_.expected -and $_.fluent -in $_.aliases.Split(',')})
    "independent exact $($hit.Count) alternate $($alt.Count) total $($held.Count)"
}finally{
    $env:FLUENT_LITE_ISOLATED_TEST=$old
    Pop-Location
}
