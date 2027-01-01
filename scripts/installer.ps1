$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try {
    $compiler = @($env:ISCC, "$PWD\.cache\Inno\ISCC.exe","$env:ProgramFiles\Inno Setup 7\ISCC.exe","C:\Program Files (x86)\Inno Setup 6\ISCC.exe") | Where-Object {$_ -and (Test-Path -LiteralPath $_)} | Select-Object -First 1
    if(!$compiler){throw "Set ISCC to your Inno Setup compiler path"}
    foreach($f in 'Uninstall.exe','unicode-LICENSE.txt','english-LICENSE.txt','english-notice-LICENSE.txt','FluentLite.exe','FluentExtras.exe','FluentText.dll','FluentExtras.exe.config','opencc-LICENSE.txt','phosphor-LICENSE.txt','data\build\fluent_base_0.schema.yaml','data\build\fluent_base_9.schema.yaml','data\build\traditional.bin','data\build\fluent_lite_9.prism.bin','FluentLiteTsf64.dll','FluentLiteTsf32.dll','rime.dll','data\build\fluent_lite.table.bin'){
        if(!(Test-Path -LiteralPath "artifacts\app\$f")){throw "Missing $f"}
    }
    Copy-Item -LiteralPath installer/guide.txt -Destination 'artifacts/app/使用说明.txt'
    & $compiler /Qp installer/FluentLite.iss 2>&1 | Tee-Object -FilePath .cache\iscc.log | Select-Object -Last 8
    if($LASTEXITCODE){throw "Inno Setup failed."}
    Get-ChildItem -Path release\*.exe |Format-Table Name,Length
} finally {Pop-Location}
