using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;

namespace FluentExtras {
internal sealed partial class Settings {
    internal sealed class Number {
        public string Name,Label;
        public int Default,Min,Max,Section;
        public TextBox Field;
        public Slider Bar;
        public int Value=>int.TryParse(Field.Text,out int n)&&n>=Min&&n<=Max?n:-1;
    }
    internal readonly Dictionary<string,Number> Numbers=new Dictionary<string,Number>();
    int currentSection;
    void SetUpNumbers(){
        AddNumber("LearnRepeat","连续选中",3,1,10,"次");
        AddNumber("LearnMinutes","临时优先",30,1,1440,"分钟",1,new[]{1,5,10,15,30,45,60,90,120,180,240,360,480,720,1440});

        AddNumber("PredictPauseMs","联想停顿",350,100,3000,"毫秒",50,new[]{100,150,200,250,300,350,400,500,600,800,1000,1200,1500,2000,2500,3000});
        AddNumber("PredictMinChars","至少新增",4,1,12,"字");
        AddNumber("PredictInterval","最短间隔",5,2,60,"秒",1,new[]{2,3,4,5,6,8,10,12,15,20,30,45,60});
        Btn("ResetValues").Click+=(s,e)=>{
            foreach(var field in Numbers.Values)if(field.Section==currentSection)field.Field.Text=field.Default.ToString();
            Info(currentSection==4?"已恢复学习参数，保存后生效。":"已恢复联想等待、字数和间隔，不更改密钥和服务开关。");
        };
        UpdateSummary();
    }
    void UpdateSummary(){
        if(!Numbers.ContainsKey("LearnMinutes"))return;
        int repeat=Numbers["LearnRepeat"].Value, minutes=Numbers["LearnMinutes"].Value;
        Get<InkText>("LearnSummary").Text=repeat<1||minutes<1?
            "连选次数为 1 至 10，临时优先时长为 1 至 1440 分钟。":
            $"同一编码连续选中 {repeat} 次后临时优先，{minutes} 分钟内未再选用就恢复。";
        Get<InkText>("LongPreference").Text=repeat<1?
            "在两个不同日期多次选中同一词，偏好长期保留。":
            $"在两个不同日期累计选中 {Math.Max(2,repeat)} 次后，偏好不再随时间过期。";
    }
    void AddNumber(string name,string label,int initial,int min,int max,string unit,int step=1,int[] ticks=null){
        var slot=Get<ContentControl>(name);
        slot.HorizontalContentAlignment=HorizontalAlignment.Stretch;
        slot.VerticalContentAlignment=VerticalAlignment.Center;
        int current=int.TryParse(cfg.Get(name),out var saved)&&saved>=min&&saved<=max?saved:initial;
        if(name=="PredictPauseMs"&&current==1200&&cfg.Get("TimingRev")!="2")current=initial;
        var field=new TextBox{Text=current.ToString(),TextAlignment=TextAlignment.Center,Padding=new Thickness(0,2,0,2),
            FontSize=14,FontFamily=new FontFamily("Segoe UI"),Background=(Brush)Page.FindResource("Soft"),MaxLength=5,MinHeight=28,
            VerticalAlignment=VerticalAlignment.Center,ToolTip=$"{label}，可输入 {min} 至 {max}，也可按上下方向键调整。"};
        InputMethod.SetIsInputMethodEnabled(field,false);
        AutomationProperties.SetName(field,label);
        var rule=new Number{Name=name,Label=label,Field=field,Default=initial,Min=min,Max=max,Section=name.StartsWith("Predict")?2:4};
        Numbers.Add(name,rule);
        void Change(int by){field.Text=Math.Max(min,Math.Min(max,(rule.Value<0?initial:rule.Value)+by)).ToString();}
        field.PreviewKeyDown+=(s,e)=>{
            if(e.Key==Key.Up||e.Key==Key.Down){Change(e.Key==Key.Up?step:-step);field.SelectAll();e.Handled=true;}
        };
        field.GotKeyboardFocus+=(s,e)=>field.SelectAll();
        field.LostKeyboardFocus+=(s,e)=>{if(rule.Value>=0)field.Text=rule.Value.ToString();};
        var grid=new Grid();slot.Content=grid;
        void Cell(UIElement item,int width){
            int col=grid.ColumnDefinitions.Count;
            grid.ColumnDefinitions.Add(new ColumnDefinition{Width=width==0?new GridLength(1,GridUnitType.Star):new GridLength(width)});
            Grid.SetColumn(item,col);grid.Children.Add(item);
        }

        grid.Height=40;
        var bar=rule.Bar=new Slider{Minimum=ticks==null?min:0,Maximum=ticks==null?max:ticks.Length-1,
            TickFrequency=1,SmallChange=1,LargeChange=1,VerticalAlignment=VerticalAlignment.Center,
            Margin=new Thickness(0,0,12,0),Style=(Style)Page.FindResource("Range")};
        AutomationProperties.SetName(bar,label);
        Cell(new InkText{Text=label,Style=(Style)Page.FindResource("Row")},92);
        Cell(bar,0);Cell(field,54);Cell(new InkText{Text=unit,Margin=new Thickness(7,0,0,0),Style=(Style)Page.FindResource("Label")},40);
        bool syncing=false;
        void UpdateBar(){
            int n=rule.Value;if(n<0)return;
            int pos=n;
            if(ticks!=null){
                pos=0;
                for(int i=1;i<ticks.Length;i++)if(Math.Abs(ticks[i]-n)<Math.Abs(ticks[pos]-n))pos=i;
            }
            syncing=true;bar.Value=pos;syncing=false;
        }
        UpdateBar();
        bar.ValueChanged+=(s,e)=>{
            if(syncing)return;
            int index=(int)Math.Round(bar.Value);
            field.Text=(ticks==null?index:ticks[index]).ToString();
        };
        field.TextChanged+=(s,e)=>UpdateBar();
        field.TextChanged+=(s,e)=>{otherEdited=true;UpdateSummary();};
    }
    void ValidateNumbers(){
        void Error(Number field,string message){
            Show(field.Section);field.Field.Focus();field.Field.SelectAll();
            throw new ArgumentException(message);
        }
        foreach(var f in Numbers.Values)if(f.Value<0)Error(f,$"{f.Label}应填写 {f.Min} 至 {f.Max} 之间的整数。");

    }
}
}
