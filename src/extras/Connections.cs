using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Web.Script.Serialization;
using System.Windows;
using System.Windows.Controls;

namespace FluentExtras {
// Keep the active connection at the root for existing workers and 1.2.6
// profiles. All saved connections are in one DPAPI-protected atomic file.
internal sealed class ProfileFile : Profile {
    public Profile[] Others {get;set;}=Array.Empty<Profile>();
}
internal sealed class Connections {
    readonly string path=Store.FileName("provider.dat");
    byte[] original;
    readonly List<Profile> saved=new List<Profile>();
    readonly HashSet<string> hadKey=new HashSet<string>(StringComparer.Ordinal);
    internal Profile Active {get;private set;}
    internal bool Edited {get;private set;}
    internal static string Id(int provider,string address){
        var u=Profile.BaseAddress(address);
        if(u==null)return null;
        // Mirror Endpoint() exactly: scheme, port, path and protocol matter.
        string target=u.AbsoluteUri.TrimEnd('/');
        if(provider!=1&&!target.EndsWith("/chat/completions",StringComparison.Ordinal))
            target+="/chat/completions";
        return provider+"\n"+target;
    }
    static string Id(Profile p)=>Id(p.ProviderIndex,p.Url);
    static Profile Copy(Profile p)=>new Profile{Official=p.ProviderIndex==2,Gemini=p.Gemini,
        Url=p.Url??"",Model=p.Model??"",Key=p.Key??""};
    byte[] Snapshot(){
        try{return File.ReadAllBytes(path);}catch(FileNotFoundException){return null;}
        catch(DirectoryNotFoundException){return null;}
    }
    internal Connections(){
        original=Snapshot();
        if(original==null){Active=new Profile();return;}
        var data=ProtectedData.Unprotect(original,null,DataProtectionScope.CurrentUser);
        var file=new JavaScriptSerializer().Deserialize<ProfileFile>(Store.Utf8.GetString(data));
        if(file==null||file.Others==null)throw new InvalidDataException();
        Active=Copy(file);
        foreach(var p in new[]{Active}.Concat(file.Others)){
            if(p==null)throw new InvalidDataException();
            string id=Id(p);
            if(id==null){
                if(!string.IsNullOrEmpty(p.Key))throw new InvalidDataException();
                continue;
            }
            if(!string.IsNullOrEmpty(p.Key))hadKey.Add(id);
            if(!saved.Any(x=>Id(x)==id))saved.Add(Copy(p));
        }
    }
    internal IEnumerable<Profile> For(int provider)=>saved.Where(p=>p.ProviderIndex==provider);
    internal Profile Find(int provider,string url){
        var id=Id(provider,url);
        return id==null?null:saved.FirstOrDefault(p=>Id(p)==id);
    }
    internal void Remember(Profile current){
        Edited=true;
        Active=current;
        var id=Id(current);
        if(id==null)return;
        var existing=Find(current.ProviderIndex,current.Url);
        if(existing!=null)saved.Remove(existing);
        saved.Insert(0,Copy(current));
    }
    internal bool ClearsKey=>saved.Any(p=>p.Key.Length==0&&hadKey.Contains(Id(p)));
    internal void Commit(){
        if(!Edited)return;
        if(Active.Key.Length>0&&Id(Active)==null)throw new ArgumentException("请先填写有效的接口地址，再保存密钥。");
        var file=new ProfileFile{Official=Active.ProviderIndex==2,Gemini=Active.Gemini,
            Url=Active.Url,Model=Active.Model,Key=Active.Key,
            Others=saved.Where(p=>Id(p)!=Id(Active)&&(p.Key.Length>0||p.Model.Length>0)).ToArray()};
        // Two settings windows can be open at once. A stale window must
        // never silently overwrite a newer key or restore a removed one.
        using(var lease=new FileStream(path+".lock",FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None,1,FileOptions.DeleteOnClose)){
            var latest=Snapshot();
            if(original==null?latest!=null:latest==null||!original.SequenceEqual(latest))
                throw new ArgumentException("模型连接已在其他窗口更改，请重新打开设置后再试。");
            Store.WriteProfile(file);
            original=Snapshot();
            Edited=false;
        }
    }
}
internal sealed partial class Settings {
    Connections connections;
    bool loadingConnection;
    int shownProvider;
    string shownAddress;
    bool addressEdited;
    internal Func<bool> ConfirmClearKey;
    Profile Current()=>new Profile{Official=shownProvider==2,Gemini=shownProvider==1,
        Url=shownAddress,Model=TextBox("Model").Text.Trim(),Key=Get<PasswordBox>("Secret").Password.Trim()};
    void DisplayConnection(Profile p,bool keepAddress=false){
        loadingConnection=true;
        try{
            shownProvider=p.ProviderIndex;
            shownAddress=p.Url.Trim();
            TextBox("Url").IsReadOnly=shownProvider==2;
            if(!keepAddress)TextBox("Url").Text=shownAddress;
            TextBox("Model").Text=p.Model;
            Get<PasswordBox>("Secret").Password=p.Key;
            addressEdited=false;
        }finally{loadingConnection=false;}
        UpdateAddresses();
    }
    void UpdateAddresses(){
        var button=Btn("Addresses");
        button.Visibility=shownProvider!=2&&connections!=null&&connections.For(shownProvider)
            .Any(p=>Connections.Id(shownProvider,p.Url)!=Connections.Id(shownProvider,shownAddress))
            ?Visibility.Visible:Visibility.Collapsed;
    }
    void RememberConnection(){
        if(connections==null||loadingConnection)return;
        connections.Remember(Current());
        addressEdited=false;
    }
    void BindConnections(){
        var provider=Combo("Provider");var url=TextBox("Url");var secret=Get<PasswordBox>("Secret");
        try{connections=new Connections();}
        catch{
            Get<FrameworkElement>("Credentials").IsEnabled=false;
            Get<InkText>("KeyNote").Text="无法读取原有模型连接。已保护原文件，保存其他设置不会覆盖它。请检查当前 Windows 账户。";
            foreach(var key in Ai.Switches.Skip(1))Get<CheckBox>(key).IsEnabled=false;
            provider.SelectedIndex=0;DisplayConnection(new Profile());return;
        }
        provider.SelectedIndex=connections.Active.ProviderIndex;
        DisplayConnection(connections.Active);
        ConfirmClearKey=()=>MessageBox.Show(Page,"保存后将移除你手动清空的 API 密钥。继续吗？","移除密钥",
            MessageBoxButton.YesNo,MessageBoxImage.Warning,MessageBoxResult.No)==MessageBoxResult.Yes;
        provider.SelectionChanged+=(o,e)=>{
            int choice=provider.SelectedIndex;
            if(loadingConnection||choice<0)return;
            // The ComboBox already contains the new service. Use the old
            // displayed pair for drafts and never forward its password.
            if(!addressEdited)RememberConnection();
            var p=connections.For(choice).FirstOrDefault()??new Profile{Official=choice==2,Gemini=choice==1,
                Url=choice==2?Profile.DeepSeekUrl:choice==1?Gem:Open,Model=choice==2?Profile.DeepSeekModel:""};
            DisplayConnection(p);
            Info(p.Key.Length==0?"请填写该服务的模型和密钥。":"已恢复此服务的模型和密钥。");
        };
        url.TextChanged+=(o,e)=>{
            if(loadingConnection)return;
            string next=url.Text.Trim();
            var id=Connections.Id(shownProvider,next);
            if(id!=null&&id==Connections.Id(shownProvider,shownAddress)){
                shownAddress=next;return;
            }
            if(!addressEdited)RememberConnection();
            var match=connections.Find(shownProvider,next);
            DisplayConnection(match??new Profile{Gemini=shownProvider==1,Official=shownProvider==2,
                Url=next,Model=TextBox("Model").Text},true);
            shownAddress=next;addressEdited=match==null;
            Info(match!=null&&match.Key.Length>0?"已恢复此地址的模型和密钥。":"新地址不会使用原密钥。切回原地址可恢复。");
        };
        TextBox("Model").TextChanged+=(o,e)=>{if(!loadingConnection)addressEdited=false;};
        secret.PasswordChanged+=(o,e)=>{if(!loadingConnection)addressEdited=false;};
        Btn("Addresses").Click+=(o,e)=>{
            var menu=new ContextMenu{PlacementTarget=Btn("Addresses")};
            foreach(var profile in connections.For(shownProvider).ToArray()){
                if(Connections.Id(shownProvider,profile.Url)==Connections.Id(shownProvider,shownAddress))continue;
                var item=new MenuItem{Header=new TextBlock{Text=profile.Url,MaxWidth=465,TextTrimming=TextTrimming.CharacterEllipsis},ToolTip=profile.Url};
                item.Click+=(a,b)=>url.Text=profile.Url;
                menu.Items.Add(item);
            }
            menu.IsOpen=menu.HasItems;
        };
    }
}
}
