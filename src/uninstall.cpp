// Dispatch to the uninstaller registered by this product's Inno Setup AppId.
// Do not forward parameters, guess a neighbouring executable or remove files.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>
static constexpr wchar_t registration[] =
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{61A8EEDF-7AEC-4CB3-B716-B64DA087F330}_is1";
static bool target(const wchar_t* dir,const wchar_t* path){
    auto len=wcslen(dir);
    if(len<3||dir[1]!=L':'||dir[2]!=L'\\')return false;
    while(len>3&&dir[len-1]==L'\\')--len;
    if(_wcsnicmp(path,dir,len)||path[len]!=L'\\')return false;
    auto name=path+len+1;
    if(wcslen(name)!=12||_wcsnicmp(name,L"unins",5)||_wcsicmp(name+8,L".exe"))return false;
    for(int i=5;i<8;i++)if(name[i]<L'0'||name[i]>L'9')return false;
    return true;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,wchar_t* args,int){
    if(!wcscmp(args,L"--self-test")){
        return target(L"C:\\Apps\\Fluent\\",L"C:\\Apps\\Fluent\\unins001.exe")&&
               !target(L"C:\\Apps\\Fluent",L"C:\\Apps\\Other\\unins000.exe")&&
               !target(L"C:\\Apps\\Fluent",L"C:\\Apps\\Fluent\\Uninstall.exe")&&
               !target(L"C:\\Apps\\Fluent",L"C:\\Apps\\Fluent\\unins000.exe /silent")?0:1;
    }
    bool check=!wcscmp(args,L"--check");
    if(*args&&!check)return 4;
    wchar_t dir[2048]{},command[2048]{};
    auto get=[](const wchar_t* name,wchar_t* buf,DWORD bytes){
        return RegGetValueW(HKEY_LOCAL_MACHINE,registration,name,RRF_RT_REG_SZ|RRF_SUBKEY_WOW6464KEY,
                            nullptr,buf,&bytes)==ERROR_SUCCESS;
    };
    if(get(L"InstallLocation",dir,sizeof(dir))&&get(L"UninstallString",command,sizeof(command))){
        wchar_t* path=command;auto n=wcslen(path);
        if(n>=2&&path[0]==L'"'&&path[n-1]==L'"'){path[n-1]=0;++path;}
        if(target(dir,path)){
            auto attr=GetFileAttributesW(path);
            if(attr!=INVALID_FILE_ATTRIBUTES&&!(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))){
                if(check)return 0;
                if((INT_PTR)ShellExecuteW(nullptr,L"open",path,nullptr,dir,SW_SHOWNORMAL)>32)return 0;
                if(GetLastError()==ERROR_CANCELLED)return 0;
                MessageBoxW(nullptr,L"无法启动卸载程序，请在 Windows 设置的「已安装的应用」中卸载流光拼音。",L"卸载流光拼音",MB_OK|MB_ICONWARNING);
                return 3;
            }
        }
    }
    if(!check)MessageBoxW(nullptr,L"未找到流光拼音的卸载程序。如果仍在使用，请先覆盖安装修复，再从开始菜单卸载。",L"卸载流光拼音",MB_OK|MB_ICONINFORMATION);
    return 2;
}
