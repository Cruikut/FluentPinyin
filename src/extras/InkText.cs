using System;
using System.IO;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Automation.Peers;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Markup;
using Microsoft.Win32.SafeHandles;

namespace FluentExtras {
// Read-only labels share DirectWrite coverage with the candidate window.
// Interactive editing, caret and IME composition stay in WPF's text editor.
public sealed class InkText:Control {
    const string Dll="FluentText.dll";
    [StructLayout(LayoutKind.Sequential)]
    internal struct Mark {internal int Start,Length;internal uint Color;internal int Strike;}
    sealed class Renderer:SafeHandleZeroOrMinusOneIsInvalid {
        public Renderer():base(true){}
        protected override bool ReleaseHandle(){CloseText(handle);return true;}
    }
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport(Dll,ExactSpelling=true)]static extern Renderer OpenText();
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport(Dll,ExactSpelling=true)]static extern void CloseText(IntPtr engine);
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport(Dll,ExactSpelling=true)]static extern void ReleaseText(IntPtr buffer);
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport(Dll,ExactSpelling=true,CharSet=CharSet.Unicode)]
    static extern IntPtr RenderTextMask(Renderer engine,string text,int length,int pixels,int weight,int width,
        int flags,int lineHeight,uint foreground,[In] Mark[] marks,int count,out int w,out int h);

    [ThreadStatic] static Renderer renderer;
    [ThreadStatic] static bool unavailable;
    internal static int RasterCount,FallbackCount;
    internal Mark[] Marks;
    const FrameworkPropertyMetadataOptions TextFlags=FrameworkPropertyMetadataOptions.AffectsMeasure|FrameworkPropertyMetadataOptions.AffectsRender;
    public static readonly DependencyProperty TextProperty=DependencyProperty.Register("Text",typeof(string),typeof(InkText),new FrameworkPropertyMetadata("",TextFlags));
    public static readonly DependencyProperty TextWrappingProperty=DependencyProperty.Register("TextWrapping",typeof(TextWrapping),typeof(InkText),new FrameworkPropertyMetadata(TextWrapping.NoWrap,TextFlags));
    public static readonly DependencyProperty TextTrimmingProperty=DependencyProperty.Register("TextTrimming",typeof(TextTrimming),typeof(InkText),new FrameworkPropertyMetadata(TextTrimming.None,TextFlags));
    public static readonly DependencyProperty LineHeightProperty=DependencyProperty.Register("LineHeight",typeof(double),typeof(InkText),new FrameworkPropertyMetadata(0d,TextFlags));
    public string Text {get=>(string)GetValue(TextProperty);set=>SetValue(TextProperty,value);}
    public TextWrapping TextWrapping {get=>(TextWrapping)GetValue(TextWrappingProperty);set=>SetValue(TextWrappingProperty,value);}
    public TextTrimming TextTrimming {get=>(TextTrimming)GetValue(TextTrimmingProperty);set=>SetValue(TextTrimmingProperty,value);}
    public double LineHeight {get=>(double)GetValue(LineHeightProperty);set=>SetValue(LineHeightProperty,value);}
    sealed class Peer:FrameworkElementAutomationPeer {
        internal Peer(InkText owner):base(owner){}
        protected override string GetNameCore()=>((InkText)Owner).Text??"";
        protected override AutomationControlType GetAutomationControlTypeCore()=>AutomationControlType.Text;
        protected override string GetClassNameCore()=>"TextBlock";
    }
    protected override AutomationPeer OnCreateAutomationPeer()=>new Peer(this);
    public InkText(){
        Focusable=false;IsTabStop=false;
        RenderOptions.SetBitmapScalingMode(this,BitmapScalingMode.NearestNeighbor);
    }
    BitmapSource bitmap;
    FormattedText fallback;
    string old;
    int px,weight,flags,limit,line;
    double scale;
    Color fg;
    static int Round(double d)=>(int)Math.Floor(d+.5);
    protected override void OnDpiChanged(DpiScale previous,DpiScale current){
        base.OnDpiChanged(previous,current);InvalidateMeasure();InvalidateVisual();
    }
    void Ensure(double width){
        string text=Text??"";
        double s=VisualTreeHelper.GetDpi(this).DpiScaleX;
        int font=Round(FontSize*s),bold=FontWeight.ToOpenTypeWeight();
        int options=(TextWrapping==TextWrapping.NoWrap?0:1)|(TextTrimming==TextTrimming.None?0:2);
        int max=options==0||double.IsInfinity(width)?16384:Math.Max(1,Math.Min(16384,Round(width*s)));
        int spacing=Round(LineHeight*s);
        var color=(Foreground as SolidColorBrush)?.Color??Colors.Black;
        if(old==text&&px==font&&weight==bold&&flags==options&&line==spacing&&scale==s&&fg==color&&limit==max)return;
        old=text;px=font;weight=bold;flags=options;line=spacing;scale=s;fg=color;limit=max;
        bitmap=null;fallback=null;
        if(text.Length==0)return;
        if(!unavailable)try{
            if(renderer==null)renderer=OpenText();
            var buffer=RenderTextMask(renderer,text,text.Length,px,weight,max,flags,line,
                ((uint)fg.R<<16)|((uint)fg.G<<8)|fg.B,Marks,Marks?.Length??0,out int w,out int h);
            if(buffer!=IntPtr.Zero)try{
                bitmap=BitmapSource.Create(w,h,96*s,96*s,PixelFormats.Pbgra32,null,buffer,w*h*4,w*4);
                bitmap.Freeze();RasterCount++;return;
            }finally{ReleaseText(buffer);}
        }catch(DllNotFoundException){unavailable=true;}
         catch(EntryPointNotFoundException){unavailable=true;}
         catch(BadImageFormatException){unavailable=true;}
        FallbackCount++;
        fallback=new FormattedText(text,CultureInfo.CurrentUICulture,FlowDirection.LeftToRight,
            new Typeface(FontFamily,FontStyle,FontWeight,FontStretch),FontSize,Foreground,s);
        if(options!=0)fallback.MaxTextWidth=max/s;
        if(TextTrimming!=TextTrimming.None)fallback.Trimming=TextTrimming;
        if(LineHeight>0)fallback.LineHeight=LineHeight;
        if(Marks!=null)foreach(var mark in Marks)fallback.SetTextDecorations(
            mark.Strike!=0?TextDecorations.Strikethrough:TextDecorations.Underline,mark.Start,mark.Length);
    }
    protected override Size MeasureOverride(Size available){
        Ensure(available.Width);
        if(bitmap!=null)return new Size((bitmap.PixelWidth-2)/scale,bitmap.PixelHeight/scale);
        return fallback!=null?new Size(fallback.WidthIncludingTrailingWhitespace,fallback.Height):new Size();
    }
    protected override void OnRender(DrawingContext dc){
        Ensure(RenderSize.Width);
        if(bitmap!=null){
            double y=Round((RenderSize.Height*scale-bitmap.PixelHeight)*.5)/scale;
            dc.DrawImage(bitmap,new Rect(-1/scale,y,bitmap.PixelWidth/scale,bitmap.PixelHeight/scale));
        }else if(fallback!=null)dc.DrawText(fallback,new Point(0,(RenderSize.Height-fallback.Height)*.5));
    }
    internal static Window WindowFrom(string resource){
        var assembly=typeof(InkText).Assembly;
        using(var file=assembly.GetManifestResourceStream(resource))
        using(var reader=new StreamReader(file)){
            // The isolated test executable embeds the same markup under its own name.
            string markup=reader.ReadToEnd().Replace("assembly=FluentExtras", "assembly="+assembly.GetName().Name);
            return (Window)XamlReader.Parse(markup);
        }
    }
}
public sealed class InkColumn:DataGridTextColumn {
    protected override FrameworkElement GenerateElement(DataGridCell cell,object item){
        var text=new InkText{Style=ElementStyle};
        if(Binding!=null)BindingOperations.SetBinding(text,InkText.TextProperty,Binding);
        return text;
    }
}
}
