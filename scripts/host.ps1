$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try {
    $env:PATH="$HOME\.zig\zig-windows-x86_64-0.14.0;$env:PATH"
    & .\scripts\lexicon.ps1
    & .\scripts\inline.ps1
    & .\scripts\icon.ps1
    & .\scripts\icons.ps1
    zig c++ -target x86_64-windows-gnu -std=c++20 -O3 -s -fno-exceptions -fno-rtti -fno-threadsafe-statics -DUNICODE -D_UNICODE '-Wl,--subsystem,windows' -municode src/main.cpp .cache/lite.res -ldwrite -lwindowscodecs -lcomdlg32 -lcomctl32 -ldwmapi -luser32 -lgdi32 -ladvapi32 -lcrypt32 -lpsapi -lshell32 -lole32 -o artifacts/app/FluentLite.exe
    if($LASTEXITCODE){throw 'Host compilation failed'}
    zig c++ -target x86_64-windows-gnu -std=c++20 -Os -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE '-Wl,--subsystem,windows' -municode src/uninstall.cpp .cache/lite.res -lshell32 -ladvapi32 -luser32 -o artifacts/app/Uninstall.exe
    if($LASTEXITCODE){throw 'Uninstaller launcher build failed'}
    $probe=Start-Process -FilePath "$PWD\artifacts\app\Uninstall.exe" -ArgumentList '--self-test' -PassThru -Wait -WindowStyle Hidden
    if($probe.ExitCode){throw 'Uninstaller self test failed'}
    Get-Item artifacts/app/FluentLite.exe,artifacts/app/Uninstall.exe |Format-Table Name,Length
} finally {Pop-Location}
