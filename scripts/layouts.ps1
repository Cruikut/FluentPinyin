# Build a prism per spelling scheme. All schemes share the compiled dictionary.
$source=New-Item -ItemType Directory -Path '.cache\schemas' -Force
Copy-Item -LiteralPath 'assets\cn_dicts' -Destination $source.FullName -Recurse -Force
Copy-Item -LiteralPath 'assets\fluent_lite.dict.yaml' -Destination $source.FullName -Force
$default=@('config_version: "2.0"','schema_list:')
$rules=@('','double_pinyin_flypy','double_pinyin','double_pinyin_mspy','double_pinyin_sogou')
$base=Get-Content -Raw -Encoding utf8 assets/fluent_lite.schema.yaml
$common=($base -split '  algebra:\s*\r?\n')[0].Replace('abcdefghijklmnopqrstuvwxyz','abcdefghijklmnopqrstuvwxyz;')
$full=($base -split '  algebra:\s*\r?\n')[1].Split('translator:')[0]
$fuzzy=@('    - derive/^([zcs])h/$1/','    - derive/^([zcs])([^h])/$1h$2/','    - derive/^n/l/','    - derive/^l/n/','    - derive/([aei])ng$/$1n/','    - derive/([aei])n$/$1ng/')
foreach($idx in 0..9){
    $scheme=$idx%5
    $id=if($idx){"fluent_lite_$idx"}else{'fluent_lite'}
    $default+="  - schema: $id"
    $header=$common.Replace('schema_id: fluent_lite',"schema_id: $id")
    if($scheme -lt 3){$header=$header.Replace('z;','z')}
    $algebra=if($idx -ge 5){$fuzzy}else{@()}
    $ruleset=if($scheme){Get-Content -Encoding utf8 "assets/spelling/$($rules[$scheme]).txt"}else{$full.TrimEnd()}
    $tail="translator:`n  prism: $id`n  user_dict: fluent_lite`n"+$base.Split('translator:')[-1].TrimStart([char[]]"`r`n")
    $yaml=($header+'  algebra:'),$algebra,$ruleset,$tail|ForEach-Object {$_}
    $yaml|Set-Content -LiteralPath "$source\$id.schema.yaml" -Encoding utf8NoBOM
}
$default+@('menu:','  page_size: 5')|Set-Content -LiteralPath "$source\default.yaml" -Encoding utf8NoBOM
