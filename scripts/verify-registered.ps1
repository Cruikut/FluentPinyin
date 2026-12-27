# Requires the Lite profile to be installed already. No system registration is performed.
param([switch]$NativeEditors)
$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
$priorChannel=$env:FLUENT_LITE_ISOLATED_TEST
try {
    $env:FLUENT_LITE_ISOLATED_TEST='1'

    if(!(Test-Path 'HKLM:\SOFTWARE\Microsoft\CTF\TIP\{DE63D3D1-F83E-4D99-B8D5-3EDC42B94FC4}')){throw 'No existing Lite profile.'}
    foreach($bits in 64,32){$arch=if($bits -eq 64){'amd64'}else{'x86'}; $xml=@"
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly manifestVersion="1.0" xmlns="urn:schemas-microsoft-com:asm.v1">
 <assemblyIdentity type="win32" name="FluentLite.InputTest" version="1.20.6.0" processorArchitecture="$arch"/>
 <file name="FluentLiteTsf$bits.dll"><comClass clsid="{DE63D3D1-F83E-4D99-B8D5-3EDC42B94FC4}" threadingModel="Apartment"/></file>
</assembly>
"@;Set-Content -LiteralPath "artifacts/test/app$bits.manifest" -Value $xml -Encoding utf8};
    $app=(Resolve-Path 'artifacts\app\FluentLite.exe').Path
    $work=New-Item -ItemType Directory -Force '.cache\field'
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$app
    $start.Arguments='--test-host --require-focus'
    $start.WorkingDirectory=$work.FullName
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.EnvironmentVariables['TEMP']=$work.FullName
    $start.EnvironmentVariables['TMP']=$work.FullName
    $proc=[Diagnostics.Process]::Start($start)
    try{
        Start-Sleep -Milliseconds 480
        if($proc.HasExited){throw "Host stopped: $($proc.ExitCode)"}
        foreach($bits in 64,32){
            & ".\artifacts\test\TestTsf$bits.exe" --registered --focus --local-bridge
            if($LASTEXITCODE){throw "Windows TSF $bits failed, exit $LASTEXITCODE"}
            Write-Output "ACTIVE_PROFILE_ROUTE_OK $bits"
        }
        if($NativeEditors){
            $env:FLUENT_TEST_MODE_TOGGLE='1'
            try{
                foreach($bits in 64,32){
                    & ".\artifacts\test\TestEdit$bits.exe" --interactive --local
                    if($LASTEXITCODE){throw "Editor test $bits failed, exit $LASTEXITCODE"}
                    Write-Output "NATIVE_EDITOR_TEST_OK $bits"
                }
            }finally{Remove-Item Env:FLUENT_TEST_MODE_TOGGLE -ErrorAction SilentlyContinue}
        }
    } finally{
        if(!$proc.HasExited){& $app --quit 2>&1|Out-Null;[void]$proc.WaitForExit(3000)}
        $proc.Dispose()
    }
    Get-Content "$work\host-memory.txt"
} finally {
    $env:FLUENT_LITE_ISOLATED_TEST=$priorChannel
    Pop-Location
}
