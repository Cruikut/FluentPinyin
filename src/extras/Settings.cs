using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Reflection;
using System.Threading;
using System.Windows;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Controls;
using System.Text.RegularExpressions;
using Microsoft.Win32;
namespace FluentExtras {
internal sealed class Phrase {
    public string Word{get;set;}
    public string Code{get;set;}
    public int Rank{get;set;}
    public int Count{get;set;}
    public bool Manual{get;set;}
    public string From=>Manual?"自定义":"已学习";
    internal string LearnedState="普通";
    public string State=>Manual?(Rank==1?"置顶":Rank==-1?"降频":"普通"):LearnedState;
    public string Id=>Word+"\t"+Code.Replace(" ","").Replace("'","");
    public string Line=>Word+"\t"+Code+"\t"+Rank;
    internal static Phrase Parse(string text,bool manual,int repeat=3,int minutes=30){
        string[] items=text.Split('\t');
        if(items.Length<2)return null;
        var p=new Phrase{Word=items[0].Trim(),Code=Regex.Replace(items[1].Trim().ToLowerInvariant(),@"['\s]+"," "),Manual=manual};
        if(p.Word.Length<1||p.Word.Length>64||p.Word.Any(char.IsControl)||p.Code.Length>90||!Regex.IsMatch(p.Code,@"^[a-z;]+( [a-z;]+)*$"))return null;
        int rank=0,count=0;
        if(items.Length>2)int.TryParse(items[2],out rank);
        if(items.Length>3)int.TryParse(items[3],out count);
        p.Rank=rank>=-3&&rank<=1?rank:0;p.Count=count;
        if(!manual&&items.Length>=12&&long.TryParse(items[4],out var last)&&
            long.TryParse(items[9],out var until)&&int.TryParse(items[6],out var streak)){
            long now=DateTimeOffset.UtcNow.ToUnixTimeSeconds();
            // In the new format a zero preference score is authoritative:
            // never infer a permanent preference that was explicitly displaced.
            bool stable=items.Length>=13&&int.TryParse(items[12],out var score)&&score>0;
            if(items.Length==12&&rank==0&&until>0&&int.TryParse(items[7],out var days)&&days>=2&&
               int.TryParse(items[10],out var votes)&&votes>=Math.Max(2,repeat)&&
               long.TryParse(items[8],out var since)&&since>0&&since<=last&&last<=253402300799L){
                stable=DateTimeOffset.FromUnixTimeSeconds(since).LocalDateTime.Date!=
                       DateTimeOffset.FromUnixTimeSeconds(last).LocalDateTime.Date;
            }
            bool temporary=items.Length<14||int.TryParse(items[13],out var points)&&points>0;
            if(rank==0&&stable)p.LearnedState="长期偏好";
            else if(rank==0&&temporary&&now>=last&&now<until)p.LearnedState="临时优先";
            else if(rank==0&&streak>0&&streak<repeat&&now>=last&&now-last<minutes*60)
                p.LearnedState="连选 "+streak+"/"+repeat;
        }
        return p;
    }
}
internal sealed partial class Settings {
    internal readonly Window Page;
    T Get<T>(string id) where T:class => (T)Page.FindName(id);
    TextBox TextBox(string n)=>Get<TextBox>(n);
    Button Btn(string n)=>Get<Button>(n);
    ComboBox Combo(string n)=>Get<ComboBox>(n);
    DataGrid List=>Get<DataGrid>("List");
    void Info(string s)=>Get<InkText>("Status").Text=s;
    readonly Dictionary<string,string> cfg=Store.Read();
    readonly string[] flags={"Learn","Local","PerApp","Fuzzy","Translate","Predict","Explain","Correct","ShareSuggestions","SkipCloudWhenLocal","ComposeWords","ComposeHints","ComposeSearch","WordCompletion","InlineEnglish","InlineEmoji"};

