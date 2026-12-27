# Offline by default. -Online exercises the six pinned public downloads.
# -DataDirectory also verifies tamper rejection against local <id>.yaml files.
[CmdletBinding(DefaultParameterSetName='Offline')]
param([Parameter(ParameterSetName='Network')][switch]$Online,
      [Parameter(ParameterSetName='Local')][string]$DataDirectory)
$ErrorActionPreference='Stop'
$priorIsolation=$env:FLUENT_LITE_ISOLATED_TEST
$priorPath=$env:PATH
if($DataDirectory){$DataDirectory=(Resolve-Path -LiteralPath $DataDirectory).Path}
Push-Location "$PSScriptRoot\.."
try{
    $env:FLUENT_LITE_ISOLATED_TEST='1'
    $env:PATH="$HOME\.zig\zig-windows-x86_64-0.14.0;$env:PATH"
    $runtime=if($env:DOTNET_ROOT){$env:DOTNET_ROOT}else{"$HOME\.dotnet"}
    $folder=New-Item -Type Directory -Path ".cache\pack-test-$([guid]::NewGuid().ToString('N'))"
    $fx="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"
    $roslyn=(Get-ChildItem "$runtime\sdk\8.*\Roslyn\bincore\csc.dll"|Sort-Object FullName -Descending|Select-Object -First 1).FullName
    $refs=@('mscorlib','System','System.Core','System.Xml','System.Net.Http','System.Security','System.Web.Extensions','System.Xaml','WPF\WindowsBase','WPF\PresentationCore','WPF\PresentationFramework','WPF\UIAutomationClient','WPF\UIAutomationTypes')|ForEach-Object{"/r:$fx\$_.dll"}
    $files=(Get-ChildItem 'src\extras\*.cs').FullName
    & "$runtime\dotnet.exe" $roslyn /nologo /nostdlib /langversion:latest /optimize+ /target:exe /platform:x64 /main:ProfessionalPacksTests /utf8output /codepage:65001 "/out:$folder\BuildPacks.exe" @refs @files tests\ProfessionalPacks.cs
    if($LASTEXITCODE){throw 'Pack compiler build failed'}
    zig c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE -municode tests/dictionary_index.cpp -ldwrite -lwindowscodecs -lcomdlg32 -ldwmapi -luser32 -lgdi32 -ladvapi32 -lcrypt32 -lpsapi -lshell32 -lole32 -o "$folder\CheckPacks.exe"
    if($LASTEXITCODE){throw 'Pack consumer build failed'}
    $source=@()
    $check=@()
    if($Online){$source=@('--online')}elseif($DataDirectory){$source=@($DataDirectory)}
    if($source.Count){$check=@('--real')}
    Push-Location $folder.FullName
    try{
        & .\BuildPacks.exe @source
        if($LASTEXITCODE){throw 'Pack editor tests failed'}
        & .\CheckPacks.exe "$folder\FluentPinyinLite" @check
        if($LASTEXITCODE){throw 'Pack engine tests failed'}
    }finally{Pop-Location}
}finally{
    Pop-Location
    $env:FLUENT_LITE_ISOLATED_TEST=$priorIsolation
    $env:PATH=$priorPath
}
