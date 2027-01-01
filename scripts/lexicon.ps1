$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try{
    [void](New-Item -Type Directory .cache -Force)
    [void](New-Item -Type Directory artifacts/app -Force)
    Copy-Item -LiteralPath 'assets/unicode/LICENSE.txt' -Destination 'artifacts/app/unicode-LICENSE.txt'
    function ConvertTo-WideString([string]$value){
        'L"'+$value.Replace('\','\\').Replace('"','\"').Replace("'","\'").Replace("\n",'\n')+'"'
    }
    $lines=@('static const Entry lexicon[]={')
    foreach($w in (Get-Content assets/seed_lexicon.json -Encoding utf8 -Raw|ConvertFrom-Json)){
        $en=($w.en|Select-Object -First 3|ForEach-Object { ConvertTo-WideString $_ }) -join ','
        $jp=($w.jp|Select-Object -First 3|ForEach-Object { ConvertTo-WideString $_ }) -join ','
        $lines+='{'+(ConvertTo-WideString $w.word)+','+(ConvertTo-WideString $w.def)+',{'+$en+'},{'+$jp+'}},'
    }
    foreach($line in Get-Content assets/common.tsv -Encoding utf8){
        $fields=$line.Split("`t")
        if($fields.Count -ne 4){throw "Invalid offline entry"}
        $lines+='{'+(ConvertTo-WideString $fields[0])+','+(ConvertTo-WideString $fields[3])+',{'+(ConvertTo-WideString $fields[1])+'},{'+(ConvertTo-WideString $fields[2])+'}},'
    }
    $kana=Get-Content assets/ja_readings.json -Encoding utf8 -Raw | ConvertFrom-Json -AsHashtable
    $senses=Get-Content assets/english_senses.json -Encoding utf8 -Raw |ConvertFrom-Json -AsHashtable
    # A standalone nationality label has a stable short form. Full phrases still use context.
    foreach($line in Get-Content assets/nationalities.tsv -Encoding utf8){
        $parts=$line.Split("`t")
        if($parts.Count -ne 6 -or $parts -contains ''){throw 'Invalid nationality entry'}
        $word,$short,$one,$many,$jp,$reading=$parts
        if($senses.Contains($word) -or $kana.Contains($jp)){throw "Duplicate nationality: $word"}
        $senses[$word]=@(@($short,'国籍'),@($one,'一个人'),@($many,'多人'))
        $kana[$jp]=$reading
        $meaning="介绍国籍时可以说「I’m $short」。明确指一个人时用「$one」，指多人时用「$many」。"
        $lines+='{'+(ConvertTo-WideString $word)+','+(ConvertTo-WideString $meaning)+',{'+(ConvertTo-WideString $short)+'},{'+(ConvertTo-WideString $jp)+'},true},'
    }
    $lines+='};'
    $writing=Get-Content assets/ja_writing.json -Encoding utf8 -Raw |ConvertFrom-Json -AsHashtable
    foreach($key in $writing.Keys){
        $pair=$writing[$key]
        if(!$kana.Contains($key) -or $pair.Count -ne 2 -or $pair -notcontains $key -or
            ($pair | Where-Object {[string]::IsNullOrWhiteSpace($_) -or $_.Length -ge 96})){throw "Invalid Japanese writing pair: $key"}
    }
    $lines+='static const Reading japaneseReadings[]={'
    foreach($jp in $kana.Keys){
        if($kana[$jp] -notmatch '^[ぁ-ゖー、。！？・ ]+$'){throw 'Invalid kana reading'}
        $forms=if($writing.Contains($jp)){$writing[$jp]}else{@($jp,$jp)}
        $lines+='{'+(ConvertTo-WideString $forms[0])+','+(ConvertTo-WideString $kana[$jp])+','+(ConvertTo-WideString $forms[1])+'},'
    }
    $lines+='};'
    $lines+='static const GlossOptions senseTable[]={'
    foreach($term in $senses.Keys){
        $alternatives=@($senses[$term] |ForEach-Object{
            if($_.Count -ne 2 -or [string]::IsNullOrWhiteSpace($_[0]) -or [string]::IsNullOrWhiteSpace($_[1]) -or $_[0].Length -ge 96 -or $_[1].Length -ge 40){throw "Invalid English choice"}
            '{'+(ConvertTo-WideString $_[0])+','+(ConvertTo-WideString $_[1])+'}'
        })
        if($alternatives.Count -gt 3){throw 'Too many offline choices'}
        $lines+='{'+(ConvertTo-WideString $term)+',{'+($alternatives -join ',')+'}},'
    }
    $lines+='};'
    $lines+='static Emoji icons[]={'
    foreach($em in (Get-Content assets/emoji_seed.json -Encoding utf8 -Raw|ConvertFrom-Json)){
        $lines+='{'+(ConvertTo-WideString $em.emoji)+','+(ConvertTo-WideString $em.name)+','+(ConvertTo-WideString $em.tags)+','+$em.baseRank+'},'
    }
    $lines+='};'
    $lines+='static const char vendorNotice[]=R"license('+(Get-Content native/liquidglass-LICENSE.txt -Raw -Encoding utf8)+')license";'
    [IO.File]::WriteAllLines("$PWD\.cache\lexicon.inc",$lines,[Text.UTF8Encoding]::new($false))
    [IO.File]::WriteAllText("$PWD\.cache\license.inc",'',[Text.UTF8Encoding]::new($false))
}finally{Pop-Location}
