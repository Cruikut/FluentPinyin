$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
$oldChannel=$env:FLUENT_LITE_ISOLATED_TEST
try{
$env:DOTNET_ROOT="$HOME\.dotnet"
$env:PATH="$HOME\.zig\zig-windows-x86_64-0.14.0;$env:PATH"
& .\scripts\inline.ps1
zig c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE -municode tests/features.cpp -ldwrite -lwindowscodecs -lcomdlg32 -ldwmapi -luser32 -lgdi32 -ladvapi32 -lcrypt32 -lpsapi -lshell32 -lole32 -o artifacts/test/Features.exe
if($LASTEXITCODE){throw "features compile"}
$env:FLUENT_LITE_ISOLATED_TEST='1'
zig c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE -municode tests/fuzzy.cpp -o artifacts/test/Fuzzy.exe
if($LASTEXITCODE){throw "fuzzy compile"}
$fuzzy=New-Item -ItemType Directory -Path "$PWD\.cache\模糊音-$([guid]::NewGuid().ToString('N'))"
foreach($round in 1,2){
    & .\artifacts\test\Fuzzy.exe "$PWD\artifacts\app" $fuzzy.FullName
    if($LASTEXITCODE){throw "Fuzzy groups test failed on run $round"}
}
$mix=New-Item -ItemType Directory -Path "$PWD\.cache\mixed-candidates-$([guid]::NewGuid().ToString('N'))"
& .\artifacts\test\Features.exe "$PWD\artifacts\app" $mix.FullName 'inline'
if($LASTEXITCODE){throw 'Inline candidate tests failed'}
$completion=New-Item -ItemType Directory -Path "$PWD\.cache\completion-$([guid]::NewGuid().ToString('N'))"
& .\artifacts\test\Features.exe "$PWD\artifacts\app" $completion.FullName 'word-completion'
if($LASTEXITCODE){throw 'Word completion tests failed'}
$spelling=New-Item -ItemType Directory -Path "$PWD\.cache\cloud-schedule-$([guid]::NewGuid().ToString('N'))"
& .\artifacts\test\Features.exe "$PWD\artifacts\app" $spelling.FullName 'cloud-schedule'
if($LASTEXITCODE){throw 'Cloud candidate scheduling tests failed'}
$profile=New-Item -ItemType Directory -Path "$PWD\.cache\features-$([guid]::NewGuid().ToString('N'))"
foreach($step in 'train','again'){ & .\artifacts\test\Features.exe "$PWD\artifacts\app" $profile.FullName $step; if($LASTEXITCODE){throw "features $step failed"} }
$coverage=New-Item -ItemType Directory -Path "$PWD\.cache\coverage-$([guid]::NewGuid().ToString('N'))"
& .\artifacts\test\Features.exe "$PWD\artifacts\app" $coverage.FullName 'coverage'
if($LASTEXITCODE){throw 'Candidate coverage tests failed'}
$neutral=New-Item -ItemType Directory -Path "$PWD\.cache\ranking-$([guid]::NewGuid().ToString('N'))"
foreach($step in 'ranks','rank-restart'){ & .\artifacts\test\Features.exe "$PWD\artifacts\app" $neutral.FullName $step; if($LASTEXITCODE){throw "ranking $step failed"} }
.\scripts\extras.ps1 -WithTests
$env:FLUENT_LITE_ISOLATED_TEST='1'
$appPath="$PWD\artifacts\app";$testPath="$PWD\artifacts\test"
$connections=New-Item -ItemType Directory -Path "$PWD\.cache\connections-$([guid]::NewGuid().ToString('N'))"
Push-Location -LiteralPath $connections.FullName
try{& "$testPath\ExtrasTests.exe" --connections; if($LASTEXITCODE){throw 'Model connection test failed'}} finally {Pop-Location}
foreach($mode in '--feedback','--feedback-cancel'){
    & "$testPath\ExtrasTests.exe" $mode
    if($LASTEXITCODE){throw "Correction feedback test failed: $mode"}
}
$fixture=New-Item -ItemType Directory -Path "$PWD\.cache\mock-$([guid]::NewGuid().ToString('N'))"
Push-Location -LiteralPath $fixture.FullName
try{& "$testPath\ExtrasTests.exe" "$testPath\Features.exe" $appPath; if($LASTEXITCODE){throw "provider test failed"}} finally {Pop-Location}
$quickData=Join-Path $fixture.FullName 'FluentPinyinLite'
& "$testPath\Features.exe" "$appPath" $quickData 'shortcuts'
if($LASTEXITCODE){throw 'shortcut tests failed'}
Copy-Item -LiteralPath "$quickData\shortcuts.dat" -Destination "$testPath\fixture-shortcuts.dat"
}finally{
    $env:FLUENT_LITE_ISOLATED_TEST=$oldChannel
    Pop-Location
}
