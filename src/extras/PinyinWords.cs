using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;

namespace FluentExtras {
// Runs only in the optional worker. Match every syllable (or its initial)
// against local readings before any model text reaches the candidate bar.
internal static class PinyinWords {
    static readonly Lazy<Dictionary<char,List<string>>> Readings=new Lazy<Dictionary<char,List<string>>>(Load);
    static Dictionary<char,List<string>> Load(){
        var result=new Dictionary<char,List<string>>();
        using(var source=typeof(PinyinWords).Assembly.GetManifestResourceStream("Readings.tsv"))
        using(var reader=new StreamReader(source,Store.Utf8)){
            string row;
            while((row=reader.ReadLine())!=null){
                if(row.Length<3||row[1]!='\t')continue;
                var fields=row.Split('\t');
                if(!result.TryGetValue(row[0],out var values))result.Add(row[0],values=new List<string>());
                values.Add(fields[1].Replace('ü','v'));
            }
        }
        return result;
    }
    internal static bool ValidCode(string code)=>code!=null&&code.Length<=48&&code.Length>=4&&
        code.Count(c=>c>='a'&&c<='z')>=4&&Regex.IsMatch(code,@"\A[a-z]+('[a-z]+)*\z");
    internal static string Input(string code,string context,bool includeHints){
        if(!ValidCode(code))return null;
        // Restrict automatic requests to spellings and recent Chinese words.
        string stripped=code.Replace("'","");
        if(Regex.IsMatch(stripped,@"mima|yanzhengma|password|passcode|apikey|accesstoken|privatekey|secret"))return null;
        var parts=(context??"").Split('|');
        if(!Regex.IsMatch(parts[0],@"\A[\u3400-\u9fff]{0,40}\z"))return null;
        string text="拼音："+code+"\n前文："+parts[0];
        if(includeHints){
            var hints=parts.Skip(1).Where(x=>Regex.IsMatch(x,@"\A[\u3400-\u9fff]{1,16}\z")).Distinct().Take(3).ToArray();
            if(hints.Length>0)text+="\n相关候选："+string.Join(" | ",hints);
        }
        return text;
    }
    internal static bool Matches(string code,string term){
        if(!ValidCode(code)||string.IsNullOrEmpty(term)||term.Length<2||term.Length>16||term.Length>code.Length)return false;
        ulong positions=1;
        foreach(char c in term){
            if(c<'\u3400'||c>'\u9fff'||!Readings.Value.TryGetValue(c,out var readings))return false;
            ulong next=0;
            for(int i=0;i<code.Length;i++){
                if((positions&(1UL<<i))==0)continue;
                int start=code[i]=='\''?i+1:i;
                if(start>=code.Length)continue;
                foreach(var r in readings){
                    if(r.Length==0||r[0]!=code[start])continue;
                    next|=1UL<<(start+1);
                    if(r.Length>=2&&r[1]=='h'&&start+1<code.Length&&code[start+1]=='h')next|=1UL<<(start+2);
                    if(start+r.Length<=code.Length&&string.CompareOrdinal(code,start,r,0,r.Length)==0)
                        next|=1UL<<(start+r.Length);
                }
            }
            if(next==0)return false;
            positions=next;
        }
        return (positions&(1UL<<code.Length))!=0;
    }
    internal static string Filter(string code,string reply){
        var terms=reply.Split('|').Select(x=>x.Trim().Trim('《','》','「','」','“','”').Replace("：","").Replace("·",""))
            .Where(x=>Matches(code,x)).Distinct().Take(3);
        return string.Join("|",terms);
    }
    // Only provider-generated tool metadata qualifies. Model text, cited
    // guesses, query strings and the mere presence of a tool do not.
    static IEnumerable<Dictionary<string,object>> CompletedSearches(object data){
        var root=data as Dictionary<string,object>;
        if(root==null||!root.TryGetValue("choices",out var choices))yield break;
        var choice=(choices as object[])?.FirstOrDefault() as Dictionary<string,object>;
        if(choice==null||!choice.TryGetValue("message",out var msg))yield break;
        var message=msg as Dictionary<string,object>;
        if(message==null||!message.TryGetValue("server_tool_calls",out var steps))yield break;
        foreach(var item in (steps as object[])??Array.Empty<object>()){
            var step=item as Dictionary<string,object>;
            if(step==null||!step.TryGetValue("calls",out var calls))continue;
            foreach(var row in (calls as object[])??Array.Empty<object>()){
                var call=row as Dictionary<string,object>;
                if(call!=null&&(!call.TryGetValue("kind",out var kind)||"search".Equals(kind))&&
                   call.TryGetValue("type",out var tool)&&"deepseek_web_search".Equals(tool)&&
                   call.TryGetValue("status",out var status)&&"completed".Equals(status))yield return call;
            }
        }
    }
    static bool Evidence(IEnumerable<Dictionary<string,object>> searches,string term){
        var hosts=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(var search in searches){
            if(!search.TryGetValue("sources",out var sources))continue;
            foreach(var item in (sources as object[])??Array.Empty<object>()){
                var source=item as Dictionary<string,object>;
                if(source==null||!source.TryGetValue("url",out var url)||
                   !Uri.TryCreate(url as string,UriKind.Absolute,out var uri)||
                   uri.Scheme!=Uri.UriSchemeHttps||uri.IsLoopback||uri.UserInfo!=""||uri.HostNameType!=UriHostNameType.Dns)continue;
                bool title=source.TryGetValue("title",out var name)&&name is string label&&
                    !label.Contains("://")&&label.Contains(term);
                // Short homophones are ambiguous: require two distinct hosts.
                if(title&&term.Length>=3)return true;
                if(title||source.TryGetValue("snippet",out var snip)&&snip is string summary&&summary.Contains(term)){
                    var host=uri.IdnHost.TrimEnd('.');
                    hosts.Add(host.StartsWith("www.",StringComparison.OrdinalIgnoreCase)?host.Substring(4):host);
                    if(hosts.Count>=2)return true;
                }
            }
        }
        return false;
    }
    internal static string Response(string code,string reply,object data,bool web){
        string valid=Filter(code,reply);
        var searches=web?CompletedSearches(data).ToArray():null;
        if(searches==null||searches.Length==0)return "A|"+valid;
        // Only the best validated spelling is eligible for a first-slot move.
        // Other results stay ordinary suggestions even if this request searched.
        var top=valid.Split('|')[0];
        if(top.Length>0&&Evidence(searches,top))return "V|"+top;
        return "W|"+valid;
    }
}
}
