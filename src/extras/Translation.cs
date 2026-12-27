using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace FluentExtras {
// The provider's positional reply is untrusted. Keep each language independent
// and never move a usage label, reading or JP2 marker into an insertion slot.
internal static class Translation {
    const string Kana="あいうえおかきくけこがぎぐげごさしすせそざじずぜぞたちつてとだぢづでどなにぬねのはひふへほばびぶべぼぱぴぷぺぽまみむめもやゆよらりるれろわをん";
    static readonly string[] Latin=("a i u e o ka ki ku ke ko ga gi gu ge go sa shi su se so za ji zu ze zo "+
        "ta chi tsu te to da ji zu de do na ni nu ne no ha hi fu he ho ba bi bu be bo pa pi pu pe po "+
        "ma mi mu me mo ya yu yo ra ri ru re ro wa wo n").Split(' ');

    // Only compare simple, unambiguous readings. A multi-character loanword
    // (e.g. sushi) may legitimately have the same English and Japanese sound.
    static string Reading(string jp,string kana){
        if(jp.Length!=1||!Regex.IsMatch(jp,@"[\u3400-\u9fff]")||kana.Length<2||kana.Length>10)return "";
        var roman=new StringBuilder();
        foreach(char c in kana){
            int i=Kana.IndexOf(c>='ァ'&&c<='ヶ'?(char)(c-0x60):c);
            if(i<0)return "";
            roman.Append(Latin[i]);
        }
        return roman.ToString();
    }
    static bool LooksEnglish(string s)=>s.Length>0&&s.Length<=95&&s[0]!='!'&&
        Regex.IsMatch(s,@"[a-zA-Z]")&&!Regex.IsMatch(s,@"[\u3040-\u30ff\u3400-\u9fff\uac00-\ud7af\uf900-\ufaff\uff66-\uff9f]")&&
        !Regex.IsMatch(s,@"^(?:N/A|none|null|undefined|JP2)$",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);

    static string English(string raw,string reading){
        if(raw.Length==0||raw.Length>190)return "";
        var text=Regex.Replace(raw,@"^(?:EN|English|英文|英语)\s*[:：]\s*","",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);
        var pair=Regex.Match(text,@"^([^()（）]+?)\s*[(（]([^()（）]+)[)）]$");
        var head=pair.Success?pair.Groups[1].Value.Trim():text;
        var gloss=pair.Success?pair.Groups[2].Value.Trim():"";
        bool IsReading(string value)=>reading.Length!=0&&string.Equals(reading,
            Regex.Replace(value.Normalize(NormalizationForm.FormD),@"\p{Mn}",""),StringComparison.OrdinalIgnoreCase);
        if(!LooksEnglish(head)||IsReading(head))
            return LooksEnglish(gloss)&&!IsReading(gloss)?gloss:"";
        if(pair.Success&&!LooksEnglish(text))return head;
        return LooksEnglish(text)?text:"";
    }
    static string Japanese(string s)=>s.Length<=95&&Regex.IsMatch(s,@"[\u3041-\u3096\u30a1-\u30fa\u3400-\u9fff]")?s:"";
    internal static string Clean(string[] fields){
        string Get(int i,int limit=95)=>i<fields.Length&&fields[i].Length<=limit?fields[i]:"";
        var jp=Japanese(Get(1));
        var hira=jp==""?"":Get(2);
        bool pair=Get(4)=="JP2";
        var jp2=pair?Japanese(Get(5)):"";
        var kana2=jp2==""?"":Get(6);
        if(jp==""&&jp2!=""){jp=jp2;hira=kana2;jp2="";}
        var reading=Reading(jp,hira);
        var senses=new List<KeyValuePair<string,string>>();
        void Add(int word,int label){
            string value=English(Get(word,190),reading);
            if(value.Length==0||senses.Any(p=>string.Equals(p.Key,value,StringComparison.OrdinalIgnoreCase)))return;
            senses.Add(new KeyValuePair<string,string>(value,Get(label,39)));
        }
        Add(0,3);
        int start=pair?7:4;
        for(int i=start;i<fields.Length&&i<start+4;i+=2)Add(i,i+1);
        if(senses.Count==0&&jp=="")throw new FormatException();
        if(fields.Length==2&&senses.Count>0&&jp!="")return senses[0].Key+"|"+jp;
        var result=new List<string>{senses.Count>0?senses[0].Key:"",jp,hira,senses.Count>0?senses[0].Value:""};
        if(jp2!="")result.AddRange(new[]{ "JP2",jp2,kana2 });
        foreach(var sense in senses.Skip(1)){result.Add(sense.Key);result.Add(sense.Value);}
        return string.Join("|",result);
    }
}
}
