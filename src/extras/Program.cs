using System;
using System.IO;
using System.Threading;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Controls;
using System.Runtime.InteropServices;
namespace FluentExtras {
internal static class WindowBrand {
    static BitmapFrame mark;
    internal static void Apply(Window window){
        if(mark==null){
            using(var source=typeof(WindowBrand).Assembly.GetManifestResourceStream("FluentLite.ico"))
                mark=BitmapFrame.Create(source,BitmapCreateOptions.PreservePixelFormat,BitmapCacheOption.OnLoad);
            mark.Freeze();
        }
        window.Icon=mark;
    }
}
internal static class Program{
    [DllImport("user32")]static extern bool SetProcessDpiAwarenessContext(IntPtr value);
    [STAThread]static int Main(string[] args){
        if(args.Length>0&&args[0]=="--worker")return Ai.Worker();
        SetProcessDpiAwarenessContext(new IntPtr(-4));
        if(args.Length==2&&args[0]=="--correct"&&long.TryParse(args[1],out var h))return new Correction(new IntPtr(h)).Run();
        bool proof=args.Length==1&&args[0]=="--proof"&&Environment.GetEnvironmentVariable("FLUENT_LITE_ISOLATED_TEST")=="1";
        try{
            var app=new Application();
            int panel=args.Length>1?args[1]=="3"?3:args[1]=="4"?1:args[1]=="1"?5:0:0;
            var settings=new Settings(panel);
            var window=settings.Page;
            if(proof){
                var grid=(Grid)window.Content;
                int dpi=Environment.GetEnvironmentVariable("FLUENT_PROOF_DPI")=="120"?120:
                    Environment.GetEnvironmentVariable("FLUENT_PROOF_DPI")=="144"?144:96;
                bool small=Environment.GetEnvironmentVariable("FLUENT_PROOF_SMALL")=="1";
                double width=small?844:930,height=small?520:640;
                var outer=new Border{Background=window.Background,Width=width,Height=height};
                outer.Resources.MergedDictionaries.Add(window.Resources);
                VisualTreeHelper.SetRootDpi(outer,new DpiScale(dpi/96.0,dpi/96.0));
                TextOptions.SetTextFormattingMode(outer,TextOptions.GetTextFormattingMode(window));
                TextOptions.SetTextRenderingMode(outer,TextOptions.GetTextRenderingMode(window));
                TextOptions.SetTextHintingMode(outer,TextHintingMode.Fixed);
                System.Windows.Documents.TextElement.SetForeground(outer,window.Foreground);
                outer.SnapsToDevicePixels=true;
                for(int i=0;i<8;i++){
                    ((Button)window.FindName("Nav"+Math.Min(i,6))).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
                    if(i==7)((Button)window.FindName("Catalog")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
                    if(i==5)((ComboBox)window.FindName("Provider")).SelectedIndex=2;
                    if(i==3){
                        foreach(var ex in new[]{("hf","收到，我稍后回复。"),("hf","已收到，谢谢你的提醒！"),("hy","我在开会，结束后联系你。"),("sj","方便的话，请发一下具体时间。")}){
                            ((Button)window.FindName("QuickNew")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
                            ((TextBox)window.FindName("QuickCode")).Text=ex.Item1;
                            ((TextBox)window.FindName("QuickBody")).Text=ex.Item2;
                        }
                        ((ListBox)window.FindName("QuickList")).SelectedIndex=0;
                    }
                    window.Content=null;outer.Resources=window.Resources;
                    System.Windows.Documents.TextElement.SetFontFamily(outer,window.FontFamily);System.Windows.Documents.TextElement.SetFontSize(outer,window.FontSize);
                    outer.UseLayoutRounding=true;outer.Child=grid;
                    var size=new Size(width,height);
                    outer.Measure(size);outer.Arrange(new Rect(size));outer.UpdateLayout();
                    window.Dispatcher.Invoke(System.Windows.Threading.DispatcherPriority.ContextIdle,new Action(()=>{}));
                    outer.UpdateLayout();
                    var bmp=new RenderTargetBitmap((int)Math.Ceiling(width*dpi/96),(int)Math.Ceiling(height*dpi/96),dpi,dpi,PixelFormats.Pbgra32);
                    bmp.Render(outer);
                    outer.Child=null;window.Content=grid;
                    var png=new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(bmp));
                    using(var f=File.Create("extras-"+i+(small?"-small":"")+(dpi==96?"":"-"+dpi)+".png"))png.Save(f);
                }
                void CorrectionProof(string name,Window dialog){
                    var content=(Grid)dialog.Content;
                    dialog.Content=null;
                    var frame=new Border{
                        Width=dialog.Width,Background=dialog.Background,CornerRadius=new CornerRadius(9),
                        Child=content,SnapsToDevicePixels=true,UseLayoutRounding=true
                    };
                    frame.Resources.MergedDictionaries.Add(dialog.Resources);
                    VisualTreeHelper.SetRootDpi(frame,new DpiScale(dpi/96.0,dpi/96.0));
                    TextOptions.SetTextFormattingMode(frame,TextOptions.GetTextFormattingMode(dialog));
                    TextOptions.SetTextRenderingMode(frame,TextOptions.GetTextRenderingMode(dialog));
                    TextOptions.SetTextHintingMode(frame,TextOptions.GetTextHintingMode(dialog));
                    System.Windows.Documents.TextElement.SetFontFamily(frame,dialog.FontFamily);
                    System.Windows.Documents.TextElement.SetFontSize(frame,dialog.FontSize);
                    System.Windows.Documents.TextElement.SetForeground(frame,dialog.Foreground);
                    frame.Measure(new Size(dialog.Width,double.PositiveInfinity));frame.Arrange(new Rect(frame.DesiredSize));
                    frame.UpdateLayout();
                    var image=new RenderTargetBitmap((int)Math.Ceiling(frame.ActualWidth*dpi/96),
                        (int)Math.Ceiling(frame.ActualHeight*dpi/96),dpi,dpi,PixelFormats.Pbgra32);
                    image.Render(frame);
                    var png=new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(image));
                    using(var file=File.Create("correction-"+name+"-"+dpi+".png"))png.Save(file);
                }
                CorrectionProof("short",Correction.Preview("这款新游戏只打九折，优惠力度有点敷衍","这款新游戏只打九折，优惠力度有点敷衍。"));
                CorrectionProof("multi",Correction.Preview("明天的回议改到下午三点，请大家提钱十分钟到场。","明天的会议改到下午三点，请大家提前十分钟到场。"));
                CorrectionProof("mixed",Correction.Preview("请问closeai这个名字应该怎么写","请问，CloseAI 这个名字应该怎么写？"));
                var done=Correction.Status(IntPtr.Zero,()=>{});
                Correction.Outcome(done,"未发现需要修改的内容",true);
                CorrectionProof("done",done);
                CorrectionProof("checking",Correction.Status(IntPtr.Zero,()=>{}));
                if(InkText.RasterCount==0||InkText.FallbackCount!=0)
                    throw new Exception("Shared text rendering unavailable: "+InkText.RasterCount+" / "+InkText.FallbackCount);
                return 0;
            }
            var area=SystemParameters.WorkArea;
            window.MinHeight=Math.Min(window.MinHeight,area.Height);
            window.Height=Math.Min(window.Height,area.Height);
            app.Run(window);return 0;
        }catch(Exception ex){
            if(proof)File.WriteAllText("extras-error.txt",ex.ToString());
            else MessageBox.Show("无法打开设置，请检查本机用户配置和 Windows 桌面组件。","流光拼音",MessageBoxButton.OK,MessageBoxImage.Warning);
            return 2;
        }
    }
}
}
