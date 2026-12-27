$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try {
    $env:PATH="$HOME\.zig\zig-windows-x86_64-0.14.0;$env:PATH"
    foreach($folder in 'artifacts\app','.cache','artifacts\test') { [void](New-Item -ItemType Directory -Force $folder) }
    & .\scripts\icon.ps1
    foreach($bits in 64,32){
        $target=if($bits -eq 64){'x86_64-windows-gnu'}else{'x86-windows-gnu'}
        $flags=@('-target',$target,'-std=c++20','-Os','-s','-fno-rtti','-fno-exceptions','-fno-stack-protector','-DUNICODE','-D_UNICODE')
        $name="FluentLiteTsf$bits.dll"
        zig c++ @flags -shared -nostdlib -isystem "$HOME\.zig\zig-windows-x86_64-0.14.0\lib\libc\include\any-windows-any" -fno-builtin src/tsf/Bridge.cpp src/tsf/TsfBridge.def .cache/lite.res -lkernel32 -luser32 -lgdi32 -ldwmapi -lole32 -loleaut32 -ladvapi32 -luuid -o "artifacts/test/$name"
        if($LASTEXITCODE){throw "Bridge $bits build failed"}
        Copy-Item -LiteralPath "artifacts/test/$name" -Destination "artifacts/app/$name"
        zig c++ @flags tests/tsf_self_test.cpp -lole32 -luser32 -lgdi32 -o "artifacts/test/BridgeTest$bits.exe"
        if($LASTEXITCODE){throw "Bridge self-test $bits build failed"}
        & ".\artifacts\test\BridgeTest$bits.exe"
        if($LASTEXITCODE){throw "Bridge test $bits failed"}
    }
}finally{Pop-Location}
