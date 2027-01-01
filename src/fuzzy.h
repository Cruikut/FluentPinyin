#pragma once
#include <string>

// Rime bakes spelling into its prism. The shipped exact and legacy fuzzy
// schemas remain the fast paths. For a different mix, build just the chosen
// prism locally from the bundled table and share it across three translators.
namespace Fuzzy {
inline bool replace(std::string& s,const std::string& a,const std::string& b){
    auto pos=s.find(a);
    if(pos==std::string::npos)return false;
    s.replace(pos,a.size(),b);return true;
}
inline std::string rules(int mask){
    // Bit order matches the eight choices in the input settings.
    static constexpr const char* pairs[][2]={
        {"derive/^zh/z/","derive/^z([^h])/zh$1/"},
        {"derive/^ch/c/","derive/^c([^h])/ch$1/"},
        {"derive/^sh/s/","derive/^s([^h])/sh$1/"},
        {"derive/^n/l/","derive/^l/n/"},
        {"derive/ang$/an/","derive/an$/ang/"},
        {"derive/eng$/en/","derive/en$/eng/"},
        {"derive/ing$/in/","derive/in$/ing/"},
        {"derive/^f/h/","derive/^h/f/"}
    };
    std::string lines;
    for(int i=0;i<8;++i)if(mask&(1<<i))
        for(auto expr:pairs[i])lines+=std::string("    - \"")+expr+"\"\n";
    return lines;
}
inline std::wstring path(const std::string& utf){
    wchar_t name[4096];toWide(utf.c_str(),name,4096);return name;
}
inline bool load(const std::string& name,std::string& yaml){
    FILE* f=_wfopen(path(name).c_str(),L"rb");
    if(!f)return false;
    fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
    bool ok=n>0&&n<=65536;
    if(ok){yaml.resize(n);ok=fread(yaml.data(),1,n,f)==size_t(n);}
    fclose(f);
    if(ok)for(auto i=yaml.find('\r');i!=std::string::npos;i=yaml.find('\r',i))yaml.erase(i,1);
    return ok;
}
inline bool save(const std::string& name,const std::string& yaml){
    auto dest=path(name),temp=dest+L".tmp";
    auto f=_wfopen(temp.c_str(),L"wb");if(!f)return false;
    bool ok=fwrite(yaml.data(),1,yaml.size(),f)==yaml.size();
    ok=fclose(f)==0&&ok;
    if(ok&&MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING))return true;
    DeleteFileW(temp.c_str());return false;
}
inline bool ready(const std::string& name){
    WIN32_FILE_ATTRIBUTE_DATA info{};
    return GetFileAttributesExW(path(name).c_str(),GetFileExInfoStandard,&info)&&
        !(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&info.nFileSizeLow>0;
}
inline bool prepare(RimeApi* api,RimeTraits& traits,int scheme,int mask,
                    std::string& live,std::string& base,std::string& suffix){
    const std::string strict=scheme?"fluent_lite_"+std::to_string(scheme):"fluent_lite";
    std::string yaml;
    if(!load(std::string(traits.shared_data_dir)+"\\build\\"+strict+".schema.yaml",yaml))return false;
    auto algebra=rules(mask);
    // Include the shipped layout and version so upgrades cannot reuse a
    // previous table's syllable indices or a stale sequence of derivations.
    unsigned stamp=2166136261u;
    for(unsigned char c:yaml+algebra+traits.distribution_version)stamp=(stamp^c)*16777619u;
    const auto key=std::to_string(scheme)+"_"+std::to_string(mask)+"_"+std::to_string(stamp);
    live="fluent_fz_"+key;base="fluent_fzb_"+key;suffix="fluent_fzs_"+key;
    const std::string root=std::string(traits.user_data_dir)+"\\",build=root+"build\\";
    const auto prism=build+live+".prism.bin",primary=build+live+".schema.yaml";
    const auto reference=build+base+".schema.yaml",extra=build+suffix+".schema.yaml";
    if(ready(prism)&&ready(primary)&&ready(reference)&&ready(extra))return true;
    if(!replace(yaml,"schema_id: "+strict,"schema_id: "+live)||
       !replace(yaml,"prism: "+strict,"prism: "+live)||
       !replace(yaml,"  algebra:\n","  algebra:\n"+algebra))return false;
    // Insert the derivations *before* keyboard transforms, including shuangpin.
    if(!ready(prism)||!ready(primary)){
        auto source=root+live+".schema.yaml";
        if(!save(source,yaml))return false;
        api->deployer_initialize(&traits);
        bool ok=api->deploy_schema(source.c_str())!=0;
        DeleteFileW(path(source).c_str());
        if(!ok||!ready(prism)||!ready(primary))return false;
    }
    if(!replace(yaml,"schema_id: "+live,"schema_id: "+base)||
       !replace(yaml,"enable_user_dict: true","enable_user_dict: false")||
       !save(reference,yaml))return false;
    return replace(yaml,"schema_id: "+base,"schema_id: "+suffix)&&
        replace(yaml,"enable_completion: false","enable_completion: true")&&save(extra,yaml);
}
}
