using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Collections.Generic;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using Microsoft.Win32;

namespace FluentExtras {
internal sealed class DictionaryPack {
    internal string Name,Source="-",Id=Guid.NewGuid().ToString("N");
    internal bool Enabled=true;
    internal readonly PackIndex Lines=new PackIndex();
}
internal sealed class PackIndex {
    internal int Count;
    internal byte[] Pending;
    // FPD2 matches src/dictionaries.h. The first index field is only a
    // bucket: the reader also compares every character of the actual code.
    struct Slot:IComparable<Slot>{
        internal uint Key,Offset;
        internal int Weight;
        public int CompareTo(Slot b){
            int v=Key.CompareTo(b.Key);if(v!=0)return v;
            v=(Offset>>30).CompareTo(b.Offset>>30);if(v!=0)return v;
            v=b.Weight.CompareTo(Weight);return v==0?Offset.CompareTo(b.Offset):v;
        }
    }
    const uint Start=2166136261;
    static uint Next(uint key,char c)=>unchecked((key^c)*16777619);
    static readonly char[] Separators={'\t',' '};
    internal int Compile(IEnumerable<string> input,int max,CancellationToken token){
        var seen=new HashSet<string>(StringComparer.Ordinal);
        var keys=new List<Slot>();var encoded=new byte[320];
        int skipped=0,baseKeys=0;bool header=false;
        using(var text=new MemoryStream()){
            foreach(string raw in input){
                token.ThrowIfCancellationRequested();
                string line=raw.Trim();
                if(line==""||line[0]=='#')continue;
                if(line=="---"){header=true;continue;}
                if(line=="..."){header=false;continue;}
                if(header)continue;
                int split=line.IndexOfAny(Separators);
                if(split<1||split>64||line.Length>1024){skipped++;continue;}
                int n=split;
                while(n<line.Length&&char.IsWhiteSpace(line[n]))n++;
                int end=line.IndexOf('\t',n);if(end<0)end=line.Length;
                string word=line.Substring(0,split);
                string code=line.Substring(n,end-n).Trim().ToLowerInvariant().Replace('\'',' ').Replace('ü','v');
                if(word.Any(char.IsControl)||code.Length==0||code.Length>90||code.Any(c=>c!=' '&&c!=';'&&(c<'a'||c>'z'))){
                    skipped++;continue;
                }
                if(code.Contains("  "))code=string.Join(" ",code.Split(new[]{' '},StringSplitOptions.RemoveEmptyEntries));
                string full=code.Replace(" ","");
                if(full.Length<1||full.Length>89||!seen.Add(word+"\t"+full)){skipped++;continue;}
                if(Count>=max)throw new ArgumentException("单个词库最多 30 万条，合计不超过 100 万条。");
                uint exact=Start,alias=Start;int initials=0;
                bool first=true;
                foreach(char c in code){
                    if(c==' '){first=true;continue;}
                    exact=Next(exact,c);
                    if(first){alias=Next(alias,c);initials++;}
                    first=false;
                }
                int weight=0;if(end<line.Length)int.TryParse(line.Substring(end+1),out weight);
                uint offset=(uint)text.Position;
                keys.Add(new Slot{Key=exact,Offset=offset,Weight=weight});
                if(initials>=2&&initials<full.Length)keys.Add(new Slot{Key=alias,Offset=offset|0x80000000,Weight=weight});
                baseKeys++;
                if(initials>=2&&initials<full.Length){
                    baseKeys++;
                    // One key per useful boundary, e.g. chuan+y+h+x,
                    // chuanyue+h+x, chuanyuehuo+x. Never generate 2^n subsets.
                    uint prefix=Start;int used=0,lastLength=initials;
                    for(int i=0;i<code.Length;i++){
                        if(code[i]!=' '){prefix=Next(prefix,code[i]);used++;continue;}
                        int length=used;uint mixed=prefix;
                        for(int j=i+1;j<code.Length;j++)if(code[j-1]==' '){length++;mixed=Next(mixed,code[j]);}
                        if(length==full.Length)break;
                        if(length==lastLength)continue;
                        lastLength=length;
                        keys.Add(new Slot{Key=mixed,Offset=offset|0x40000000,Weight=weight});
                    }
                }
                if(keys.Count>2500000)throw new ArgumentException("索引太大，请拆分词库。");
                string record=word+"\t"+code+"\n";
                int bytes=Store.Utf8.GetBytes(record,0,record.Length,encoded,0);
                text.Write(encoded,0,bytes);Count++;
            }
            if(Count==0)throw new ArgumentException("没有可用的词条，请检查编码和分隔符。");
            token.ThrowIfCancellationRequested();keys.Sort();token.ThrowIfCancellationRequested();
            var totalBytes=20+keys.Count*8+(int)text.Length;
            if(totalBytes>32*1024*1024)throw new ArgumentException("索引太大，请拆分词库。");
            Pending=new byte[totalBytes];
            using(var output=new BinaryWriter(new MemoryStream(Pending))){
                output.Write(0x32445046);output.Write(Count);output.Write(keys.Count);output.Write((int)text.Length);output.Write(baseKeys);
                foreach(var k in keys){output.Write(k.Key);output.Write(k.Offset);}
                output.Write(text.GetBuffer(),0,(int)text.Length);
            }
        }
        return skipped;
    }
}
internal sealed class DictionaryLibrary {
    static readonly string FilePath=Store.FileName("dictionaries.tsv"),DirectoryPath=Store.FileName("Dictionaries");
    static readonly UTF8Encoding Strict=new UTF8Encoding(false,true);
    internal readonly List<DictionaryPack> Items=new List<DictionaryPack>();
    internal bool Changed;
    HashSet<string> saved=new HashSet<string>();
    long stamp;
    const int Limit=1000000,Bytes=12*1024*1024,MaxPacks=64;
    static long Stamp()=>File.Exists(FilePath)?File.GetLastWriteTimeUtc(FilePath).Ticks:0;
    static bool Valid(string name)=>!string.IsNullOrWhiteSpace(name)&&name.Length<=64&&!name.Any(char.IsControl);
    static string PackFile(string id){
        if(!Guid.TryParseExact(id,"N",out var value)||value.ToString("N")!=id)throw new InvalidDataException();
        return Path.Combine(DirectoryPath,id+".fpd");
    }
    internal void Load(){
        stamp=Stamp();if(stamp==0)return;
        if(new FileInfo(FilePath).Length>Bytes)throw new InvalidDataException();
        List<string> legacy=null;
        foreach(string line in File.ReadLines(FilePath,Strict)){
            if(line.StartsWith("@pack\t",StringComparison.Ordinal)||line.StartsWith("@indexed\t",StringComparison.Ordinal)){
                if(legacy!=null)Items.Last().Lines.Compile(legacy,300000,CancellationToken.None);
                legacy=null;
                var fields=line.Split('\t');
                if(Items.Count>=MaxPacks||!Valid(fields.Last())||(fields[1]!="1"&&fields[1]!="0"))throw new InvalidDataException();
                var pack=new DictionaryPack{Name=fields.Last(),Enabled=fields[1]=="1"};
                if(fields[0]=="@indexed"&&fields.Length==6){
                    PackFile(fields[2]);
                    if(!saved.Add(fields[2])||!int.TryParse(fields[3],out pack.Lines.Count)||pack.Lines.Count<1||
                        pack.Lines.Count>300000||!Valid(fields[4]))throw new InvalidDataException();
                    pack.Id=fields[2];pack.Source=fields[4];
                }else if(fields[0]=="@pack"&&fields.Length==3)legacy=new List<string>();
                else throw new InvalidDataException();
                Items.Add(pack);continue;
            }
            if(legacy==null)throw new InvalidDataException();
            legacy.Add(line);
        }
        if(legacy!=null)Items.Last().Lines.Compile(legacy,300000,CancellationToken.None);
        if(Items.Sum(x=>x.Lines.Count)>Limit)throw new InvalidDataException();
    }
    internal int Import(string file,CancellationToken token=default){
        if(new FileInfo(file).Length>Bytes)throw new ArgumentException("文件超过 12 MiB。");
        string name=Path.GetFileNameWithoutExtension(file);
        if(name.EndsWith(".dict",StringComparison.OrdinalIgnoreCase))name=name.Substring(0,name.Length-5);
        return Add(name,"-",File.ReadLines(file,Strict),token);
    }
    internal int Add(string name,string source,IEnumerable<string> rows,CancellationToken token){
        if(!Valid(name)||Items.Any(x=>String.Equals(x.Name,name,StringComparison.OrdinalIgnoreCase)))
            throw new ArgumentException("文件名过长或已存在同名词库，请改名后导入。");
        if(Items.Count>=MaxPacks)throw new ArgumentException("最多可导入 64 个词库。");
        var pack=new DictionaryPack{Name=name,Source=source};
        int skipped=pack.Lines.Compile(rows,Math.Min(300000,Limit-Items.Sum(x=>x.Lines.Count)),token);
        token.ThrowIfCancellationRequested();Items.Add(pack);Changed=true;return skipped;
    }
    static void RemoveCopy(string id){
        try{
            var path=PackFile(id);
            if(!File.Exists(path)||(File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)return;
            using(var reader=new BinaryReader(new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete)))
                if(reader.ReadUInt32()!=0x32445046)return;
            File.Delete(path);
        }catch(IOException){}catch(UnauthorizedAccessException){}
    }
    internal void Save(){
        if(!Changed)return;
        Directory.CreateDirectory(DirectoryPath);
        if((File.GetAttributes(DirectoryPath)&FileAttributes.ReparsePoint)!=0)throw new IOException();
        using(var gate=new FileStream(Store.FileName("dictionaries.lock"),FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None)){
            if(Stamp()!=stamp)throw new ArgumentException("其他窗口已修改自定义词库，请重新打开设置。");
            var data=new StringBuilder();var ids=new HashSet<string>();var created=new List<string>();
            try{
                foreach(var pack in Items){
                    if(!ids.Add(pack.Id))throw new InvalidDataException();
                    var path=PackFile(pack.Id);
                    if(pack.Lines.Pending!=null){
                        using(var output=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                            created.Add(pack.Id);
                            output.Write(pack.Lines.Pending,0,pack.Lines.Pending.Length);output.Flush(true);
                        }
                    }
                    if(!File.Exists(path))throw new ArgumentException("词库文件已丢失，请移除并重新导入。");
                    data.Append("@indexed\t").Append(pack.Enabled?"1":"0").Append('\t').Append(pack.Id).Append('\t')
                        .Append(pack.Lines.Count).Append('\t').Append(pack.Source).Append('\t').AppendLine(pack.Name);
                }
                Store.Replace(FilePath,Strict.GetBytes(data.ToString()));
            }catch{foreach(var id in created)RemoveCopy(id);throw;}
            foreach(var id in saved.Except(ids))RemoveCopy(id);
            foreach(var item in Items)item.Lines.Pending=null;
            saved=ids;stamp=Stamp();Changed=false;
        }
    }
}
internal sealed partial class Settings {
    DictionaryLibrary library;
    internal DictionaryLibrary Packs=>library;
    CancellationTokenSource packOperation;
    bool catalogOpen;
    void EnsurePacks(){
        if(library!=null)return;
        try{
            var loaded=new DictionaryLibrary();loaded.Load();library=loaded;
            IconCaption(Btn("ImportPack"),"sign-in","导入词库");
            Btn("Catalog").Click+=(o,e)=>{
                if(packOperation!=null){packOperation.Cancel();return;}
                catalogOpen=!catalogOpen;DrawPacks();Info(catalogOpen?"选择要下载的专业词库。下载完成后请点「保存并应用」。":"修改后请点「保存并应用」。");
            };
            Btn("CatalogSource").Click+=(o,e)=>{
                try{System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(ProfessionalPack.Project){UseShellExecute=true});}
                catch{Info("来源：github.com/gaboolic/rime-frost · cn_dicts_cell");}
            };
            Page.Closed+=(o,e)=>packOperation?.Cancel();
            Btn("ImportPack").Click+=async(o,e)=>{
                if(packOperation!=null)return;
                var d=new OpenFileDialog{Title="导入自定义词库",Multiselect=true,Filter="UTF-8 词库|*.tsv;*.txt;*.dict.yaml"};
                if(d.ShowDialog(Page)!=true)return;
                string[] files=d.FileNames;
                await WithPackOperation(async token=>{
                    int added=0,skipped=0;string error="";
                    foreach(var path in files){
                        token.ThrowIfCancellationRequested();
                        Info("正在建立索引  ·  "+Path.GetFileName(path));
                        try{skipped+=await Task.Run(()=>library.Import(path,token),token);added++;}
                        catch(OperationCanceledException){throw;}
                        catch(ArgumentException ex){error=ex.Message;}
                        catch{error="读取失败，请检查 UTF-8 编码及文件权限。";}
                    }
                    catalogOpen=false;
                    Info("已添加 "+added+" 个，跳过 "+skipped+" 行。"+(error==""?"保存后生效。":error));
                });
            };
            DrawPacks();
        }catch{Btn("ImportPack").IsEnabled=Btn("Catalog").IsEnabled=false;Info("读取自定义词库失败，原文件已保留。");}
    }
    async Task WithPackOperation(Func<CancellationToken,Task> run){
        if(packOperation!=null)return;
        var stop=packOperation=new CancellationTokenSource();
        Btn("Save").IsEnabled=Btn("ImportPack").IsEnabled=false;
        Get<StackPanel>("PackRows").IsEnabled=Get<StackPanel>("CatalogRows").IsEnabled=false;
        Btn("Catalog").Content=catalogOpen?"取消下载":"取消导入";
        try{await run(stop.Token);}
        catch(OperationCanceledException){Info("操作已取消。已添加的词库可保存后使用。");}
        catch(InvalidDataException){Info("词表校验失败，未添加。请稍后重试。");}
        catch(ArgumentException ex){Info(ex.Message);}
        catch{Info("下载未完成，请检查网络后重试，已有词库不受影响。");}
        finally{
            stop.Dispose();packOperation=null;
            Btn("Save").IsEnabled=Btn("ImportPack").IsEnabled=true;
            Get<StackPanel>("PackRows").IsEnabled=Get<StackPanel>("CatalogRows").IsEnabled=true;
            DrawPacks();
        }
    }
    void DrawCatalog(){
        var stack=Get<StackPanel>("CatalogRows");stack.Children.Clear();
        foreach(var item in ProfessionalPack.Catalog){
            bool added=library.Items.Any(p=>p.Source==item.Key);
            var row=new DockPanel{Height=54,Margin=new Thickness(16,0,14,0)};
            var button=new Button{Content=added?"已添加":"下载",IsEnabled=!added,Margin=new Thickness(16,0,0,0),
                Width=87,Padding=new Thickness(8,3,8,3),VerticalAlignment=VerticalAlignment.Center};
            button.Click+=async(o,e)=>{
                await WithPackOperation(async token=>{
                    Info("正在下载「"+item.Name+"」…");
                    var progress=new Progress<int>(number=>{
                        if(packOperation!=null&&packOperation.Token==token)
                            Info(number<100?"正在下载「"+item.Name+"」  "+number+"%":"正在校验并建立索引…");
                    });
                    int skipped=await Task.Run(()=>item.Install(library,((IProgress<int>)progress).Report,token),token);
                    var current=library.Items.Last();
                    Info("已添加「"+item.Name+"」"+current.Lines.Count.ToString("N0")+" 条"+(skipped==0?"":"，跳过 "+skipped+" 行")+"。保存后生效。");
                });
            };
            DockPanel.SetDock(button,Dock.Right);row.Children.Add(button);
            var size=new InkText{Text=item.Size,FontSize=13,Foreground=Brushes.DimGray,VerticalAlignment=VerticalAlignment.Center};
            DockPanel.SetDock(size,Dock.Right);row.Children.Add(size);
            var body=new StackPanel{VerticalAlignment=VerticalAlignment.Center,Margin=new Thickness(0,0,12,0)};
            body.Children.Add(new InkText{Text=item.Name,FontWeight=FontWeights.Medium});
            body.Children.Add(new InkText{Text=item.Description,FontSize=12,Foreground=Brushes.DimGray,Margin=new Thickness(0,3,0,0),TextTrimming=TextTrimming.CharacterEllipsis});
            row.Children.Add(body);
            stack.Children.Add(new Border{Child=row,Background=Brushes.White,CornerRadius=new CornerRadius(12),Margin=new Thickness(0,0,0,6)});
        }
    }
    internal void DrawPacks(){
        var stack=Get<StackPanel>("PackRows");stack.Children.Clear();
        Btn("Catalog").Content=catalogOpen?"返回我的词库":"在线词库";
        Get<FrameworkElement>("CatalogHint").Visibility=Get<FrameworkElement>("CatalogScroll").Visibility=catalogOpen?Visibility.Visible:Visibility.Collapsed;
        Get<FrameworkElement>("PackScroll").Visibility=catalogOpen?Visibility.Collapsed:Visibility.Visible;
        Get<FrameworkElement>("PackEmpty").Visibility=!catalogOpen&&library.Items.Count==0?Visibility.Visible:Visibility.Collapsed;
        if(catalogOpen){
            Get<InkText>("PackCount").Text="在线词库  ·  "+ProfessionalPack.Catalog.Length+" 个专业领域";
            DrawCatalog();return;
        }
        void Summary()=>Get<InkText>("PackCount").Text=library.Items.Count+" 个词库  ·  已启用 "+
            library.Items.Count(x=>x.Enabled)+" 个  ·  "+library.Items.Where(x=>x.Enabled).Sum(x=>x.Lines.Count).ToString("N0")+" 条";
        Summary();
        foreach(var pack in library.Items){
            var row=new DockPanel{Height=62,Margin=new Thickness(16,0,14,0)};
            var remove=new Button{Content="删除",Padding=new Thickness(12,3,12,3),Margin=new Thickness(22,0,0,0),VerticalAlignment=VerticalAlignment.Center};
            remove.Click+=(o,e)=>{
                if(MessageBox.Show(Page,"移除「"+pack.Name+"」？保存后仅删除流光中的副本，原文件保留。","自定义词库",
                     MessageBoxButton.YesNo,MessageBoxImage.Question,MessageBoxResult.No)!=MessageBoxResult.Yes)return;
                library.Items.Remove(pack);library.Changed=true;DrawPacks();Info("已移除，保存后生效。");
            };
            DockPanel.SetDock(remove,Dock.Right);row.Children.Add(remove);
            var toggle=new CheckBox{IsChecked=pack.Enabled,Width=50,VerticalAlignment=VerticalAlignment.Center,ToolTip="启用或停用「"+pack.Name+"」"};
            System.Windows.Automation.AutomationProperties.SetName(toggle,pack.Name);
            toggle.Click+=(o,e)=>{pack.Enabled=toggle.IsChecked==true;library.Changed=true;Summary();Info("保存后生效。");};
            DockPanel.SetDock(toggle,Dock.Right);row.Children.Add(toggle);
            var label=new StackPanel{VerticalAlignment=VerticalAlignment.Center,Margin=new Thickness(0,0,12,0)};
            label.Children.Add(new InkText{Text=pack.Name,TextTrimming=TextTrimming.CharacterEllipsis,ToolTip=pack.Name});
            label.Children.Add(new InkText{Text=pack.Lines.Count.ToString("N0")+" 条词汇",FontSize=12,Foreground=Brushes.DimGray,Margin=new Thickness(0,3,0,0)});
            row.Children.Add(label);
            stack.Children.Add(new Border{Child=row,Background=Brushes.White,CornerRadius=new CornerRadius(12),Margin=new Thickness(0,0,0,8)});
        }
    }
}
}
