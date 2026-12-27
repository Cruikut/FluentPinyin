using System;
using System.IO;
using System.Net;
using System.Net.Http;
using System.Security.Cryptography;
using System.Threading;
using System.Threading.Tasks;

namespace FluentExtras {
// Only fixed public dictionary data, never executables, remote manifests,
// user-provided URLs, cookies, API credentials, candidates or local filenames.
internal sealed class ProfessionalPack {
    internal const string Commit="c3618f22c208846f9f73ef145e9659be29f0d9b4";
    internal const string Project="https://github.com/gaboolic/rime-frost/tree/"+Commit+"/cn_dicts_cell";
    internal static readonly ProfessionalPack[] Catalog={
        new ProfessionalPack("game","游戏","游戏名、角色、卡牌和常用术语",5405626,
            "EF7246C6C113B24B8033091926338B637B17A21A3E1037C536C47605CBDC72B7"),
        new ProfessionalPack("medication","医学与药学","病名、药品、解剖与临床术语",5522609,
            "F58F41C6167AAC2C34FE73F6EEACC00693D27D5ADB16B8D977ACFD33FA76172F"),
        new ProfessionalPack("shulihua","数理化","数学、物理与化学术语",1328820,
            "87FD06C33065443F68A16AB2FAA3F12EC0C42B4CD582A1B18001BC5B599D008E"),
        new ProfessionalPack("history","历史","历史事件、人物与典故",465641,
            "EF2A7E08E9D2729D36D1E24CBD3F3444CCA1B0EB4FAE11CC0E0F925CF1525305"),
        new ProfessionalPack("geography","地理","地理与地质术语",85547,
            "F78CEC3F88F6BBCB8970C6174D68819DF16D0F1A7731FA8ECF30F7E15602B956"),
        new ProfessionalPack("sport","体育","运动项目、球类术语与运动员",436778,
            "EDA6DCFA367D3E69A542C59E879311DD0045B38DFA3DB99F647D81FF597E6FE2")
    };
    internal readonly string Key,Name,Description;
    internal readonly int Length;
    readonly string digest;
    internal string Size=>Length<1024*1024?(Length/1024.0).ToString("F0")+" KB":(Length/1048576.0).ToString("F1")+" MB";
    ProfessionalPack(string key,string name,string description,int length,string sha){
        Key=key;Name=name;Description=description;Length=length;digest=sha;
    }
    internal int AddVerified(DictionaryLibrary library,byte[] data,CancellationToken token){
        if(data.Length!=Length)throw new InvalidDataException();
        using(var sha=SHA256.Create())
            if(BitConverter.ToString(sha.ComputeHash(data)).Replace("-","")!=digest)throw new InvalidDataException();
        using(var reader=new StringReader(Store.Utf8.GetString(data))){
            System.Collections.Generic.IEnumerable<string> Rows(){
                string row;
                while((row=reader.ReadLine())!=null)yield return row;
            }
            return library.Add(Name,Key,Rows(),token);
        }
    }
    internal async Task<int> Install(DictionaryLibrary library,Action<int> progress,CancellationToken token){
        using(var client=new HttpClient(new HttpClientHandler{AllowAutoRedirect=false,UseCookies=false,UseDefaultCredentials=false})){
            client.Timeout=TimeSpan.FromSeconds(20);
            string path=Commit+"/cn_dicts_cell/"+Key+".dict.yaml";
            var hosts=new[]{"https://raw.githubusercontent.com/gaboolic/rime-frost/",
                           "https://cdn.jsdelivr.net/gh/gaboolic/rime-frost@"};
            for(int attempt=0;attempt<hosts.Length;attempt++){
                token.ThrowIfCancellationRequested();
                byte[] data;
                try{
                    using(var timeout=CancellationTokenSource.CreateLinkedTokenSource(token)){
                        timeout.CancelAfter(60000);
                        using(var response=await client.GetAsync(hosts[attempt]+path,HttpCompletionOption.ResponseHeadersRead,timeout.Token).ConfigureAwait(false)){
                            if(response.StatusCode!=HttpStatusCode.OK)throw new HttpRequestException();
                            long? length=response.Content.Headers.ContentLength;
                            if(length.HasValue&&length.Value!=Length)throw new InvalidDataException();
                            data=new byte[Length];
                            using(var stream=await response.Content.ReadAsStreamAsync().ConfigureAwait(false))
                            using(timeout.Token.Register(()=>stream.Dispose())){
                                int read=0,percent=-1;
                                while(read<Length){
                                    int got=await stream.ReadAsync(data,read,Math.Min(65536,Length-read),timeout.Token).ConfigureAwait(false);
                                    if(got==0)throw new InvalidDataException();
                                    read+=got;
                                    int p=read*100/Length;
                                    if(percent!=p){percent=p;progress?.Invoke(p);}
                                }
                                if(await stream.ReadAsync(new byte[1],0,1,timeout.Token).ConfigureAwait(false)!=0)
                                    throw new InvalidDataException();
                            }
                        }
                    }
                }catch(Exception ex)when(ex is HttpRequestException||ex is IOException||ex is OperationCanceledException||ex is ObjectDisposedException){
                    token.ThrowIfCancellationRequested();
                    if(attempt==0)continue;
                    throw new IOException("未能完成下载。",ex);
                }
                token.ThrowIfCancellationRequested();
                return AddVerified(library,data,token);
            }
        }
        throw new IOException();
    }
}
}
