using System;
using System.Diagnostics;
using System.Collections.Generic;
using System.Globalization;
using System.Reflection;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Media;
using System.Text;
using System.Windows.Shapes;
namespace FluentExtras {
internal sealed class Correction {
    [DllImport("user32.dll")]static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")]static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")]static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
    [DllImport("user32.dll")]static extern short GetAsyncKeyState(int key);
    [StructLayout(LayoutKind.Explicit,Size=40)]struct Input {
        [FieldOffset(0)]public uint Type;
        [FieldOffset(10)]public ushort Char;
        [FieldOffset(12)]public uint Flags;
    }
    [DllImport("user32.dll")]static extern uint SendInput(uint n,Input[] data,int size);
    readonly IntPtr target;
    int[] id;
    string original,process;
    internal Correction(IntPtr window){target=window;}
    string Selected(bool first){
        if(target==IntPtr.Zero||GetForegroundWindow()!=target)return null;
        GetWindowThreadProcessId(target,out uint pid);
        var element=AutomationElement.FocusedElement;
        if(element==null||element.Current.ProcessId!=pid||element.Current.IsPassword||
           !element.TryGetCurrentPattern(TextPattern.Pattern,out object raw))return null;
        var ranges=((TextPattern)raw).GetSelection();
        if(ranges.Length!=1)return null;
        var node=element.GetRuntimeId();
        if(first){id=node;process=Process.GetProcessById((int)pid).ProcessName;}
        else if(!node.SequenceEqual(id))return null;
        string value=ranges[0].GetText(2049);
        return GetForegroundWindow()==target?value:null;
    }
    [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h,int attr,ref int value,int size);
    sealed class Change {
        internal string Old,New;
        internal bool Changed=>Old!=New;
    }
    static List<string> Letters(string value){
        var list=new List<string>();var e=StringInfo.GetTextElementEnumerator(value);
        // Keep Latin words intact. A capitalization change should highlight
        // one word, not split it across several independently shaped runs.
        var token=new StringBuilder();
        void Flush(){if(token.Length>0){list.Add(token.ToString());token.Clear();}}
        while(e.MoveNext()){
            string cluster=e.GetTextElement();
            char c=cluster[0];
            if((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9'))token.Append(cluster);
            else{Flush();list.Add(cluster);}
        }
        Flush();
        return list;
    }
    // Match text elements rather than UTF-16 units. Trim matching edges first
    // and cap the alignment table at 512 KiB for long, unrelated selections.
    static List<Change> Changes(string before,string after){
        var left=Letters(before);var right=Letters(after);var result=new List<Change>();
        int start=0,n=left.Count,m=right.Count;
        while(start<n&&start<m&&left[start]==right[start])start++;
        while(n>start&&m>start&&left[n-1]==right[m-1]){n--;m--;}
        string Join(List<string> a,int i,int count)=>string.Concat(a.GetRange(i,count));
        void Add(int i,int end,int j,int limit){
            if(i<end||j<limit)result.Add(new Change{Old=Join(left,i,end-i),New=Join(right,j,limit-j)});
        }
        Add(0,start,0,start);
        int rows=n-start+1,cols=m-start+1;
        if(rows*cols>262144||rows==1||cols==1)Add(start,n,start,m);
        else{
            var table=new ushort[rows*cols];
            int At(int i,int j)=>(i-start)*cols+j-start;
            for(int i=n-1;i>=start;i--)for(int j=m-1;j>=start;j--)
                table[At(i,j)]=left[i]==right[j]?(ushort)(1+table[At(i+1,j+1)]):
                    Math.Max(table[At(i+1,j)],table[At(i,j+1)]);
            int x=start,y=start;
            while(x<n||y<m){
                int i=x,j=y;
                while(x<n&&y<m&&left[x]==right[y]){x++;y++;}
                Add(i,x,j,y);i=x;j=y;
                while((x<n||y<m)&&(x==n||y==m||left[x]!=right[y])){
                    if(x==n||(y<m&&table[At(x,y+1)]>table[At(x+1,y)]))y++;
                    else x++;
                }
                Add(i,x,j,y);
            }
        }
        Add(n,left.Count,m,right.Count);
        return result;
    }
    static InkText Markup(List<Change> changes,bool proposal){
        var text=new InkText{TextWrapping=TextWrapping.Wrap,FontSize=16,LineHeight=26,FontWeight=FontWeights.Normal,
            Foreground=proposal?new SolidColorBrush(Color.FromRgb(28,28,32)):new SolidColorBrush(Color.FromRgb(73,73,79))};
        var value=new StringBuilder();var marks=new List<InkText.Mark>();
        foreach(var change in changes){
            string run=proposal?change.New:change.Old;
            if(change.Changed&&run.Length>0)marks.Add(new InkText.Mark{
                Start=value.Length,Length=run.Length,Color=proposal?0xE1E8EFu:0xEDEEF1u,
                Strike=!proposal&&change.New.Length==0?1:0});
            value.Append(run);
        }
        text.Text=value.ToString();text.Marks=marks.ToArray();
        return text;
    }
    internal static InkText Diff(string before,string after,bool proposal)=>Markup(Changes(before,after),proposal);
    internal static Window Preview(string before,string answer){
        var window=InkText.WindowFrom("Correction.xaml");
        WindowBrand.Apply(window);
        var area=SystemParameters.WorkArea;
        window.Width=Math.Min(window.Width,area.Width);
        ((ScrollViewer)window.FindName("Review")).MaxHeight=Math.Max(90,Math.Min(500,area.Height*.82-182));
        var changes=Changes(before,answer);
        var edits=changes.Where(c=>c.Changed).ToList();
        ((ContentControl)window.FindName("Before")).Content=Markup(changes,false);
        ((ContentControl)window.FindName("After")).Content=Markup(changes,true);
        string summary=edits.Count+" 处修改";
        if(edits.Count==1&&edits[0].Old.Length==0&&edits[0].New.Length==1&&char.IsPunctuation(edits[0].New[0]))
            summary="新增「"+edits[0].New+"」";
        ((InkText)window.FindName("Summary")).Text=summary;
        window.SourceInitialized+=(o,e)=>{
            int rounded=2;
            DwmSetWindowAttribute(new WindowInteropHelper(window).Handle,33,ref rounded,sizeof(int));
        };
        ((Grid)window.FindName("Heading")).MouseLeftButtonDown+=(o,e)=>{
            if(e.LeftButton==MouseButtonState.Pressed)window.DragMove();
        };
        window.PreviewKeyDown+=(o,e)=>{if(e.Key==Key.Escape){e.Handled=true;window.Close();}};
        foreach(var name in new[]{"Dismiss","Cancel"})
            ((Button)window.FindName(name)).Click+=(o,e)=>window.Close();
        if(answer.Any(char.IsControl)){
            ((Button)window.FindName("Replace")).IsEnabled=false;
            Notice(window,"建议含有换行或制表符，请复制后粘贴以保留排版。");
        }
        return window;
    }
    static void Notice(Window window,string message){
        var hint=(InkText)window.FindName("Notice");hint.Text=message;hint.Visibility=Visibility.Visible;
    }
    [StructLayout(LayoutKind.Sequential)]struct Bounds {public int Left,Top,Right,Bottom;}
    [StructLayout(LayoutKind.Sequential)]struct Monitor {
        public int Size;public Bounds Screen,Work;public int Flags;
    }
    [DllImport("user32.dll")]static extern IntPtr MonitorFromWindow(IntPtr hwnd,int fallback);
    [DllImport("user32.dll")]static extern bool GetMonitorInfoW(IntPtr monitor,ref Monitor info);
    [DllImport("user32.dll")]static extern bool GetWindowRect(IntPtr hwnd,out Bounds r);
    [DllImport("user32.dll")]static extern bool SetWindowPos(IntPtr hwnd,IntPtr order,int x,int y,int w,int h,uint flags);
    static void Place(Window window,IntPtr target){
        var hwnd=new WindowInteropHelper(window).Handle;
        var info=new Monitor{Size=Marshal.SizeOf(typeof(Monitor))};
        if(hwnd==IntPtr.Zero||!GetWindowRect(hwnd,out var r)||
           !GetMonitorInfoW(MonitorFromWindow(target,2),ref info))return;
        var area=info.Work;int height=r.Bottom-r.Top;
        int left=area.Left+(area.Right-area.Left-r.Right+r.Left)/2;
        SetWindowPos(hwnd,IntPtr.Zero,Math.Max(left,area.Left),Math.Max(area.Top,area.Bottom-height-42),0,0,0x15);
    }
    internal static Window Status(IntPtr target,Action cancel){
        var window=InkText.WindowFrom("CorrectionStatus.xaml");
        WindowBrand.Apply(window);
        window.SourceInitialized+=(o,e)=>{
            var hwnd=new WindowInteropHelper(window).Handle;
            int rounded=2;DwmSetWindowAttribute(hwnd,33,ref rounded,sizeof(int));
            HwndSource.FromHwnd(hwnd).AddHook(NoActivate);
        };
        window.Loaded+=(o,e)=>Place(window,target);
        window.SizeChanged+=(o,e)=>{if(window.IsLoaded)Place(window,target);};
        ((Button)window.FindName("Stop")).Click+=(o,e)=>cancel();
        return window;
    }
    static IntPtr NoActivate(IntPtr hwnd,int msg,IntPtr w,IntPtr l,ref bool handled){
        if(msg==0x21){handled=true;return new IntPtr(3);}
        return IntPtr.Zero;
    }
    internal static void Outcome(Window window,string message,bool ok){
        ((InkText)window.FindName("StatusText")).Text=message;
        var close=(Button)window.FindName("Stop");
        close.ToolTip="关闭";AutomationProperties.SetName(close,"关闭");
        close.Content=new Path{Data=Geometry.Parse("M1,1 L11,11 M11,1 L1,11"),
            Stroke=Brushes.DimGray,StrokeThickness=1.4,StrokeStartLineCap=PenLineCap.Round,StrokeEndLineCap=PenLineCap.Round};
        var mark=(Path)window.FindName("StatusGlyph");
        mark.Data=Geometry.Parse(ok?"M6.5,12 L10.5,16 L18,8":"M12,6.5 V13 M12,17 V17.3");
        ((Ellipse)window.FindName("Disc")).Fill=new SolidColorBrush(Color.FromRgb(42,42,46));
        mark.Stroke=Brushes.White;
    }
    async Task<bool> Apply(string value){
        if(value.Any(char.IsControl)||!SetForegroundWindow(target))return false;
        // Skip the previous unconditional 140 ms wait. Re-check the selection
        // and all modifier keys even when the editor took focus immediately.
        var elapsed=Stopwatch.StartNew();
        while(GetForegroundWindow()!=target&&elapsed.ElapsedMilliseconds<160)await Task.Delay(12);
        if(GetForegroundWindow()!=target||original!=await Task.Run(()=>Selected(false))||GetForegroundWindow()!=target)return false;
        if(new[]{16,17,18,91,92}.Any(k=>GetAsyncKeyState(k)<0))return false;
        var keys=value.SelectMany(ch=>new[]{new Input{Type=1,Char=ch,Flags=4},new Input{Type=1,Char=ch,Flags=6}}).ToArray();
        return keys.Length>0&&SendInput((uint)keys.Length,keys,40)==keys.Length;
    }
    internal sealed class Result{
        internal int Code;internal string Message,Answer;
    }
    internal static async Task<Result> Check(Func<string> read,Func<string,bool> blocked,
                                             Func<string,CancellationToken,Task<string>> ask,CancellationToken token){
        token.ThrowIfCancellationRequested();
        var task=Task.Run(read,token);
        if(await Task.WhenAny(task,Task.Delay(1200,token)).ConfigureAwait(false)!=task){
            token.ThrowIfCancellationRequested();
            return new Result{Code=2,Message="读取选区超时，请重新选中文字。"};
        }
        string input=await task.ConfigureAwait(false);
        if(string.IsNullOrWhiteSpace(input))return new Result{Code=2,Message="请先在文本框中选中要检查的文字。"};
        if(blocked(input))return new Result{Code=3,Message="选区含敏感内容、超过长度限制或来自排除应用。"};
        token.ThrowIfCancellationRequested();
        var answer=await ask(input,token).ConfigureAwait(false);
        return answer==input?new Result{Message="未发现需要修改的内容"}:new Result{Answer=answer};
    }
    Window Review(string answer){
        var window=Preview(original,answer);
        ((Button)window.FindName("Copy")).Click+=(s,e)=>{
            try{Clipboard.SetText(answer);window.Close();}
            catch{Notice(window,"剪贴板暂不可用，请稍后重试。");}
        };
        ((Button)window.FindName("Replace")).Click+=async(s,e)=>{
            window.Hide();
            try{if(await Apply(answer)){window.Close();return;}}catch{}
            Notice(window,"无法确认原选区或应用不支持替换，请复制建议。");window.Show();
        };
        return window;
    }
    internal int Run(){
        var settings=Store.Read();
        if(!settings.Yes("Correct"))return 1;
        using(var stop=new CancellationTokenSource()){
            var token=stop.Token;
            // Begin selection and networking independently of WPF startup.
            var pending=Check(()=>original=Selected(true),text=>Ai.Sensitive(text,process,settings),
                (text,ct)=>Ai.Ask(Store.ReadProfile(),4,text,ct),token);
            return Present(pending,stop);
        }
    }
    internal int Present(Task<Result> pending,CancellationTokenSource stop){
        var token=stop.Token;
        var app=new Application{ShutdownMode=ShutdownMode.OnExplicitShutdown};
        app.Startup+=async(o,e)=>{
            Window note=null;
            void Cancel(){stop.Cancel();app.Shutdown(0);}
            try{
                if(!pending.IsCompleted){
                    note=Status(target,Cancel);
                    if(!pending.IsCompleted)note.Show();
                }
                Result result;
                try{result=await pending;}
                catch(OperationCanceledException)when(!token.IsCancellationRequested){
                    result=new Result{Code=4,Message="纠错服务响应超时，请稍后再试。"};
                }
                catch(Exception)when(!token.IsCancellationRequested){
                    result=new Result{Code=4,Message="纠错未完成，请检查模型连接和选区权限。"};
                }
                if(token.IsCancellationRequested)return;
                if(result.Answer!=null){
                    var preview=Review(result.Answer);
                    preview.Closed+=(s,a)=>app.Shutdown(0);
                    app.MainWindow=preview;
                    note?.Close();preview.Show();
                    return;
                }
                if(note==null)note=Status(target,Cancel);
                Outcome(note,result.Message,result.Code==0);
                if(!note.IsVisible)note.Show();
                await Task.Delay(result.Code==0?2000:3600,token);
                app.Shutdown(result.Code);
            }catch(OperationCanceledException)when(token.IsCancellationRequested){}
            catch{app.Shutdown(4);}
        };
        return app.Run();
    }
}
}
