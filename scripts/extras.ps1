param([switch]$WithTests)
$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try {
    $env:PATH="$HOME\.zig\zig-windows-x86_64-0.14.0;$env:PATH"
    zig c++ -target x86_64-windows-gnu -std=c++20 -Os -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE -shared src/extras_text.cpp -ldwrite -ldwmapi -luser32 -lgdi32 -lole32 -luuid -o artifacts/app/FluentText.dll
    if($LASTEXITCODE){throw "Text helper compilation failed"}
    $fx="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"
    $roslyn=(Get-ChildItem "$env:DOTNET_ROOT\sdk\8.*\Roslyn\bincore\csc.dll"|Sort-Object FullName -Descending|Select-Object -First 1).FullName
    $refs=@('mscorlib','System','System.Core','System.Xml','System.Net.Http','System.Security','System.Web.Extensions','System.Xaml','WPF\WindowsBase','WPF\PresentationCore','WPF\PresentationFramework','WPF\UIAutomationClient','WPF\UIAutomationTypes')|ForEach-Object{"/r:$fx\$_.dll"}
    $icons=@('keyboard','book-open','sparkle','chat-circle-dots','brain','link','push-pin','trash','sign-in','sign-out','arrow-counter-clockwise','list')|ForEach-Object{"/resource:assets\phosphor\$_.svg,Icons.$_.svg"}
    if(!(Test-Path -LiteralPath '.cache\lite.ico')){& .\scripts\icon.ps1}
    $icons+='/resource:assets\cn_dicts\8105.dict.yaml,Readings.tsv'
    $icons+='/win32icon:.cache\lite.ico','/resource:.cache\lite.ico,FluentLite.ico','/resource:src\extras\CorrectionStatus.xaml,CorrectionStatus.xaml'
    $cs=(Get-ChildItem 'src\extras\*.cs').FullName
    & "$env:DOTNET_ROOT\dotnet.exe" $roslyn /nologo /nostdlib /langversion:latest /optimize+ /target:winexe /platform:x64 /utf8output /codepage:65001 /out:artifacts\app\FluentExtras.exe /resource:src\extras\Settings.xaml,Settings.xaml /resource:src\extras\Correction.xaml,Correction.xaml @refs @icons @cs
    if($LASTEXITCODE){throw "Extras compile failed"}
    if($WithTests){
        Copy-Item -LiteralPath 'artifacts\app\FluentText.dll' -Destination 'artifacts\test\FluentText.dll'
        & "$env:DOTNET_ROOT\dotnet.exe" $roslyn /nologo /nostdlib /langversion:latest /optimize+ /target:exe /platform:x64 /main:ExtrasTests /utf8output /codepage:65001 /out:artifacts\test\ExtrasTests.exe /resource:src\extras\Settings.xaml,Settings.xaml /resource:src\extras\Correction.xaml,Correction.xaml @refs @icons @cs tests\ExtrasTests.cs
        if($LASTEXITCODE){throw "Extras test compile failed"}
        Copy-Item -LiteralPath 'src\extras\FluentExtras.exe.config' -Destination 'artifacts\test\ExtrasTests.exe.config'
    }
    Copy-Item -LiteralPath 'src\extras\FluentExtras.exe.config' -Destination 'artifacts\app'
}finally{Pop-Location}
