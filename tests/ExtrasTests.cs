using System.Linq;
using FluentExtras;
using System;
using System.Diagnostics;
using System.Threading;
using System.IO;
using System.Text;
using System.Net;
using System.Net.Sockets;
using System.Threading.Tasks;
using System.Collections.Generic;
using System.Web.Script.Serialization;
using System.Windows.Controls;
using System.Windows;
class ExtrasTests {
    static void Check(bool x,string label){if(!x)throw new Exception(label);}
    static async Task Serve(TcpListener server){
        string[] replies={"cute|可愛い|かわいい|可爱|JP2|かわいい|かわいい|adorable|讨人喜欢|lovely|可爱动人","测试解释","出发|见|开始","智能|课程|研究|课程|应用","智能|课程|研究|课程|应用","错误建议|荒野精灵|荒野精灵","mine (mountain peak)|峰|みね|山顶","溪畔|川辺|かわべ|水边","溪畔|川辺|かわべ|水边|riverside|河边|riverbank|河岸","sunrise|||日出","修改后的文本","Hello|こんにちは"};
        for(int i=0;i<replies.Length;i++){
            using(var socket=await server.AcceptTcpClientAsync().ConfigureAwait(false))
            using(var s=socket.GetStream()){
                string headers="";int c;
                while(!headers.EndsWith("\r\n\r\n")&&(c=s.ReadByte())>=0&&headers.Length<12000)headers+=(char)c;
                Check(headers.StartsWith(i<replies.Length-1?"POST /v1/chat/completions ":"POST /v1beta/models/mock:generateContent "),"provider route");
                Check(headers.ToLowerInvariant().Contains(i<replies.Length-1?"authorization: bearer test-ticket":"x-goog-api-key: test-ticket"),"provider key");
                if(headers.ToLowerInvariant().Contains("expect: 100-continue")){
                    var interim=Encoding.ASCII.GetBytes("HTTP/1.1 100 Continue\r\n\r\n");s.Write(interim,0,interim.Length);
                }
                int len=int.Parse(System.Text.RegularExpressions.Regex.Match(headers,"(?i)content-length: (\\d+)").Groups[1].Value);
                byte[] body=new byte[len];int read=0;
                while(read<len){int n=s.Read(body,read,len-read);if(n<=0)throw new Exception("request EOF");read+=n;}
                var request=Encoding.UTF8.GetString(body);
                Check(!request.Contains("test-ticket")&&request.Contains(i<replies.Length-1?"messages":"contents"),"payload");
                if(i==0)Check(request.Contains("bare adjective")&&request.Contains("Prefer common kanji"),"short labels and native script");
                if(i==3||i==4){
                    var json=new JavaScriptSerializer().DeserializeObject(request);
                    var msgs=(object[])((Dictionary<string,object>)json)["messages"];
                    var user=(string)((Dictionary<string,object>)msgs[1])["content"];
                    Check(user.Contains("前文：今天学习人工"),"recent input context");
                    Check(user.Contains("相关词库候选：智能")==(i==4),"explicit hint opt-in");
                    Check(!user.Contains("研究")&&!user.Contains("培训"),"unrelated dictionary words never sent");
                }
                if(i==5){
                    Check(request.Contains("拼音：hyjl")&&request.Contains("前文：这款游戏")&&request.Contains("相关候选："),"word context and candidates");
                    Check(!request.Contains("deepseek_web_search"),"no tools on arbitrary gateways");
                }
                if(i==6)Check(request.Contains("候选：峰")&&request.Contains("romaji"),"single-character translation");
                if(i==7||i==8)Check(request.Contains("候选：溪畔"),"retry after incomplete EN");
                string text=replies[i];
                object result=i<replies.Length-1?(object)new {choices=new[]{new {message=new{content=text}}}}:new{candidates=new[]{new {content=new {parts=new[]{new {text}}}}}};
                var data=Encoding.UTF8.GetBytes(new JavaScriptSerializer().Serialize(result));
                var head=Encoding.ASCII.GetBytes("HTTP/1.1 200 OK\r\nContent-Type: application/json; charset=utf-8\r\nContent-Length: "+data.Length+"\r\nConnection: close\r\n\r\n");
                s.Write(head,0,head.Length);s.Write(data,0,data.Length);
            }
        }
    }
    [System.Runtime.InteropServices.DllImport("user32.dll")]static extern IntPtr GetForegroundWindow();
    [System.Runtime.InteropServices.DllImport("user32.dll")]static extern IntPtr SendMessageW(IntPtr h,int msg,IntPtr w,IntPtr l);
    static void VerifyIcon(Window page){
        Check(page.Icon!=null,"managed icon");
        var handle=new System.Windows.Interop.WindowInteropHelper(page).EnsureHandle();
        Check(SendMessageW(handle,0x7f,IntPtr.Zero,IntPtr.Zero)!=IntPtr.Zero&&
              SendMessageW(handle,0x7f,new IntPtr(1),IntPtr.Zero)!=IntPtr.Zero,"small and large native icons");
    }
    static int CheckFeedback(bool cancel){
        var clock=Stopwatch.StartNew();
        long selected=-1,visible=-1,finished=-1;
        bool passive=false,done=false;
        using(var stop=new CancellationTokenSource()){
            var request=Correction.Check(()=>{Thread.Sleep(25);selected=clock.ElapsedMilliseconds;return "测试";},
                s=>false,async(s,ct)=>{await Task.Delay(1000,ct).ConfigureAwait(false);finished=clock.ElapsedMilliseconds;return s;},stop.Token);
            EventManager.RegisterClassHandler(typeof(Window),FrameworkElement.LoadedEvent,new RoutedEventHandler((s,e)=>{
                var page=(Window)s;
                if(page.FindName("Stop")==null)return;
                VerifyIcon(page);
                var hwnd=new System.Windows.Interop.WindowInteropHelper(page).Handle;
                visible=clock.ElapsedMilliseconds;
                passive=!page.ShowActivated&&!page.ShowInTaskbar&&GetForegroundWindow()!=hwnd;
                if(cancel)page.Dispatcher.BeginInvoke(new Action(()=>((Button)page.FindName("Stop")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent))));
                else page.Closed+=(o,a)=>done=((InkText)page.FindName("StatusText")).Text=="未发现需要修改的内容";
            }));
            int result=new Correction(IntPtr.Zero).Present(request,stop);
            Console.WriteLine("STATUS_TEST cancel={0} selection_ms={1} shown_ms={2} mock_reply_ms={3} exit_ms={4} passive={5} done={6}",
                cancel,selected,visible,finished,clock.ElapsedMilliseconds,passive,done);
            Check(result==0&&passive&&visible>=0,"status stayed nonactivating");
            if(cancel)Check(stop.IsCancellationRequested&&finished<0,"cancel in flight");
            else Check(done&&clock.ElapsedMilliseconds>=finished+1900,"success closes automatically");
        }
        return 0;
    }
    static int ConnectionTests(){
        Directory.CreateDirectory(Store.Root);
        var app=new Application();
        var path=Store.FileName("provider.dat");
        Check(!File.Exists(path),"fresh isolated directory required");
        byte[] FileState()=>File.ReadAllBytes(path);
        var legacy=new{Gemini=false,Url=Profile.DeepSeekUrl,Model="deepseek-flash",Key="fake-one"};
        var old=System.Security.Cryptography.ProtectedData.Protect(
            Store.Utf8.GetBytes(new JavaScriptSerializer().Serialize(legacy)),null,
            System.Security.Cryptography.DataProtectionScope.CurrentUser);
        File.WriteAllBytes(path,old);
        Settings ui=null;
        void Open(){ui=new Settings(5);}
        T Get<T>(string name) where T:class=>(T)ui.Page.FindName(name);
        void Click(string name)=>Get<Button>(name).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        void Select(int i)=>Get<ComboBox>("Provider").SelectedIndex=i;
        void Verify(int p,string url,string model,string key,string name){
            Check(Get<ComboBox>("Provider").SelectedIndex==p&&Get<TextBox>("Url").Text==url&&
                Get<TextBox>("Model").Text==model&&Get<PasswordBox>("Secret").Password==key,name);
        }
        Open();Verify(2,legacy.Url,legacy.Model,legacy.Key,"load old schema");
        Click("Nav0");Get<CheckBox>("Fuzzy").IsChecked=true;Click("Save");
        Check(old.SequenceEqual(FileState()),"unrelated save changed protected file");
        // Exercise migration from the former single switch, and keep the
        // user's selection when the master switch is temporarily disabled.
        var oldFlags=Store.Read();oldFlags["Fuzzy"]="1";
        foreach(var option in new[]{"FuzzyMask","InlineEnglish","InlineEmoji"})oldFlags.Remove(option);
        Store.Write(oldFlags);Open();Click("Nav0");
        Check(Get<StackPanel>("FuzzyGroups").Visibility==Visibility.Visible&&Get<CheckBox>("FuzzyZ").IsChecked==true&&
            Get<CheckBox>("FuzzyF").IsChecked==false&&Get<CheckBox>("InlineEnglish").IsChecked==true&&
            Get<CheckBox>("InlineEmoji").IsChecked==true,"legacy fuzzy and inline defaults");
        Get<CheckBox>("FuzzyN").IsChecked=false;Get<CheckBox>("FuzzyF").IsChecked=true;
        Get<CheckBox>("Fuzzy").IsChecked=false;Get<CheckBox>("InlineEnglish").IsChecked=false;
        Check(Get<StackPanel>("FuzzyGroups").Visibility==Visibility.Collapsed,"master collapse");
        Click("Save");Open();
        Check(!Store.Read().Yes("Fuzzy")&&Store.Read().Get("FuzzyMask")=="247"&&
            Get<CheckBox>("FuzzyN").IsChecked==false&&Get<CheckBox>("FuzzyF").IsChecked==true&&
            Get<CheckBox>("InlineEnglish").IsChecked==false&&Get<CheckBox>("InlineEmoji").IsChecked==true,"persist independent selections");
        Get<CheckBox>("Fuzzy").IsChecked=true;Click("ClearFuzzy");
        Check(Get<CheckBox>("FuzzyZ").IsChecked==false&&Get<CheckBox>("FuzzyF").IsChecked==false,"clear fuzzy only");
        Click("ResetFuzzy");Get<CheckBox>("InlineEmoji").IsChecked=false;Click("Save");
        Check(Store.Read().Get("FuzzyMask")=="127"&&!Store.Read().Yes("InlineEmoji")&&
            !Store.Read().Yes("InlineEnglish")&&old.SequenceEqual(FileState()),"fuzzy reset and profile isolation");
        Console.WriteLine("FUZZY_SETTINGS_OK legacy, master, retained mask, reset, independent English and emoji");
        Open();Get<TextBox>("Model").Text="model-b";Select(0);
        Check(Get<PasswordBox>("Secret").Password.Length==0,"unfamiliar service");
        Select(2);Verify(2,legacy.Url,"model-b",legacy.Key,"switch back in editor");
        Select(1);var gem=Get<TextBox>("Url").Text;
        Get<TextBox>("Model").Text="model-g";Get<PasswordBox>("Secret").Password="fake-two";
        Select(0);
        var a="https://api.example.invalid/v1";var b="https://api.example.invalid/v2";
        var address=Get<TextBox>("Url");var key=Get<PasswordBox>("Secret");var model=Get<TextBox>("Model");
        address.Text=a;model.Text="model-a";key.Password="fake-three";address.Text+="/";
        Check(key.Password=="fake-three","slash");
        address.Text=a+"/chat/completions";Check(key.Password=="fake-three","same OpenAI target");
        address.Text=b;Check(key.Password==""&&
            Get<Button>("Addresses").Visibility==Visibility.Visible,"changed path isolated and restorable");
        model.Text="model-v2";key.Password="fake-four";
        foreach(var other in new[]{"https://api.example.invalid:444/v2","https://other.example.invalid/v2",
            "https://api.example.invalid/V2","http://api.example.invalid/v2",b+"?x=1",b+"#suffix","https://a@api.example.invalid/v2"}){
            address.Text=other;Check(key.Password=="","untrusted endpoint");
        }
        address.Text=a;Verify(0,a,"model-a","fake-three","typed original URL restored");
        Click("Save");
        var active=Store.ReadProfile();
        Check(active.Key=="fake-three"&&active.Url==a&&active.Model=="model-a","worker loads only active connection");
        var snapshot=FileState();var bytes=Store.Utf8.GetString(snapshot);
        Check(!bytes.Contains("fake-")&&!bytes.Contains("model-")&&!bytes.Contains("example.invalid"),"profile encryption");
        Open();Verify(0,a,"model-a","fake-three","restart");
        Select(1);Verify(1,gem,"model-g","fake-two","Gemini stored");
        Get<TextBox>("Url").Text=a;Check(Get<PasswordBox>("Secret").Password=="","different provider, same URL");
        Get<TextBox>("Url").Text=gem;Verify(1,gem,"model-g","fake-two","Gemini address restored");
        Select(2);Verify(2,legacy.Url,"model-b",legacy.Key,"DeepSeek stored");
        Select(0);Verify(0,a,"model-a","fake-three","compatible service stored");
        Get<TextBox>("Url").Text=b;Verify(0,b,"model-v2","fake-four","second saved endpoint");
        Get<PasswordBox>("Secret").Password="not-saved";Click("Close");
        Check(snapshot.SequenceEqual(FileState()),"cancel left disk unchanged");
        Open();Get<TextBox>("Url").Text=b;Verify(0,b,"model-v2","fake-four","cancelled change not applied");
        Get<PasswordBox>("Secret").Clear();ui.ConfirmClearKey=()=>false;Click("Save");
        Check(snapshot.SequenceEqual(FileState()),"declined removal preserved disk");
        ui.ConfirmClearKey=()=>true;Click("Save");
        Open();Verify(0,b,"model-v2","","intentional removal persisted");
        Get<TextBox>("Url").Text=a;Verify(0,a,"model-a","fake-three","removal isolated");
        Click("Save");
        // An old window must not replace a newer edit, even if both were valid.
        Open();Get<TextBox>("Model").Text="stale";
        var latest=Store.ReadProfile();latest.Model="newer";Store.WriteProfile(latest);
        var updated=FileState();Click("Save");
        Check(updated.SequenceEqual(FileState()),"reject stale save");Click("Close");
        File.WriteAllBytes(path,new byte[]{0,1,2,3});
        Open();Check(!Get<Border>("Credentials").IsEnabled,"damaged profile protected");
        Click("Nav0");Click("Save");Check(FileState().SequenceEqual(new byte[]{0,1,2,3}),"preserve unreadable profile");
        Console.WriteLine("CONNECTIONS_OK legacy, switch, restart, model, isolation, alias, encryption, cancel, explicit clear, stale and unreadable");
        return 0;
    }
    [STAThread]static int Main(string[] args){
        if(Environment.GetEnvironmentVariable("FLUENT_LITE_ISOLATED_TEST")!="1")return 8;
        if(args.Length==1&&args[0]=="--connections")return ConnectionTests();
        if(args.Length==1&&args[0].StartsWith("--feedback"))return CheckFeedback(args[0]=="--feedback-cancel");
        var server=new TcpListener(IPAddress.Loopback,0);
        try{
            Directory.CreateDirectory(Store.Root);
            var flags=new Dictionary<string,string>{{"Translate","1"},{"Explain","1"},{"Predict","1"},{"ShareSuggestions","1"},{"Correct","1"},{"Blocked","private.exe"},{"ComposeWords","1"},{"ComposeHints","1"}};
            Store.Write(flags);
            Check(Ai.Sensitive("手机号 "+new string('8',11),"test.exe",flags)&&Ai.Sensitive("测试","private.exe",flags)
                 &&Ai.Sensitive("sk-testToken","test.exe",flags)&&Ai.Sensitive("hello","keepassxc.exe",flags)&&!Ai.Sensitive("你好","test.exe",flags),"sensitive");
            var profile=new Profile{Model="mock",Key="test-ticket",Url="http://example.invalid/v1"};
            bool reject=false;try{profile.Endpoint();}catch(ArgumentException){reject=true;}Check(reject,"cleartext URL");
            var wrong=new Profile{Model="deepseek",Key="not-a-real-key"};
            reject=false;try{Ai.Build(wrong,1,"你好");}catch(ArgumentException){reject=true;}
            Check(reject&&wrong.Mismatch()!=null,"prevent DeepSeek key routing to OpenAI");
            wrong.Url="https://platform.deepseek.com/api_keys";
            reject=false;try{wrong.Endpoint();}catch(ArgumentException){reject=true;}Check(reject,"block API key management URL");
            wrong.Url=Profile.DeepSeekUrl;
            Check(wrong.Mismatch()!=null,"generic DeepSeek model name");
            wrong.Model=Profile.DeepSeekModel;
            using(var msg=Ai.Build(wrong,1,"你好")){
                Check(msg.RequestUri.AbsoluteUri=="https://api.deepseek.com/chat/completions"&&msg.Headers.Authorization.Scheme=="Bearer","DeepSeek URI and authentication");
                string body=msg.Content.ReadAsStringAsync().GetAwaiter().GetResult();
                Check(body.Contains("deepseek-flash")&&body.Contains("disabled")&&!body.Contains(wrong.Key),"DeepSeek payload");
            }
            using(var msg=Ai.Build(wrong,1,"我知道了")){
                var payload=msg.Content.ReadAsStringAsync().GetAwaiter().GetResult();
                Check(payload.Contains("JP2")&&payload.Contains("Prefer common kanji"),"one request for both Japanese spellings");
            }
            Check(PinyinWords.Matches("hyjl","黑夜君临")&&PinyinWords.Matches("heiyejl","黑夜君临")&&
                PinyinWords.Matches("hei'ye'jun'lin","黑夜君临")&&!PinyinWords.Matches("heiyejunlin","黑夜")&&
                !PinyinWords.Matches("hyjl","热门新游")&&!PinyinWords.Matches("nihao","你"),"validate entire spelling");
            Check(PinyinWords.Input("a'b'c","",false)==null&&PinyinWords.Input("mi'ma","",true)==null&&
                PinyinWords.Input("password","",false)==null&&PinyinWords.Input("hyjl","非汉字123",true)==null,
                "reject short or sensitive preedits");
            string ParseTranslation(string raw)=>Ai.Parse(false,new JavaScriptSerializer().Serialize(
                new{choices=new[]{new{message=new{content=raw}}}}),1);
            Check(ParseTranslation("mine (mountain peak)|峰|みね|山顶")=="mountain peak|峰|みね|山顶","recover English gloss");
            Check(ParseTranslation("miné|峰|みね|读音|peak|山峰|summit|顶峰")=="peak|峰|みね|山峰|summit|顶峰","accented reading is not English");
            Check(ParseTranslation("sora|空|そら|天空")=="|空|そら|","single kanji romanization");
            Check(ParseTranslation("mine|私の|わたしの|我的")=="mine|私の|わたしの|我的","English homograph");
            Check(ParseTranslation("sushi|寿司|すし|寿司")=="sushi|寿司|すし|寿司","loanword");
            Check(ParseTranslation("天空|空|そら|错误|JP2|そら|そら|sky|天空|雲|云")=="sky|空|そら|天空|JP2|そら|そら","rescue alternative and preserve paired spelling");
            Check(ParseTranslation("空（sky）|空|そら|天空")=="sky|空|そら|天空","bilingual parenthesis");
            Check(ParseTranslation("日出|日の出|ひので|释义")=="|日の出|ひので|","keep Japanese only");
            Check(ParseTranslation("sunrise|||日出")=="sunrise|||日出","keep English only");
            bool invalid=false;
            try{ParseTranslation("日出|||日出");}catch(FormatException){invalid=true;}
            Check(invalid,"reject unusable translation");
            Console.WriteLine("TRANSLATION_FILTER_OK romaji, echoed Chinese, real homographs, alternative and partial rescue");
            var localOnly=PinyinWords.Input("hyjl","游戏|研发|词典|第三|第四",false);
            var shared=PinyinWords.Input("hyjl","游戏|研发|词典|第三|第四",true);
            Check(!localOnly.Contains("研发")&&localOnly.Contains("游戏")&&shared.Contains("第三")&&!shared.Contains("第四"),
                "only share explicitly allowed local candidates");
            Check(PinyinWords.Filter("hyjl","黑夜君临|微博热搜|黑夜君临|http://example.org")=="黑夜君临","dedup validated terms");
            using(var request=Ai.Build(wrong,5,"拼音：hyjl",true)){
                var json=request.Content.ReadAsStringAsync().Result;
                Check(json.Contains("deepseek_web_search")&&!json.Contains("tool_choice")&&json.Contains("disabled"),"DeepSeek server tool");
            }
            using(var request=Ai.Build(wrong,5,"拼音：hyjl")){
                Check(!request.Content.ReadAsStringAsync().Result.Contains("deepseek_web_search"),"search requires opt-in");
            }
            var result=new JavaScriptSerializer().Serialize(new{choices=new[]{new{message=new{content="黑夜君临",
                server_tool_calls=new[]{new{calls=new[]{new{type="deepseek_web_search",status="completed"}}}}}}}});
            Check(Ai.Parse(false,result,5,true,"hyjl")=="W|黑夜君临"&&Ai.Parse(false,result.Replace("completed","failed"),5,true,"hyjl")=="A|黑夜君临"&&
                Ai.Parse(false,result,5,false,"hyjl")=="A|黑夜君临","label only confirmed searches");
            string Sourced(string term,params object[] sources)=>new JavaScriptSerializer().Serialize(
                new{choices=new[]{new{message=new{content=term,server_tool_calls=new[]{new{calls=new[]{
                     new{type="deepseek_web_search",kind="search",status="completed",sources}}}}}}}});
            var titleSource=new{url="https://a.example.test/launch",title="《荒野精灵》正式发布"};
            var mention=new{url="https://b.example.test/game",title="游戏推荐",snippet="新游荒野精灵"};
            var second=new{url="https://c.example.test/review",title="新品评测",snippet="荒野精灵实测"};
            var claim=Sourced("荒野精灵",titleSource);
            Check(Ai.Parse(false,claim,5,true,"hyjl")=="V|荒野精灵","exact title and spelling");
            Check(Ai.Parse(false,claim,5,false,"hyjl")=="A|荒野精灵","search disabled");
            Check(!Ai.Parse(false,claim,5,true,"heiyejunlin").Contains("荒野精灵"),"reject wrong spelling even with title");
            Check(Ai.Parse(false,Sourced("荒野精灵",mention,mention),5,true,"hyjl")=="W|荒野精灵","one source cannot corroborate itself");
            Check(Ai.Parse(false,Sourced("荒野精灵",mention,second),5,true,"hyjl")=="V|荒野精灵","two hosts corroborate");
            Check(Ai.Parse(false,claim.Replace("completed","failed"),5,true,"hyjl")=="A|荒野精灵","failed search cannot promote");
            Check(Ai.Parse(false,claim.Replace("deepseek_web_search","deepseek_read_url"),5,true,"hyjl")=="A|荒野精灵",
                "reading an arbitrary link cannot count as search");
            Check(Ai.Parse(false,claim.Replace("https://a.example.test/launch","file:///example"),5,true,"hyjl")=="W|荒野精灵","bad source cannot promote");
            Check(Ai.Parse(false,Sourced("工作",new{url="https://a.example.test/page",title="工作"}),5,true,"gongzuo")=="W|工作",
                "short common terms need more support");
            Console.WriteLine("CLOUD_EVIDENCE_OK title, two sources, duplicate, opt-out, short term, invalid URL and spelling");
            using(var noWeb=Ai.Build(wrong,3,"热词",true))
                Check(!noWeb.Content.ReadAsStringAsync().Result.Contains("deepseek_web_search"),"web is reserved for preedit");
            var gateway=new Profile{Model=Profile.DeepSeekModel,Url="https://example.invalid/v1",Key="dummy"};
            using(var noWeb=Ai.Build(gateway,5,"拼音：hyjl",true))
                Check(!noWeb.Content.ReadAsStringAsync().Result.Contains("deepseek_web_search"),"no search on other endpoints");
            Console.WriteLine("WORD_SEARCH_OK opt-in, tool, provider isolation, actual search flag, phonetic filtering");
            Check(Ai.Error(401).Contains("密钥"),"actionable HTTP 401");
            wrong.Url="https://example.invalid/v1";
            using(var msg=Ai.Build(wrong,1,"你好"))Check(!msg.Content.ReadAsStringAsync().GetAwaiter().GetResult().Contains("thinking"),"generic endpoint unchanged");
            server.Start();string url="http://127.0.0.1:"+((IPEndPoint)server.LocalEndpoint).Port;
            profile.Url=url+"/v1";Store.WriteProfile(profile);
            Check(Store.ReadProfile().Key==profile.Key&&!Encoding.UTF8.GetString(File.ReadAllBytes(Store.FileName("provider.dat"))).Contains(profile.Key),"user protection");
            var running=Serve(server);
            var info=new ProcessStartInfo(args[0],"\""+args[1]+"\" \""+Store.Root+"\" ai"){
                UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=Environment.CurrentDirectory,RedirectStandardOutput=true,StandardOutputEncoding=Encoding.UTF8};
            using(var test=Process.Start(info)){
                if(!test.WaitForExit(22000))throw new Exception("worker timeout");
                Console.Write(test.StandardOutput.ReadToEnd());
                if(test.ExitCode!=0){if(running.IsFaulted)throw running.Exception;throw new Exception("worker integration failed");}
            }
            Check(Ai.Ask(profile,4,"待修改文本",CancellationToken.None).GetAwaiter().GetResult()=="修改后的文本","correction");
            profile.Gemini=true;profile.Url=url+"/v1beta";
            Check(Ai.Ask(profile,1,"你好",CancellationToken.None).GetAwaiter().GetResult()=="Hello|こんにちは","Gemini");
            running.GetAwaiter().GetResult();
            var app=new Application();
            Check(Correction.Diff("一二三","一二四",true).Marks.Length>0,"diff");
            foreach(var legacy in new[]{"1","2"}){
                flags["JapaneseForm"]=legacy;Store.Write(flags);
                var old=new Settings(0);
                Check(((ComboBox)old.Page.FindName("JapaneseForm")).SelectedIndex==0,"legacy kana follows mixed mode");
                old.Page.Close();
            }
            flags.Remove("JapaneseForm");Store.Write(flags);
            var preview=Correction.Preview("明天的回议提钱十分钟。","明天的会议提前十分钟。");
            Check(((InkText)preview.FindName("Summary")).Text=="2 处修改","independent changes");
            Check(((Button)preview.FindName("Replace")).IsEnabled,"single-line replace");
            VerifyIcon(preview);
            var probeText=new InkText{Text="未发现需要修改的内容",FontSize=14};
            var free=new Size(340,80);
            probeText.Measure(free);probeText.Arrange(new Rect(probeText.DesiredSize));
            Check(InkText.RasterCount>0&&InkText.FallbackCount==0&&probeText.ActualWidth>90,"native masks in WPF");
            var rasterCount=InkText.RasterCount;
            probeText.InvalidateMeasure();probeText.Measure(free);
            Check(InkText.RasterCount==rasterCount,"unchanged label reuses glyphs");
            Console.WriteLine("SHARED_WPF_OK native text cache and DPI");
            var latin=Correction.Preview("测试closeai文字","测试CloseAI文字");
            Check(((InkText)latin.FindName("Summary")).Text=="1 处修改","Latin word kept intact");
            var noSelection=Correction.Check(()=>null,s=>false,(s,ct)=>throw new Exception("unexpected request"),CancellationToken.None).GetAwaiter().GetResult();
            var blockedSelection=Correction.Check(()=>"测试",s=>true,(s,ct)=>throw new Exception("unexpected request"),CancellationToken.None).GetAwaiter().GetResult();
            Check(noSelection.Code==2&&blockedSelection.Code==3,"guard before network");
            var punctuation=Correction.Preview("你好","你好。");
            Check(((InkText)punctuation.FindName("Summary")).Text.Contains("。"),"punctuation label");
            var multi=Correction.Preview("旧文字",new string('文',1000)+"\n第二行");
            Check(!((Button)multi.FindName("Replace")).IsEnabled&&((Button)multi.FindName("Copy")).IsEnabled,"multiline copy safely");
            Check(((ScrollViewer)multi.FindName("Review")).MaxHeight<=500,"scroll bounded");
            foreach(var pair in new[]{new[]{"😀原文你好","😁原文真好。"},new[]{"A😀B","AB"},new[]{"ABC","XABC"},new[]{new string('文',2000),new string('字',3000)}})
                foreach(bool after in new[]{false,true}){
                    var diff=Correction.Diff(pair[0],pair[1],after);
                    Check(diff.Text==pair[after?1:0],"diff preserves text");
                }
            Console.WriteLine("CORRECTION_VIEW_OK punctuation, separate edits, emoji, long text, multiline copy");
            var defaults=new Dictionary<string,string>(flags);
            defaults.Remove("ComposeWords");defaults.Remove("ComposeHints");Store.Write(defaults);
            var initial=new Settings(2);
            foreach(var name in new[]{"ComposeWords","ComposeSearch","ComposeHints"})
                Check(((CheckBox)initial.Page.FindName(name)).IsChecked==false,"cloud dictionary defaults off");
            initial.Page.Close();Store.Write(flags);
            foreach(var obsolete in new[]{"RegularDays","RegularVotes","RegularKeep","HabitDays","HabitVotes","HabitKeep"})
                flags[obsolete]="7";
            Store.Write(flags);
            var panel=new Settings(0);
            var w=panel.Page;VerifyIcon(w);
            Console.WriteLine("BRAND_OK Settings and correction HWND small + large icons");
            long now=DateTimeOffset.UtcNow.ToUnixTimeSeconds();
            Check(Phrase.Parse("视界\tshi jie\t0\t3\t"+now+"\t\t3\t1\t"+now+"\t"+(now+1800)+"\t3\t0",false).State=="临时优先","short-term status");
            Check(Phrase.Parse("视界\tshi jie\t0\t3\t"+(now-3600)+"\t\t3\t1\t"+(now-3600)+"\t"+(now-1800)+"\t3\t0",false).State=="普通","expired status");
            var prior="视界\tshi jie\t0\t6\t"+now+"\t\t3\t2\t"+(now-2*86400)+"\t"+(now-1)+"\t6\t0";
            Check(Phrase.Parse(prior,false).State=="长期偏好","legacy multiple days migrate");
            Check(Phrase.Parse(prior+"\t5\t0",false).State=="长期偏好","stable after temporary expiry");
            Check(Phrase.Parse(prior+"\t0\t0",false).State=="普通","displaced old preference remains inactive");
            var future=prior.Replace("\t"+(now-1)+"\t","\t"+(now+120)+"\t");
            Check(Phrase.Parse(future+"\t0\t1",false).State=="临时优先","short-term score with deadline");
            Check(Phrase.Parse(future+"\t0\t0",false).State=="普通","no active score");
            var display=(ComboBox)w.FindName("JapaneseForm");
            Check(display.SelectedIndex==0&&display.Items.Count==2&&(string)display.Items[0]=="汉字假名混写"&&
                  (string)display.Items[1]=="日语原文","exactly two Japanese writing modes");
            display.SelectedIndex=1;
            var values=panel.Numbers;
            Check(values["PredictPauseMs"].Value==350&&values["PredictMinChars"].Value==4&&values["PredictInterval"].Value==5,"fast defaults");
            ((Button)w.FindName("Nav4")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            values["LearnRepeat"].Bar.Value=6;Check(values["LearnRepeat"].Value==6,"slider");
            ((Button)w.FindName("ResetValues")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Check(values["LearnRepeat"].Value==3,"reset");
            values["LearnRepeat"].Field.Text="5";values["LearnMinutes"].Field.Text="12";
            Check(values.Values.Count(x=>x.Section==4)==2&&w.FindName("RegularDays")==null&&w.FindName("HabitDays")==null,
                 "only consecutive choice and temporary duration controls");
            Check(((InkText)w.FindName("LearnSummary")).Text.Contains("12 分钟")&&
                 ((InkText)w.FindName("LongPreference")).Text.Contains("5 次"),"live explanation");
            values["LearnRepeat"].Field.Text="1";
            Check(((InkText)w.FindName("LongPreference")).Text.Contains("2 次"),"two-date minimum");
            values["LearnRepeat"].Field.Text="5";
            values["PredictPauseMs"].Field.Text="100";values["PredictMinChars"].Field.Text="6";values["PredictInterval"].Field.Text="10";
            ((CheckBox)w.FindName("SkipCloudWhenLocal")).IsChecked=true;
            var provider=(ComboBox)w.FindName("Provider");var field=(PasswordBox)w.FindName("Secret");
            var wordSwitch=(CheckBox)w.FindName("ComposeWords");
            var hotSwitch=(CheckBox)w.FindName("ComposeSearch");
            var hintsSwitch=(CheckBox)w.FindName("ComposeHints");
            Check(wordSwitch.IsChecked==true&&hintsSwitch.IsEnabled&&!hotSwitch.IsEnabled,"generic provider supports local hints only");
            provider.SelectedIndex=2;
            Check(hotSwitch.IsEnabled,"official DeepSeek flash supports AI hot search");
            wordSwitch.IsChecked=false;wordSwitch.RaiseEvent(new RoutedEventArgs(CheckBox.ClickEvent));
            Check(!hotSwitch.IsEnabled&&!hintsSwitch.IsEnabled,"master switch gates both sharing and web searches");
            wordSwitch.IsChecked=true;wordSwitch.RaiseEvent(new RoutedEventArgs(CheckBox.ClickEvent));
            var localSwitch=(CheckBox)w.FindName("Local");
            localSwitch.IsChecked=false;localSwitch.RaiseEvent(new RoutedEventArgs(CheckBox.ClickEvent));
            Check(!((CheckBox)w.FindName("ShareSuggestions")).IsEnabled&&
                  ((InkText)w.FindName("PredictionNote")).Text.Contains("本地联想"),"explain disabled post-commit switches");
            localSwitch.IsChecked=true;localSwitch.RaiseEvent(new RoutedEventArgs(CheckBox.ClickEvent));
            Console.WriteLine("CLOUD_SETTINGS_OK defaults, provider gating, independent local-phrase controls");
            var endpoint=(TextBox)w.FindName("Url");
            Check(endpoint.Text==Profile.DeepSeekUrl&&endpoint.IsReadOnly&&((TextBox)w.FindName("Model")).Text==Profile.DeepSeekModel&&field.Password.Length==0,"preset and key clearing");
            field.Password="fictional";
            provider.SelectedIndex=0;
            Check(!endpoint.IsReadOnly&&field.Password=="test-ticket"&&endpoint.Text==url+"/v1","compatible key restored");
            endpoint.Text=url+"/v1";field.Password="fictional";endpoint.Text+="/";
            Check(field.Password=="fictional","equivalent URL must keep key");
            field.Password="test-ticket";((TextBox)w.FindName("Model")).Text="mock";
            Console.WriteLine("DEEPSEEK_PRESET_OK URL, payload, mismatches, scoped keys, 401");
            var word=(TextBox)w.FindName("Word");var code=(TextBox)w.FindName("Code");
            word.Text="林星澜";code.Text="lin xing lan";
            ((Button)w.FindName("Add")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            var grid=(DataGrid)w.FindName("List");Check(grid.Items.Count>0,"dictionary");
            grid.SelectedItem=grid.Items.Cast<Phrase>().First(x=>x.Word=="林星澜");
            ((Button)w.FindName("Pin")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Check(((Phrase)grid.Items[0]).Rank==1,"pin");
            ((ComboBox)w.FindName("Scheme")).SelectedIndex=1;
            ((CheckBox)w.FindName("Fuzzy")).IsChecked=true;
            ((Button)w.FindName("Save")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Check(File.ReadAllText(Store.FileName("personal.tsv")).Contains("林星澜\tlin xing lan\t1"),"stored word");
            Check(Store.Read().Get("Scheme")=="1"&&Store.Read().Yes("Fuzzy"),"stored options");
            var saved=Store.Read();
            Check(saved.Get("PredictPauseMs")=="100"&&saved.Get("PredictMinChars")=="6"&&saved.Get("PredictInterval")=="10"&&saved.Yes("SkipCloudWhenLocal"),"budget saved");
            var reopened=new Settings(3);
            Check(saved.Get("JapaneseForm")=="3"&&((ComboBox)reopened.Page.FindName("JapaneseForm")).SelectedIndex==1,"Japanese display roundtrip");
            Check(reopened.Numbers["LearnRepeat"].Value==5&&reopened.Numbers["LearnMinutes"].Value==12&&reopened.Numbers["PredictPauseMs"].Value==100,"rules after reopen");
            Check(saved.Get("LearnRepeat")=="5"&&saved.Get("LearnMinutes")=="12"&&
                !saved.Keys.Any(x=>x.StartsWith("Regular")||x.StartsWith("Habit")),"retired expiry settings removed");
            Console.WriteLine("LEARNING_EDITOR_OK 2 controls, legacy & persistent preferences, gradual replacement, no stale deadlines");
            var page=reopened.Page;
            var list=(ListBox)page.FindName("QuickList");
            var alias=(TextBox)page.FindName("QuickCode");
            var quickBody=(TextBox)page.FindName("QuickBody");
            var search=(TextBox)page.FindName("QuickSearch");
            void Click(string n)=>((Button)page.FindName(n)).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            alias.Text="/HF";quickBody.Text="收到，我稍后回复。";
            Click("QuickNew");alias.Text="hf";quickBody.Text="第二个回复";
            Click("QuickNew");alias.Text="dz";quickBody.Text="单元 A\r\n办公室 3";
            Click("QuickNew");alias.Text="remove";quickBody.Text="待删除";Click("QuickDelete");
            Check(list.Items.Count==3,"delete shortcut");
            search.Text="回复";Check(list.Items.Count==2,"search body");search.Text="/dz";Check(list.Items.Count==1,"search alias");
            search.Clear();list.SelectedIndex=1;quickBody.Text="已收到，谢谢你的提醒！";
            Click("Save");
            Check(File.Exists(QuickStore.Path),"save shortcuts from editor");
            var decoded=new QuickStore();decoded.Load();
            Check(decoded.Enabled&&decoded.Rows.Count==3&&decoded.Rows[0].Code=="hf"&&decoded.Rows[1].Body==quickBody.Text,"round trip and edit");
            Check(!Encoding.Unicode.GetString(File.ReadAllBytes(QuickStore.Path)).Contains("稍后回复"),"protected at rest");
            Check(!QuickStore.Valid("1hello")&&!QuickStore.Valid("a b")&&QuickStore.Valid("a1"),"trigger validation");
            decoded.Rows.Add(decoded.Rows[0]);
            bool duplicate=false;try{decoded.Encode(out _);}catch(ArgumentException){duplicate=true;}
            Check(duplicate,"same alias and text rejected");
            var disabled=new QuickStore();disabled.Load();disabled.Enabled=false;
            Store.Replace(QuickStore.Path,disabled.Encode(out _));
            var reload=new QuickStore();reload.Load();
            Check(!reload.Enabled&&reload.Rows.Count==3,"disable without erasing entries");
            reload.Enabled=true;Store.Replace(QuickStore.Path,reload.Encode(out _));
            var dictionaries=new Settings(6);
            File.WriteAllText("游戏名称.tsv","黑夜君临\thei ye jun lin\r\n黑夜君临\thei ye jun lin\r\n非词条\r\n流光幻境\tliu guang huan jing",Store.Utf8);
            File.WriteAllText("专业术语.dict.yaml","---\nname: test\n...\n向量检索\txiang liang jian suo\t3000\n",Store.Utf8);
            File.WriteAllText("临时.txt","临时词 lin shi ci",Store.Utf8);
            var packs=dictionaries.Packs;
            Check(packs.Import("游戏名称.tsv")==2&&packs.Import("专业术语.dict.yaml")==0&&packs.Import("临时.txt")==0,"import several files");
            dictionaries.DrawPacks();
            Check(packs.Items.Count==3&&packs.Items[0].Lines.Count==2&&packs.Items[1].Name=="专业术语","dictionary names and counts");
            var stack=(StackPanel)dictionaries.Page.FindName("PackRows");
            var enabled=(CheckBox)((DockPanel)((Border)stack.Children[1]).Child).Children[1];
            enabled.IsChecked=false;enabled.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Check(!packs.Items[1].Enabled,"independent dictionary toggle");
            packs.Items.RemoveAt(2);packs.Changed=true;
            ((Button)dictionaries.Page.FindName("Save")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            var reopenedPacks=new DictionaryLibrary();reopenedPacks.Load();
            Check(reopenedPacks.Items.Count==2&&reopenedPacks.Items[0].Enabled&&!reopenedPacks.Items[1].Enabled&&File.Exists("临时.txt"),"save enabled/disabled/remove");
            Console.WriteLine("PACK_EDITOR_OK independent import, disabled library, removal preserves source");
            var sensitiveFiles=new[]{Store.FileName("dictionaries.tsv"),QuickStore.Path,Store.FileName("provider.dat"),Store.FileName("features.ini")};
            var snapshots=sensitiveFiles.Select(File.ReadAllBytes).ToArray();
            var manual=Store.FileName("personal.tsv");var learned=Store.FileName("learned.tsv");
            File.WriteAllText(manual,"示例甲\tshi li jia\t1\r\n示例乙\tshi li yi\t-1\r\n",Store.Utf8);
            File.WriteAllText(learned,"学习词\txue xi ci\t0\t6\r\n学习隐藏\txue xi yin cang\t-3\t4\r\n",Store.Utf8);
            var clearPage=new Settings(1);
            var table=(DataGrid)clearPage.Page.FindName("List");
            var filter=(TextBox)clearPage.Page.FindName("Search");
            void Clear()=>((Button)clearPage.Page.FindName("ClearDictionary")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            filter.Text="示例甲";Check(table.Items.Count==1,"filtered view");
            clearPage.ConfirmClear=()=>false;Clear();
            Check(table.Items.Count==1&&new FileInfo(learned).Length>0,"clear cancelled");
            clearPage.ConfirmClear=()=>true;
            using(var busy=new FileStream(learned,FileMode.Open,FileAccess.Read,FileShare.None)){
                Clear();Check(table.Items.Count==1&&new FileInfo(manual).Length>0,"locked file preserves both");
            }
            long before;using(var lease=Store.OpenDictionary())before=Store.Revision(lease);
            Clear();Check(table.Items.Count==0&&filter.Text==""&&new FileInfo(manual).Length==0&&
                new FileInfo(learned).Length==0,"clear all includes filtered, manual and learned");
            bool stale=false;
            try{Store.SaveDictionary(before,Store.Utf8.GetBytes("stale"));}catch(ArgumentException){stale=true;}
            Check(stale&&new FileInfo(manual).Length==0,"reject stale editor");
            var empty=new Settings(1);
            Check(((DataGrid)empty.Page.FindName("List")).Items.Count==0,"empty on reopen");
            for(int i=0;i<snapshots.Length;i++)Check(snapshots[i].SequenceEqual(File.ReadAllBytes(sensitiveFiles[i])),"unrelated preferences preserved");
            Console.WriteLine("DICTIONARY_CLEAR_OK cancelled, locked, filtered, manual, learned, stale editor and unrelated data");
            Console.WriteLine("SHORTCUT_EDITOR_OK add edit delete filter validation and DPAPI");
            Console.WriteLine("OFFLINE_PROVIDER_TEST_OK OpenAI-compatible / Gemini / privacy / cache / DPAPI / correction / settings");
            return 0;
        }catch(Exception ex){Console.Error.WriteLine(ex.ToString());return 1;}
        finally{server.Stop();}
    }
}
