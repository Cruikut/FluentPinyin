$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try {
    $env:PATH="$HOME\.zig\zig-windows-x86_64-0.14.0;$env:PATH"
    & .\scripts\lexicon.ps1
    & .\scripts\icon.ps1
    & .\scripts\icons.ps1
    zig c++ -target x86_64-windows-gnu -std=c++20 -O3 -s -fno-exceptions -fno-rtti -fno-threadsafe-statics -DUNICODE -D_UNICODE '-Wl,--subsystem,windows' -municode src/main.cpp .cache/lite.res -ldwrite -lwindowscodecs -lcomdlg32 -lcomctl32 -ldwmapi -luser32 -lgdi32 -ladvapi32 -lcrypt32 -lpsapi -lshell32 -lole32 -o artifacts/app/FluentLite.exe
    if($LASTEXITCODE){throw 'Host compilation failed'}
    Get-Item artifacts/app/FluentLite.exe|Format-Table Name,Length
} finally {Pop-Location}
