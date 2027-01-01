$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try{
    $env:DOTNET_ROOT="$HOME\.dotnet"
    $env:DOTNET_CLI_TELEMETRY_OPTOUT='1'
    $env:PATH="$HOME\.zig\zig-windows-x86_64-0.14.0;$env:PATH"
    $env:ZIG_LOCAL_CACHE_DIR="$PWD\.cache\zig"
    & .\scripts\dictionary.ps1
    & .\scripts\bridge.ps1
    & .\scripts\host.ps1
    & .\scripts\extras.ps1
    & .\scripts\verify.ps1 | Tee-Object -FilePath artifacts/last-verification.txt
    & .\scripts\installer.ps1
    $setup=Get-Item 'release\FluentPinyinLite-1.3.0-Setup-x64.exe'
    if ($setup.Length -lt 2000000 -or $setup.VersionInfo.FileVersion.Trim() -ne '1.30.0.0'){throw 'Invalid installer output.'}
    $uninstaller=Copy-Item -LiteralPath 'artifacts\app\Uninstall.exe' -Destination 'release\FluentPinyinLite-1.3.0-Uninstall-x64.exe' -PassThru
    foreach($file in $setup,$uninstaller){
        (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash+"  "+$file.Name|Set-Content -LiteralPath "$($file.FullName).sha256" -Encoding ascii
    }
} finally{Pop-Location}
