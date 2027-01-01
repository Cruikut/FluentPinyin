# Compile offline completion data once. No network, profile or runtime scan.
$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try {
    $null=New-Item -ItemType Directory -Path .cache,artifacts\app -Force
    if(!('FluentInlineData' -as [type])){
        Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
public static class FluentInlineData {
    public static void Build(string root){
        var words=new SortedDictionary<string,int>(StringComparer.Ordinal);
        foreach(var name in new[]{"technical","common"})
            foreach(var s in File.ReadLines(Path.Combine(root,"assets/english/"+name+".txt"))){
                if(!Regex.IsMatch(s,@"^[a-z]{4,24}$"))throw new InvalidDataException("Invalid English entry in "+name);
                if(!words.ContainsKey(s))words.Add(s,words.Count);
            }
        var syllables=new SortedSet<string>(StringComparer.Ordinal);
        foreach(var s in File.ReadLines(Path.Combine(root,"assets/cn_dicts/8105.dict.yaml"))){
            var f=s.Split('\t');
            if(f.Length>=2&&f[0].Length==1&&Regex.IsMatch(f[1],@"^[a-z]{1,6}$"))syllables.Add(f[1]);
        }
        if(syllables.Count<380||words.Count<10000||words.Count>65535)throw new InvalidDataException("Incomplete word index");
        using(var o=new StreamWriter(Path.Combine(root,".cache/inline.inc"),false,new UTF8Encoding(false))){
            o.WriteLine("static constexpr char syllables[][7]={");
            foreach(var s in syllables)o.WriteLine("\""+s+"\",");
            o.WriteLine("};\nstatic constexpr char pool[]=");
            foreach(var word in words.Keys)o.WriteLine("\""+word+"\\0\"");
            o.WriteLine(";\nstatic constexpr Index entries[]={");
            int at=0;
            foreach(var pair in words){o.WriteLine("{"+at+","+pair.Value+"},");at+=pair.Key.Length+1;}
            o.WriteLine("};");
        }
        Console.WriteLine("INLINE_DATA_OK words="+words.Count+" syllables="+syllables.Count);
    }
}
'@
    }
    [FluentInlineData]::Build($PWD.Path)
    Copy-Item -LiteralPath assets\english\LICENSE.txt -Destination 'artifacts\app\english-LICENSE.txt'
    Copy-Item -LiteralPath assets\english\NOTICE.txt -Destination 'artifacts\app\english-notice-LICENSE.txt'
} finally {Pop-Location}
