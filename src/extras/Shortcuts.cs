using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows;
using System.Windows.Controls;

namespace FluentExtras {
internal sealed class QuickRow : INotifyPropertyChanged {
    internal string Code="",Body="";
    public string Trigger => Code.Length==0?"新短语":"/"+Code;
    public string Summary => string.IsNullOrWhiteSpace(Body)?"在右侧填写短语内容":Body.Replace("\r","").Replace('\n',' ').Replace('\t',' ').Trim();
    public event PropertyChangedEventHandler PropertyChanged;
    internal void Update(string code,string body){
        Code=code.Trim().TrimStart('/').ToLowerInvariant();Body=body;
        PropertyChanged?.Invoke(this,new PropertyChangedEventArgs(nameof(Trigger)));
        PropertyChanged?.Invoke(this,new PropertyChangedEventArgs(nameof(Summary)));
    }
}
internal sealed class QuickStore {
    internal const int MaxEntries=1000;
    internal static readonly string Path=Store.FileName("shortcuts.dat");
    internal readonly List<QuickRow> Rows=new List<QuickRow>();
    internal bool Enabled=true;
    static readonly Encoding Utf16=new UnicodeEncoding(false,false,true);
    internal static bool Valid(string code)=>Regex.IsMatch(code,@"\A[a-z][a-z0-9]{0,23}\z");
    internal void Load(){
        if(!File.Exists(Path))return;
        if(new FileInfo(Path).Length>1024*1024)throw new InvalidDataException();
        var bytes=ProtectedData.Unprotect(File.ReadAllBytes(Path),null,DataProtectionScope.CurrentUser);
        string[] parts;
        try{parts=Utf16.GetString(bytes).Split('\0');}finally{Array.Clear(bytes,0,bytes.Length);}
        if(parts.Length<3||parts[0]!="FS1"||(parts[1]!="1"&&parts[1]!="0")||parts.Last()!=""||
           parts.Length%2!=1||(parts.Length-3)/2>MaxEntries)throw new InvalidDataException();
        Enabled=parts[1]=="1";
        for(int i=2;i<parts.Length-1;i+=2){
            if(!Valid(parts[i])||string.IsNullOrWhiteSpace(parts[i+1])||parts[i+1].Length>255)throw new InvalidDataException();
            Rows.Add(new QuickRow{Code=parts[i],Body=parts[i+1]});
        }
    }
    internal byte[] Encode(out QuickRow invalid){
        var data=new StringBuilder("FS1\0").Append(Enabled?'1':'0').Append('\0');
        var seen=new HashSet<string>(StringComparer.Ordinal);
        foreach(var item in Rows){
            if(item.Code==""&&item.Body=="")continue;
            invalid=item;
            if(!Valid(item.Code))throw new ArgumentException("缩写以英文字母开头，只用字母和数字，最多 24 位。");
            if(string.IsNullOrWhiteSpace(item.Body)||item.Body.Length>255||item.Body.Contains('\0'))
                throw new ArgumentException("请填写短语正文，长度不能超过 255。");
            if(!seen.Add(item.Code+"\0"+item.Body))throw new ArgumentException("该缩写已有完全相同的正文，请修改或删除重复项。");
            data.Append(item.Code).Append('\0').Append(item.Body).Append('\0');
        }
        invalid=null;
        var plain=Utf16.GetBytes(data.ToString());
        try{return ProtectedData.Protect(plain,null,DataProtectionScope.CurrentUser);}
        finally{Array.Clear(plain,0,plain.Length);}
    }
}
internal sealed partial class Settings {
    readonly QuickStore shortcuts=new QuickStore();
    bool quickEdited,changing,otherEdited;
    QuickRow current;
    ListBox QuickList=>Get<ListBox>("QuickList");
    void InitQuick(){
        try{shortcuts.Load();}
        catch{
            Get<FrameworkElement>("QuickMain").IsEnabled=false;
            Get<InkText>("QuickHelp").Text="无法解密或读取快捷短语，原文件已保留。请确认使用原 Windows 账户。";
            return;
        }
        var enabled=Get<CheckBox>("QuickEnabled");enabled.IsChecked=shortcuts.Enabled;
        enabled.Click+=(o,e)=>{shortcuts.Enabled=enabled.IsChecked==true;quickEdited=true;};
        QuickList.SelectionChanged+=(o,e)=>{
            if(!changing&&QuickList.SelectedItem is QuickRow item)SelectQuick(item);
        };
        TextBox("QuickSearch").TextChanged+=(o,e)=>{if(!changing)FilterQuick();};
        TextBox("QuickCode").TextChanged+=EditQuick;
        TextBox("QuickBody").TextChanged+=EditQuick;
        Btn("QuickNew").Click+=(o,e)=>{
            if(shortcuts.Rows.Count>=QuickStore.MaxEntries){Info("最多保存 1000 条快捷短语。");return;}
            var empty=shortcuts.Rows.FirstOrDefault(x=>x.Code==""&&x.Body=="");
            FocusQuick(empty);
        };
        Btn("QuickDelete").Click+=(o,e)=>{
            if(current==null)return;
            int n=shortcuts.Rows.IndexOf(current);
            shortcuts.Rows.Remove(current);quickEdited=true;
            FocusQuick(shortcuts.Rows.Count>0?shortcuts.Rows[Math.Min(n,shortcuts.Rows.Count-1)]:null);
            Info("已从列表移除。保存后生效，取消可放弃本次更改。");
        };
        SelectQuick(shortcuts.Rows.FirstOrDefault());FilterQuick();
    }
    void FocusQuick(QuickRow row){
        changing=true;TextBox("QuickSearch").Clear();changing=false;
        SelectQuick(row);FilterQuick();TextBox("QuickCode").Focus();
    }
    void FilterQuick(){
        changing=true;
        string s=TextBox("QuickSearch").Text.Trim().TrimStart('/');
        var items=shortcuts.Rows.Where(x=>x.Code.IndexOf(s,StringComparison.OrdinalIgnoreCase)>=0||
                                      x.Body.IndexOf(s,StringComparison.OrdinalIgnoreCase)>=0).ToArray();
        QuickList.ItemsSource=items;
        QuickList.SelectedItem=current;
        if(QuickList.SelectedItem!=null)QuickList.ScrollIntoView(current);
        Get<InkText>("QuickEmpty").Visibility=items.Length==0?Visibility.Visible:Visibility.Collapsed;
        Get<InkText>("QuickEmpty").Text=s.Length==0?"暂无短语，在右侧添加第一条":"未找到匹配的短语";
        Get<InkText>("QuickTotal").Text="短语列表  ·  "+items.Length;
        changing=false;
    }
    void SelectQuick(QuickRow item){
        changing=true;current=item;
        TextBox("QuickCode").Text=item?.Code??"";
        TextBox("QuickBody").Text=item?.Body??"";
        changing=false;QuickInfo();
    }
    void QuickInfo(){
        Btn("QuickDelete").IsEnabled=current!=null;
        Get<InkText>("QuickCount").Text=TextBox("QuickBody").Text.Length+" / 255";
        Get<InkText>("QuickCaption").Text=current==null?"新增短语":"编辑短语";
        var code=current?.Code;
        Get<InkText>("QuickExample").Text=QuickStore.Valid(code??"")?
            "中文模式下输入 /"+code+"，按空格或数字插入。":"例如输入 /hf，选中后插入「收到，稍后回复。」";
    }
    void EditQuick(object sender,TextChangedEventArgs e){
        if(changing)return;
        bool added=current==null;
        if(added){current=new QuickRow();shortcuts.Rows.Add(current);}
        current.Update(TextBox("QuickCode").Text,TextBox("QuickBody").Text);
        quickEdited=true;
        if(added||TextBox("QuickSearch").Text.Length!=0){
            changing=true;TextBox("QuickSearch").Clear();changing=false;
            FilterQuick();
        }
        QuickInfo();
        Info("修改待保存。同一缩写可对应多条不同回复。");
    }
    byte[] ValidateQuick(){
        if(!quickEdited)return null;
        QuickRow bad=null;
        try{
            return shortcuts.Encode(out bad);
        }catch(ArgumentException){
            Show(3);
            if(bad!=null)FocusQuick(bad);
            throw;
        }
    }
}
}