    readonly Dictionary<string,Phrase> rows=new Dictionary<string,Phrase>();
    readonly HashSet<string> removed=new HashSet<string>();
    bool dirty,record;
    long dictionaryRevision;
    internal Func<bool> ConfirmClear;
    int hot;
    static readonly string[] headings={"输入习惯","个人词库","AI 联想与翻译","快捷短语","词库学习","模型连接","自定义词库"};
    const string Open="https://api.openai.com/v1",Gem="https://generativelanguage.googleapis.com/v1beta";
    internal Settings(int section){
        Page=InkText.WindowFrom("Settings.xaml");
        WindowBrand.Apply(Page);
        string[] symbols={"keyboard","book-open","sparkle","chat-circle-dots","brain","link","list"};
        for(int i=0;i<headings.Length;i++){
            int idx=i;
            IconCaption(Btn("Nav"+i),symbols[i],headings[i],true);Btn("Nav"+i).Click+=(o,e)=>Show(idx);
        }
        IconCaption(Btn("Test"),"link","测试连接");
        IconCaption(Btn("Pin"),"push-pin","置顶");
        IconCaption(Btn("Delete"),"trash","删除");
        IconCaption(Btn("Import"),"sign-in","导入");
        IconCaption(Btn("Export"),"sign-out","导出");
        IconCaption(Btn("QuickDelete"),"trash","删除");
        Combo("Scheme").ItemsSource=new[]{"全拼","小鹤双拼","自然码双拼","微软双拼","搜狗双拼"};
        Combo("Region").ItemsSource=new[]{"通用繁体","台湾繁体与地区用词","香港繁体"};
        Combo("JapaneseForm").ItemsSource=new[]{"汉字假名混写","日语原文"};
        Combo("JapaneseForm").SelectedIndex=cfg.Get("JapaneseForm")=="3"?1:0;
        Combo("Provider").ItemsSource=new[]{"OpenAI 兼容接口","Gemini 原生接口","DeepSeek 官方"};
        foreach(var v in new[]{"Scheme","Region"}){
            int i;Combo(v).SelectedIndex=int.TryParse(cfg.Get(v),out i)&&i>=0&&i<Combo(v).Items.Count?i:v=="Region"?1:0;
        }
        foreach(var k in flags)Get<CheckBox>(k).IsChecked=cfg.Yes(k,k=="Learn"||k=="Local"||k=="PerApp"||k=="InlineEnglish"||k=="InlineEmoji");
        SetUpFuzzy();
        SetUpNumbers();
        void UpdateHints(){
            bool local=Get<CheckBox>("Local").IsChecked==true;
            bool skip=Get<CheckBox>("SkipCloudWhenLocal").IsChecked==true;
            bool predict=Get<CheckBox>("Predict").IsChecked==true;
            Get<CheckBox>("SkipCloudWhenLocal").IsEnabled=local&&predict;
            Get<CheckBox>("ShareSuggestions").IsEnabled=local&&!skip&&predict;
            Get<InkText>("PredictionNote").Text=!local?"在「输入习惯」中打开「本地联想」，即可搭配 AI 续写。":
                !predict?"打开 AI 联想续写后，可设置本地候选的使用方式。":
                skip?"有本地建议时不请求 AI，因此不向 AI 提供词库候选。":"只有打开候选参考开关，才会发送与前文相关的候选。";
        }
        Get<CheckBox>("Predict").Click+=(o,e)=>UpdateHints();
        Get<CheckBox>("Local").Click+=(o,e)=>UpdateHints();
        Get<CheckBox>("SkipCloudWhenLocal").Click+=(o,e)=>UpdateHints();
        UpdateHints();
        TextBox("Blocked").Text=cfg.Get("Blocked");
        if(!int.TryParse(cfg.Get("CorrectionKey"),out hot))hot=1024|'C';
        ShowHotkey();
        Btn("Hotkey").Click+=(o,e)=>{record=true;Btn("Hotkey").Content="按下组合键";};
        Page.PreviewKeyDown+=Capture;
        BindConnections();
        void UpdateWordOptions(){
            bool full=Combo("Scheme").SelectedIndex==0;
            bool enabled=full&&Get<CheckBox>("ComposeWords").IsChecked==true;
            bool supported=Ai.SupportsSearch(new Profile{Gemini=Combo("Provider").SelectedIndex==1,
                Url=TextBox("Url").Text.Trim(),Model=TextBox("Model").Text.Trim()});
            if(connections==null){
                Get<CheckBox>("ComposeWords").IsEnabled=Get<CheckBox>("ComposeHints").IsEnabled=Get<CheckBox>("ComposeSearch").IsEnabled=false;
                return;
            }
            Get<CheckBox>("ComposeWords").IsEnabled=full;
            Get<CheckBox>("ComposeHints").IsEnabled=enabled;
            Get<CheckBox>("ComposeSearch").IsEnabled=enabled&&supported;
            Get<InkText>("SearchNote").Text=!full?"云词库暂不支持双拼。切换为全拼后可使用。":
                !supported?"热搜需在「模型连接」选择 DeepSeek 官方 deepseek-flash。其他模型可用自动联想。":
                !enabled?"先打开 AI 自动联想。热搜会按需联网检索新词，可能额外计费。":
                "由 DeepSeek 判断是否搜索，可能发送关键词并额外计费。只有检索成功才显示联网来源。";
        }
        Combo("Scheme").SelectionChanged+=(o,e)=>UpdateWordOptions();
        Get<CheckBox>("ComposeWords").Click+=(o,e)=>UpdateWordOptions();
        TextBox("Model").TextChanged+=(o,e)=>UpdateWordOptions();
        TextBox("Url").TextChanged+=(o,e)=>UpdateWordOptions();
        Combo("Provider").SelectionChanged+=(o,e)=>UpdateWordOptions();
        UpdateWordOptions();
        Btn("Test").Click+=async(o,e)=>{
            Btn("Test").IsEnabled=false;Info("正在测试连接…");
            try{
                var target=Current();
                await Ai.Ask(target,1,"候选：你好",CancellationToken.None);
                var now=Current();
                Info(target.ProviderIndex==now.ProviderIndex&&target.Url==now.Url&&target.Model==now.Model&&target.Key==now.Key
                    ?"连接成功。点击「保存并应用」保留配置。":"连接信息已更改，请重新测试。");
            }catch(ArgumentException ex){Info(ex.Message);}
            catch(InvalidOperationException ex){Info(ex.Message.StartsWith("服务返回 HTTP ")?ex.Message:"连接失败，请核对服务信息。");}
            catch{Info("连接失败，请检查地址、模型、密钥和响应格式。");}
            finally{Btn("Test").IsEnabled=true;}
        };
        using(var revision=Store.OpenDictionary()){
            dictionaryRevision=Store.Revision(revision);
            ReadPhrases(false);ReadPhrases(true);
        }
        Refresh();
        TextBox("Search").TextChanged+=(o,e)=>Refresh();
        Btn("Add").Click+=(o,e)=>{
            var p=Phrase.Parse(TextBox("Word").Text+"\t"+TextBox("Code").Text,true);
            if(p==null){Info("请填写词条及字母编码，如 林星澜 和 lin xing lan。");return;}
            rows[p.Id]=p;removed.Remove(p.Id);dirty=true;TextBox("Word").Clear();TextBox("Code").Clear();TextBox("Search").Clear();Refresh();Info("已添加，保存后生效。");
        };
        Btn("Pin").Click+=(o,e)=>Rank(1);
        Btn("Normal").Click+=(o,e)=>Rank(0);
        Btn("Down").Click+=(o,e)=>Rank(-1);
        Btn("Delete").Click+=(o,e)=>Rank(-2);
        ConfirmClear=()=>MessageBox.Show(Page,
            "将立即清空所有自定义、导入和学习记录，包括筛选后未显示的词条，未保存的词库编辑也会丢弃。\n\n独立词库、基础词库、Rime 历史和快捷短语会保留。此操作无法撤销，确定清空吗？",
            "清空个人词库",MessageBoxButton.YesNo,MessageBoxImage.Warning,MessageBoxResult.No)==MessageBoxResult.Yes;
        Btn("ClearDictionary").Click+=(o,e)=>ClearDictionary();
        Btn("Import").Click+=(o,e)=>Import();
        Btn("Export").Click+=(o,e)=>Export();
        Btn("Close").Click+=(o,e)=>Page.Close();
        Btn("Save").Click+=(o,e)=>Save();
        InitQuick();
        foreach(var id in flags)Get<CheckBox>(id).Click+=(o,e)=>otherEdited=true;
        foreach(var id in new[]{"Scheme","Region","JapaneseForm","Provider"})Combo(id).SelectionChanged+=(o,e)=>otherEdited=true;
        foreach(var id in new[]{"Url","Model","Blocked"})TextBox(id).TextChanged+=(o,e)=>otherEdited=true;
        Get<PasswordBox>("Secret").PasswordChanged+=(o,e)=>otherEdited=true;
        Show(section);
    }
    // The original fuzzy switch applied groups 0–6. f/h is opt-in.
    const int OriginalFuzzy=127;
    static readonly string[] FuzzyPairs={"FuzzyZ","FuzzyC","FuzzyS","FuzzyN","FuzzyAn","FuzzyEn","FuzzyIn","FuzzyF"};
    int FuzzyMask(){
        int mask=0;
        for(int i=0;i<FuzzyPairs.Length;i++)if(Get<CheckBox>(FuzzyPairs[i]).IsChecked==true)mask|=1<<i;
        return mask;
    }
    void SetUpFuzzy(){
        var master=Get<CheckBox>("Fuzzy");
        void Expand()=>Get<FrameworkElement>("FuzzyGroups").Visibility=master.IsChecked==true?Visibility.Visible:Visibility.Collapsed;
        void Select(int value){
            for(int i=0;i<FuzzyPairs.Length;i++)Get<CheckBox>(FuzzyPairs[i]).IsChecked=(value&(1<<i))!=0;
        }
        master.Checked+=(s,e)=>Expand();master.Unchecked+=(s,e)=>Expand();Expand();
        Select(int.TryParse(cfg.Get("FuzzyMask"),out var mask)&&mask>=0&&mask<=255?mask:OriginalFuzzy);
        foreach(var pair in FuzzyPairs)Get<CheckBox>(pair).Click+=(s,e)=>otherEdited=true;
        Btn("ClearFuzzy").Click+=(s,e)=>{Select(0);otherEdited=true;};
        Btn("ResetFuzzy").Click+=(s,e)=>{Select(OriginalFuzzy);otherEdited=true;};
    }
    static readonly Dictionary<string,System.Windows.Media.Geometry> vectors=new Dictionary<string,System.Windows.Media.Geometry>();
    static void IconCaption(Button target,string symbol,string text,bool navigation=false){
        if(!vectors.TryGetValue(symbol,out var path)){
            var doc=new System.Xml.XmlDocument{XmlResolver=null};
            using(var file=Assembly.GetExecutingAssembly().GetManifestResourceStream("Icons."+symbol+".svg"))doc.Load(file);
            path=System.Windows.Media.Geometry.Parse("F1 "+doc.DocumentElement.FirstChild.Attributes["d"].Value);
            path.Freeze();vectors[symbol]=path;
        }
        var glyph=new System.Windows.Shapes.Path{Data=path};
        glyph.SetBinding(System.Windows.Shapes.Shape.FillProperty,new System.Windows.Data.Binding("Foreground"){Source=target});
        var canvas=new Canvas{Width=256,Height=256};canvas.Children.Add(glyph);
        var box=new Viewbox{Width=navigation?22:17,Height=navigation?22:17,Child=canvas};
        var panel=new StackPanel{Orientation=Orientation.Horizontal};
        panel.Children.Add(box);
        panel.Children.Add(new InkText{Text=text,Margin=new Thickness(navigation?12:7,0,0,0),VerticalAlignment=VerticalAlignment.Center});
        target.Content=panel;System.Windows.Automation.AutomationProperties.SetName(target,text);
    }
    void Show(int i){
        for(int j=0;j<headings.Length;j++){
            Get<FrameworkElement>("Panel"+j).Visibility=i==j?Visibility.Visible:Visibility.Collapsed;
            Btn("Nav"+j).Style=(Style)Page.FindResource(i==j?"SelectedTab":"Tab");
        }
        currentSection=i;
        Page.Title="流光拼音   ·   "+headings[i];
        Get<InkText>("SectionTitle").Text=headings[i];
        Btn("ResetValues").Visibility=i==4||i==2?Visibility.Visible:Visibility.Collapsed;
        IconCaption(Btn("ResetValues"),"arrow-counter-clockwise",i==4?"重置学习参数":"重置联想参数");
        if(i==6){Info("与个人学习记录分开保存。修改后请点「保存并应用」。");EnsurePacks();return;}
        Info(i==3?"快捷短语由当前 Windows 账户加密保存，按「保存并应用」生效。":i==1?"新增或修改的词条在保存后生效。":i==2?"先在「模型连接」配置服务。继续输入会取消等待。":i==5?
            connections==null?"模型配置暂时不可读，原文件已保留。":Current().Mismatch()??(Combo("Provider").SelectedIndex==2?"使用 DeepSeek 开放平台密钥。请先测试连接，再保存并应用。":"各项 AI 功能均可独立关闭。"):
            "设置会在当前拼音输入结束后生效。");
    }
    void ShowHotkey(){
        Btn("Hotkey").Content=((hot&256)!=0?"Ctrl+":"")+((hot&512)!=0?"Shift+":"")+((hot&1024)!=0?"Alt+":"")+KeyInterop.KeyFromVirtualKey(hot&255);
    }
    void Capture(object o,KeyEventArgs e){
        if(!record)return;
        e.Handled=true;
        Key k=e.Key==Key.System?e.SystemKey:e.Key;
        if(k==Key.Escape){record=false;ShowHotkey();return;}
        int vk=KeyInterop.VirtualKeyFromKey(k);
        if(vk<48||vk>123||vk==91||vk==92)return;
        var m=Keyboard.Modifiers;
        if((m&(ModifierKeys.Control|ModifierKeys.Alt))==0||(m&ModifierKeys.Windows)!=0){Info("组合键应包含 Ctrl 或 Alt，不使用 Win。");return;}
        otherEdited=true;hot=vk|((m&ModifierKeys.Control)!=0?256:0)|((m&ModifierKeys.Shift)!=0?512:0)|((m&ModifierKeys.Alt)!=0?1024:0);
        record=false;ShowHotkey();
    }
    void ReadPhrases(bool manual){
        string path=Store.FileName(manual?"personal.tsv":"learned.tsv");
        if(!File.Exists(path))return;
        foreach(var s in File.ReadLines(path).Take(6000)){
            var p=Phrase.Parse(s,manual,Numbers["LearnRepeat"].Value,Numbers["LearnMinutes"].Value);
            if(p==null||p.Rank==-3)continue;
            if(p.Rank==-2){rows.Remove(p.Id);removed.Add(p.Id);continue;}
            if(rows.TryGetValue(p.Id,out var old))p.Count=old.Count;
            rows[p.Id]=p;
        }
    }
    void Refresh(){
        string s=TextBox("Search").Text.Trim().ToLowerInvariant();
        List.ItemsSource=rows.Values.Where(p=>p.Word.ToLowerInvariant().Contains(s)||p.Code.Contains(s)||p.Id.Contains(s)).OrderByDescending(p=>p.Rank).ThenByDescending(p=>p.Count).ThenBy(p=>p.Word).ToArray();
    }
    void Rank(int rank){
        var p=List.SelectedItem as Phrase;if(p==null){Info("请先选中一个词条。");return;}
        if(rank==-2){rows.Remove(p.Id);removed.Add(p.Id);}
        else{p.Rank=rank;p.Manual=true;}
        dirty=true;Refresh();Info("修改待保存。");
    }
    void ClearDictionary(){
        if(!ConfirmClear())return;
        try{
            dictionaryRevision=Store.ClearDictionary(dictionaryRevision);
            rows.Clear();removed.Clear();dirty=false;
            TextBox("Search").Clear();TextBox("Word").Clear();TextBox("Code").Clear();
            List.SelectedItem=null;Refresh();Store.Reload();
            Info("个人词库已清空。后续仍按词库学习设置记录。");
        }catch(ArgumentException ex){Info(ex.Message);}
        catch{Info("清空未完成，请关闭其他词库编辑窗口并重试。");}
    }
    void Import(){
        var d=new OpenFileDialog{Filter="词条文件|*.tsv;*.txt"};
        if(d.ShowDialog(Page)!=true)return;
        try{
            if(new FileInfo(d.FileName).Length>2*1024*1024){Info("文件不能超过 2 MiB。");return;}
            var input=File.ReadAllLines(d.FileName,Store.Utf8).Select(l=>Phrase.Parse(l,true)).Where(p=>p!=null&&p.Rank>=-1).ToList();
            if(input.Count>5000){Info("单次导入上限为 5000 条。");return;}
            foreach(var p in input){rows[p.Id]=p;removed.Remove(p.Id);}
            dirty=true;Refresh();Info("已读取 "+input.Count+" 条，保存后生效。");
        }catch{Info("读取失败，请确认文件为 UTF-8 格式。");}
    }
    void Export(){
        var d=new SaveFileDialog{Filter="词条文件|*.tsv",FileName="流光个人词库.tsv"};
        if(d.ShowDialog(Page)!=true)return;
        try{File.WriteAllLines(d.FileName,rows.Values.Select(p=>p.Line),Store.Utf8);Info("已导出 "+rows.Count+" 条。");}catch{Info("导出失败，请检查保存位置。");}
    }
    void Save(){
        try{
            ValidateNumbers();
            var quick=ValidateQuick();
            if((quick!=null||library?.Changed==true)&&!dirty&&!otherEdited){
                Directory.CreateDirectory(Store.Root);
                library?.Save();
                if(quick!=null)Store.Replace(QuickStore.Path,quick);
                Store.Reload();Page.Close();return;
            }
            var p=Current();
            if(Get<CheckBox>("Correct").IsChecked==true&&new[]{256|'C',256|'V',256|'X',256|'Z',256|'A',1024|115}.Contains(hot)){Info("请避开系统编辑快捷键。");return;}
            if(connections!=null&&Ai.Switches.Skip(1).Any(k=>Get<CheckBox>(k).IsChecked==true)){
                try{p.Endpoint();}catch(ArgumentException){Show(5);throw;}
            }
            if(connections!=null&&(connections.Edited||p.Url!=connections.Active.Url||p.Key!=connections.Active.Key||
                p.Model!=connections.Active.Model||p.ProviderIndex!=connections.Active.ProviderIndex)){
                if(p.Key.Length>0&&Profile.BaseAddress(p.Url)==null){Show(5);Info("请先填写有效的接口地址，再保存密钥。");return;}
                connections.Remember(p);
                if(connections.ClearsKey&&!ConfirmClearKey()){Show(5);Info("已取消保存。可点「取消」退出，保留原密钥。");return;}
            }
            var personal=rows.Values.Where(x=>x.Manual).Select(x=>x.Line).Concat(removed.Select(x=>x+"\t-2")).ToArray();
            if(personal.Length>5000){Info("自定义规则上限为 5000 条，请减少词条。");return;}
            foreach(var v in new[]{"Scheme","Region"})cfg[v]=Combo(v).SelectedIndex.ToString();
            cfg["JapaneseForm"]=Combo("JapaneseForm").SelectedIndex==1?"3":"0";
            foreach(var k in flags)cfg[k]=Get<CheckBox>(k).IsChecked==true?"1":"0";
            cfg["FuzzyMask"]=FuzzyMask().ToString();
            foreach(var opt in Numbers)cfg[opt.Key]=opt.Value.Value.ToString();
            foreach(var obsolete in new[]{"RegularDays","RegularVotes","RegularKeep","HabitDays","HabitVotes","HabitKeep"})
                cfg.Remove(obsolete);
            cfg["TimingRev"]="2";
            cfg["CorrectionKey"]=hot.ToString();
            cfg["Blocked"]=string.Join(";",TextBox("Blocked").Text.Split(';','；',',','，').Select(s=>s.Trim()).Where(s=>s!=""));
            Directory.CreateDirectory(Store.Root);
            library?.Save();
            if(dirty)Store.SaveDictionary(dictionaryRevision,Store.Utf8.GetBytes(string.Join("\r\n",personal)+"\r\n"));
            connections?.Commit();
            if(quick!=null)Store.Replace(QuickStore.Path,quick);
            Store.Write(cfg);Store.Reload();Page.Close();
        }catch(ArgumentException ex){Info(ex.Message);}
        catch{Info("保存失败，请检查词库文件和账户权限。");}
    }
}
}
