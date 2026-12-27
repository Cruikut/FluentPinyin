$ErrorActionPreference="Stop"
# Compact sorted UTF-16 tables, read only when a traditional candidate is used.
if(!('PhraseCompiler' -as [type])){
Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Collections.Generic;
using System.Text;
public static class PhraseCompiler{
  public static void Compile(string folder,string target,string[] files){
    var rules=new SortedDictionary<string,string>(StringComparer.Ordinal);
    int longest=0;
    foreach(string f in files)foreach(string row in File.ReadLines(Path.Combine(folder,f+".txt"))){
      int t=row.IndexOf('\t');if(t<1||row[0]=='#')continue;
      string key=row.Substring(0,t), val=row.Substring(t+1).Split(' ')[0];
      if(val.Length==0)continue;
      rules[key]=val;longest=Math.Max(longest,key.Length);
    }
    using(var stream=new BinaryWriter(File.Create(target))){
      stream.Write(rules.Count);stream.Write(longest);
      int off=0;
      foreach(var kv in rules){stream.Write(off);off+=kv.Key.Length+kv.Value.Length+2;}
      foreach(var kv in rules)stream.Write(Encoding.Unicode.GetBytes(kv.Key+"\0"+kv.Value+"\0"));
    }
  }
}
'@
}
$inputDir="$PWD\assets\opencc"
$outDir="$PWD\artifacts\app\data\build"
[PhraseCompiler]::Compile($inputDir,"$outDir\traditional.bin",@('STCharacters','STPhrases'))
[PhraseCompiler]::Compile($inputDir,"$outDir\taiwan.bin",@('TWPhrasesName','TWPhrasesOther','TWPhrasesIT'))
[PhraseCompiler]::Compile($inputDir,"$outDir\variants.bin",@('TWVariants'))
[PhraseCompiler]::Compile($inputDir,"$outDir\hongkong.bin",@('HKVariants'))
Copy-Item -LiteralPath "$inputDir\LICENSE" -Destination 'artifacts\app\opencc-LICENSE.txt'
