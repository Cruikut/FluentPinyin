using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;
using FluentExtras;

internal static class ProfessionalPacksTests {
    static void Check(bool ok,string label){if(!ok)throw new Exception(label);}
    static int Main(string[] args){
        if(Environment.GetEnvironmentVariable("FLUENT_LITE_ISOLATED_TEST")!="1")return 2;
        // Run only with an empty scratch profile; never edit existing data.
        if(Directory.Exists(Store.Root))return 3;
        Directory.CreateDirectory(Store.Root);
        if(args.Length==1){
            var catalog=new DictionaryLibrary();
            foreach(var p in ProfessionalPack.Catalog){
                var watch=Stopwatch.StartNew();
                int skipped;
                if(args[0]=="--online")skipped=p.Install(catalog,null,CancellationToken.None).GetAwaiter().GetResult();
                else{
                    var data=File.ReadAllBytes(Path.Combine(args[0],p.Key+".yaml"));
                    skipped=p.AddVerified(catalog,data,CancellationToken.None);
                    data[data.Length-1]^=1;bool failed=false;
                    try{p.AddVerified(catalog,data,CancellationToken.None);}catch(InvalidDataException){failed=true;}
                    Check(failed,"modified source rejected");
                }
                Console.WriteLine("{0}: {1} rows / {2} skipped / {3} ms",p.Key,catalog.Items.Last().Lines.Count,skipped,watch.ElapsedMilliseconds);
            }
            catalog.Save();return 0;
        }
        var packs=new DictionaryLibrary();
        File.WriteAllText("games.tsv","王者荣耀\twang zhe rong yao\n王者荣耀\twang zhe rong yao\ninvalid\n",Store.Utf8);
        Check(packs.Import("games.tsv")==2,"skip duplicates and malformed rows");
        packs.Add("terms","game",new[]{"穿越火线\tchuan yue huo xian\t8","阿米巴肺脓肿\ta mi ba fei nong zhong\t2",
                                    "测试\tce shi","普通话\tpu tong hua"},CancellationToken.None);
        packs.Add("disabled","-",new[]{"绝对停用\tjue dui ting yong"},CancellationToken.None);
        packs.Items.Last().Enabled=false;packs.Save();
        var old=new DictionaryLibrary();old.Load();
        var current=new DictionaryLibrary();current.Load();
        Check(current.Items.Count==3&&!current.Items.Last().Enabled,"reopen persisted packs");
        current.Items.RemoveAt(0);current.Changed=true;current.Save();
        Check(File.Exists("games.tsv")&&Directory.GetFiles(Store.FileName("Dictionaries"),"*.fpd").Length==2,
              "remove copy and preserve original");
        old.Changed=true;bool stale=false;try{old.Save();}catch(ArgumentException){stale=true;}
        Check(stale,"stale window cannot restore removed copy");
        bool cancelled=false;
        try{current.Add("cancelled","-",new[]{"中止\tzhong zhi"},new CancellationToken(true));}
        catch(OperationCanceledException){cancelled=true;}
        Check(cancelled&&!current.Changed&&current.Items.Count==2,"cancel before save");
        current.Import("games.tsv");current.Save();
        Console.WriteLine("PACK_STORAGE_OK import, toggle, remove, cancel and stale window");return 0;
    }
}
