$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
$priorChannel=$env:FLUENT_LITE_ISOLATED_TEST
try {
    $env:FLUENT_LITE_ISOLATED_TEST='1'
    $env:PATH="$HOME\.zig\zig-windows-x86_64-0.14.0;$env:PATH"

    zig c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE tests/appearance.cpp -luser32 -lgdi32 -ldwrite -ldwmapi -lole32 -luuid -lwindowscodecs -lpsapi -lcomdlg32 -lcomctl32 -o artifacts/test/Appearance.exe
    if($LASTEXITCODE){throw 'Appearance build failed.'}
    & ".\artifacts\test\Appearance.exe"
    if($LASTEXITCODE){throw "Candidate rendering failed. Code $LASTEXITCODE"}
    zig c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE tests/detail_window.cpp -luser32 -lgdi32 -ldwrite -lwindowscodecs -ldwmapi -lole32 -luuid -lpsapi -lcomdlg32 -lcomctl32 -o artifacts/test/Detail.exe
    if($LASTEXITCODE){throw 'Definition window build failed.'}
    & ".\artifacts\test\Detail.exe"
    if($LASTEXITCODE){throw 'Detached definition window test failed.'}
    zig c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE tests/emoji.cpp -luser32 -lgdi32 -ldwrite -ldwmapi -lole32 -luuid -lwindowscodecs -lpsapi -lcomdlg32 -lcomctl32 -o artifacts/test/Emoji.exe
    if($LASTEXITCODE){throw 'Emoji tests compilation failed.'}
    & ".\artifacts\test\Emoji.exe"
    if($LASTEXITCODE){throw "Emoji catalog or picker failed. Code $LASTEXITCODE"}
    & .\scripts\verify-features.ps1
    & .\scripts\verify-dictionaries.ps1
    foreach($bits in 64,32){
        $target=if($bits -eq 64){'x86_64-windows-gnu'}else{'x86-windows-gnu'}
        zig c++ -target $target -std=c++20 -Os -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE tests/native_edit.cpp -luser32 -limm32 -lole32 -loleaut32 -luuid -o "artifacts/test/TestEdit$bits.exe"
        if($LASTEXITCODE){throw "Native controls $bits build failed"}
        zig c++ -target $target -std=c++20 -Os -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE tests/search_view.cpp -luser32 -lgdi32 -ldwmapi -lole32 -luuid -o "artifacts/test/TestSearch$bits.exe"
        if($LASTEXITCODE){throw "Search view $bits build failed"}
        foreach($test in 'ipc','textstore'){
            $kind=if($test -eq 'ipc'){'Ipc'}else{'Tsf'}
            zig c++ -target $target -std=c++20 -O2 -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE "tests/$test.cpp" -lgdi32 -luser32 -lole32 -luuid -o "artifacts/test/Test$kind$bits.exe"
            if($LASTEXITCODE){throw "Build $kind $bits failed."}
        }
    }
    zig c++ -target x86_64-windows-gnu -std=c++20 -Os -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE tests/field.cpp -luser32 -lole32 -ldwmapi -lgdi32 -lpsapi -o artifacts/test/Field.exe; if($LASTEXITCODE){throw 'field compile'};
    $run=New-Item -ItemType Directory -Path (Join-Path "$PWD\.cache" ("试用 目录-"+[guid]::NewGuid().ToString('N')))
    $dest=New-Item -ItemType Directory -Path "$run\程序"
    $profile=New-Item -ItemType Directory -Path "$run\测试用户"
    foreach($file in 'FluentLite.exe','FluentExtras.exe','FluentText.dll','FluentExtras.exe.config','FluentLiteTsf32.dll','FluentLiteTsf64.dll','rime.dll','data'){
        Copy-Item -LiteralPath "artifacts\app\$file" -Destination $dest.FullName -Recurse
    }
    foreach($bits in 64,32){
        $name="FluentLiteTsf$bits.dll"
        if((Get-FileHash "artifacts/test/$name").Hash -ne (Get-FileHash "$dest\$name").Hash){throw "Test and release DLL mismatch"}
    }
    $exe="$dest\FluentLite.exe"
    & $exe --check-components 2>&1|Out-Null
    if($LASTEXITCODE){throw "Missing Windows TSF components"}
    Write-Output 'WINDOWS_COMPONENTS_OK'
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$exe
    $start.Arguments='--test-host'
    $start.WorkingDirectory=$profile.FullName
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    Copy-Item -LiteralPath 'artifacts\test\fixture-shortcuts.dat' -Destination "$profile\shortcuts.dat"
    $start.EnvironmentVariables['FLUENT_LITE_TEST_SHORTCUTS']=$profile.FullName
    $start.EnvironmentVariables['TEMP']=$profile.FullName
    $start.EnvironmentVariables['TMP']=$profile.FullName
    $start.EnvironmentVariables['PATH']="$env:SystemRoot\System32;$env:SystemRoot"
    $hostProcess=[Diagnostics.Process]::Start($start)
    try{
        & $exe --verify-startup 2>&1 | Out-Null
        if($LASTEXITCODE){throw 'Installer readiness check failed on cold start.'}
        Write-Output 'SETUP_READY_OK cold host reached engine + pipe + UI readiness'
        if($hostProcess.HasExited){throw "Host exited $($hostProcess.ExitCode)"}
        & ".\artifacts\test\Field.exe" $hostProcess.Id
        if($LASTEXITCODE){throw "Candidate window or modifier regression. Code $LASTEXITCODE"}
        foreach($kind in 'Ipc','Tsf'){
            foreach($bits in 64,32){
                & ".\artifacts\test\Test$kind$bits.exe" --shortcuts
                if($LASTEXITCODE){throw "Test $kind $bits failed. Code $LASTEXITCODE"}
                if($kind -eq 'Tsf'){
                    & ".\artifacts\test\TestTsf$bits.exe" --search
                    if($LASTEXITCODE){throw "Search host $bits failed. Code $LASTEXITCODE"}
                    & ".\artifacts\test\TestSearch$bits.exe"
                    if($LASTEXITCODE){throw "Search view pointer tests $bits failed. Code $LASTEXITCODE"}
                }
                Start-Sleep -Milliseconds 100
            }
        }
        $hostProcess.Refresh()
        $modules=$hostProcess.Modules.ModuleName
        if($modules -notcontains 'rime.dll' -or $modules -notcontains 'dwrite.dll' -or ($modules -match '^(coreclr|d3d11|nvgpucomp64|nvwgf2umx|d2d1)\.dll$')){throw 'Unexpected rendering or runtime modules'}
        Write-Output 'LITE_NATIVE_MODULES_OK'
    }finally{
        if(!$hostProcess.HasExited){
            & $exe --quit 2>&1 | Out-Null
            if(!$hostProcess.WaitForExit(4500)){throw 'Test host failed to exit.'}
        }
        $hostProcess.Dispose()
    }
    Get-Content "$profile\host-memory.txt"
    Write-Output 'LITE_LOCAL_TESTS_OK'
} finally {
    $env:FLUENT_LITE_ISOLATED_TEST=$priorChannel
    Pop-Location
}
