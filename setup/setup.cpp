#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <gdiplus.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <compressapi.h>
#include <bcrypt.h>
#include <filesystem>
#include <string>
#include <fstream>
#include <vector>
#include <algorithm>
#include <thread>
using namespace Microsoft::WRL;
using namespace std;
using namespace Gdiplus;
namespace fs=std::filesystem;
#include "../dialog.h"
static const wchar_t* embedded[]={
#include "names.h"
L"Uninstall.exe"};
static const wchar_t* title=L"PlayerQV";
static const wchar_t* signature=L"PlayerQV-install-f09a41a6-v1";
static const wchar_t* infoFile=L"installation.ini";
#ifdef QV_TEST
static const wchar_t* key=L"Software\\PlayerQV.BuildChecks.31bf4307\\Setup";
#else
static const wchar_t* key=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PlayerQV";
#endif
static fs::path home,links[2],self;
static bool flags[2]={true,true};
static const wchar_t* choices[]={L"Desktop",L"StartMenu"};
static wstring quoted(const fs::path& p){return L"\""+p.wstring()+L"\"";}
static fs::path known(REFKNOWNFOLDERID id){
    PWSTR s=nullptr;
    if(FAILED(SHGetKnownFolderPath(id,KF_FLAG_DONT_VERIFY,nullptr,&s)))throw wstring(L"Не удалось определить системную папку Windows.");
    fs::path r=s;CoTaskMemFree(s);return r;
}
static void paths(){
    wchar_t path[32768]{};
    if(!GetModuleFileNameW(nullptr,path,32768))throw wstring(L"Не найден путь программы.");
    self=path;
#ifdef QV_TEST
    fs::path test=fs::current_path()/L"Тест PlayerQV";
    home=test/L"Programs"/L"PlayerQV";
    links[0]=test/L"Desktop"/L"PlayerQV.lnk";
    links[1]=test/L"Menu"/L"PlayerQV.lnk";
#else
    home=known(FOLDERID_LocalAppData)/L"Programs"/L"PlayerQV";
    links[0]=known(FOLDERID_Desktop)/L"PlayerQV.lnk";
    links[1]=known(FOLDERID_Programs)/L"PlayerQV.lnk";
#endif
}
static void need(bool ok,const wstring& msg){if(!ok)throw msg;}
static bool isLinkDir(const fs::path& dir){
    auto a=GetFileAttributesW(dir.c_str());
    return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
static bool managed(){
    wchar_t tag[128]{};
    GetPrivateProfileStringW(L"PlayerQV",L"Owner",L"",tag,128,(home/infoFile).c_str());
    return wstring(tag)==signature;
}
static void checkFolders(){
    for(auto d:{home,home/L"codecs",home/L"licenses",home/L"wallpapers"})need(!isLinkDir(d),L"Папка программы перенаправлена. Выбери обычную папку для PlayerQV.");
}
static bool ownsLink(const fs::path& lnk){
    ComPtr<IShellLinkW> l;ComPtr<IPersistFile> f;
    wchar_t s[32768]{};
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&l)))||
       FAILED(l.As(&f))||FAILED(f->Load(lnk.c_str(),STGM_READ))||
       FAILED(l->GetPath(s,32768,nullptr,SLGP_RAWPATH)))return false;
    return !_wcsicmp(s,(home/L"PlayerQV.exe").c_str());
}
static wstring regString(const wchar_t* path,const wchar_t* name){
    wchar_t s[32768]{};DWORD n=sizeof(s);
    if(RegGetValueW(HKEY_CURRENT_USER,path,name,RRF_RT_REG_SZ,nullptr,s,&n)!=ERROR_SUCCESS)return {};
    return s;
}
static void removeEntry(){
    if(regString(key,L"InstallLocation")==home.wstring())RegDeleteKeyW(HKEY_CURRENT_USER,key);
#ifndef QV_TEST
    if(regString(L"Software\\Classes\\PlayerQV.Media\\shell\\open\\command",nullptr)==quoted(home/L"PlayerQV.exe")+L" \"%1\""){
        RegDeleteTreeW(HKEY_CURRENT_USER,L"Software\\Classes\\PlayerQV.Media");
        if(regString(L"Software\\RegisteredApplications",L"PlayerQV")==L"Software\\PlayerQV\\Capabilities"){
            RegDeleteKeyValueW(HKEY_CURRENT_USER,L"Software\\RegisteredApplications",L"PlayerQV");
            RegDeleteTreeW(HKEY_CURRENT_USER,L"Software\\PlayerQV\\Capabilities");
        }
    }
#endif
}
static void checkIdle(){
    for(auto rel:{L"PlayerQV.exe",L"codecs\\ffmpeg.exe",L"codecs\\LAVVideo.ax"}){
        auto p=home/rel;
        if(GetFileAttributesW(p.c_str())==INVALID_FILE_ATTRIBUTES)continue;
        auto h=CreateFileW(p.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        need(h!=INVALID_HANDLE_VALUE,L"Закрой PlayerQV и дождись завершения экспорта GIF. Затем повтори попытку.");
        CloseHandle(h);
    }
}
static void deleteOwned(const fs::path& p){
    if(!DeleteFileW(p.c_str())){
        DWORD e=GetLastError();
        need(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND,L"Не удалось удалить файл. Закрой плеер и повтори попытку.\n"+p.wstring());
    }
}
static wstring errorText(){
    try{throw;}catch(const wstring& s){return s;}
    catch(const fs::filesystem_error& e){return L"Ошибка файловой системы. Проверь свободное место и доступ к папке.\n"+e.path1().wstring();}
    catch(...){return L"Не удалось завершить операцию. Повтори попытку.";}
}
#ifdef QV_ONLINE
#include "online.h"
#endif
static const vector<fs::path> names=[](){
    vector<fs::path> all(begin(embedded),end(embedded));
#ifdef QV_ONLINE
    for(auto& p:packages())for(auto& f:p.files)all.push_back(installedName(f));
#endif
    return all;
}();
#ifdef REMOVE_APP
static bool unlinkRunningFile(){
    HANDLE h=CreateFileW(self.c_str(),DELETE,FILE_SHARE_DELETE|FILE_SHARE_READ|FILE_SHARE_WRITE,
                         nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    FILE_DISPOSITION_INFO_EX info{};
    info.Flags=FILE_DISPOSITION_FLAG_DELETE|FILE_DISPOSITION_FLAG_POSIX_SEMANTICS;
    bool ok=SetFileInformationByHandle(h,FileDispositionInfoEx,&info,sizeof(info))!=0;
    CloseHandle(h);return ok;
}
static int runRemoval(){
    need(!_wcsicmp(self.c_str(),(home/L"Uninstall.exe").c_str()),L"Запусти удаление из установленной папки PlayerQV.");
    checkFolders();need(managed(),L"Не найдена запись об установке PlayerQV.");
#ifndef QV_TEST
    if(qvui::show(nullptr,L"Удаление PlayerQV",L"Удалить PlayerQV и его ярлыки?\n\nНастройки, медиафайлы и плейлисты сохранятся.",L"Удалить",MB_OKCANCEL|MB_DEFBUTTON2)!=IDOK)return 0;
#endif
    checkIdle();
    for(auto rel:names)if(rel!=L"Uninstall.exe")deleteOwned(home/rel);
    for(auto& p:links)if(ownsLink(p))deleteOwned(p);
    RemoveDirectoryW((home/L"wallpapers").c_str());RemoveDirectoryW((home/L"licenses").c_str());RemoveDirectoryW((home/L"codecs").c_str());
    if(!unlinkRunningFile()){
    // Some OS versions require moving an active executable to the temporary directory.
    auto tmp=fs::temp_directory_path();wchar_t tempName[MAX_PATH]{};
    need(GetTempFileNameW(tmp.c_str(),L"qvu",0,tempName)!=0,L"Не удалось подготовить временный файл.");
    if(!MoveFileExW(self.c_str(),tempName,MOVEFILE_REPLACE_EXISTING)){
        DeleteFileW(tempName);
        auto other=home.parent_path();
        need(GetTempFileNameW(other.c_str(),L"qvu",0,tempName)&&MoveFileExW(self.c_str(),tempName,MOVEFILE_REPLACE_EXISTING),L"Не удалось переместить деинсталлятор. Повтори попытку.");
    }
    DeleteFileW(tempName);
    }
    removeEntry();
    DeleteFileW((home/infoFile).c_str());RemoveDirectoryW(home.c_str());
#ifndef QV_TEST
    SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
    qvui::show(nullptr,L"Удаление завершено",L"PlayerQV удалён. Твои файлы, плейлисты и настройки сохранены.",L"Закрыть");
#endif
    return 0;
}
#else
struct Item {int id;size_t size;const char* hash;};
static const Item items[]={
#include "files.h"
};
static_assert(size(items)==size(embedded));
static HWND win;
static void progress(int n){if(win)PostMessageW(win,WM_APP+1,n,0);}
static pair<const BYTE*,DWORD> asset(int id){
    auto r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
    auto p=r?(const BYTE*)LockResource(LoadResource(nullptr,r)):nullptr;
    need(p!=nullptr,L"Повреждены ресурсы установщика.");
    return {p,SizeofResource(nullptr,r)};
}
static void extract(const Item& item,const fs::path& dest){
    auto [data,len]=asset(item.id);
    vector<BYTE> out(item.size);
    DECOMPRESSOR_HANDLE h=nullptr;
    need(CreateDecompressor(COMPRESS_ALGORITHM_LZMS,nullptr,&h)!=FALSE,L"Не удалось включить распаковку Windows.");
    SIZE_T n=0;
    bool ok=Decompress(h,data,len,out.data(),out.size(),&n);
    CloseDecompressor(h);
    const wstring damaged=L"Ошибка проверки данных. Загрузи установщик повторно.";
    need(ok&&n==out.size(),damaged);
    UCHAR digest[32]{};
    BCRYPT_ALG_HANDLE hash{};
    need(BCryptOpenAlgorithmProvider(&hash,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0,damaged);
    auto result=BCryptHash(hash,nullptr,0,out.data(),ULONG(n),digest,32);
    BCryptCloseAlgorithmProvider(hash,0);need(result==0,damaged);
    static const char digits[]="0123456789ABCDEF";
    for(int j=0;j<32;j++)need(digits[digest[j]>>4]==item.hash[2*j]&&digits[digest[j]&15]==item.hash[2*j+1],damaged);
    ofstream file(dest,ios::binary);
    file.write((char*)out.data(),n);file.close();
    need(!file.fail(),L"Не удалось записать файл. Проверь свободное место.\n"+dest.wstring());
}
static void writeShortcut(const fs::path& path){
    ComPtr<IShellLinkW> link;ComPtr<IPersistFile> file;
    auto exe=home/L"PlayerQV.exe";
    need(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))&&
         SUCCEEDED(link->SetPath(exe.c_str()))&&SUCCEEDED(link->SetWorkingDirectory(home.c_str()))&&
         SUCCEEDED(link->SetIconLocation(exe.c_str(),0))&&SUCCEEDED(link->SetDescription(L"Открыть PlayerQV"))&&
         SUCCEEDED(link.As(&file))&&SUCCEEDED(file->Save(path.c_str(),TRUE)),L"Не удалось создать ярлык.\n"+path.wstring());
}
static bool registered=false;
static void registerApp(){
    auto set=[](const wchar_t* field,const wstring& v){return RegSetKeyValueW(HKEY_CURRENT_USER,key,field,REG_SZ,v.c_str(),DWORD(2*(v.size()+1)))==ERROR_SUCCESS;};
    auto num=[](const wchar_t* field,DWORD v){return RegSetKeyValueW(HKEY_CURRENT_USER,key,field,REG_DWORD,&v,sizeof(v))==ERROR_SUCCESS;};
    DWORD kb=0;for(auto i:items)kb+=DWORD((i.size+1023)/1024);
#ifdef QV_ONLINE
    kb+=onlineKB;
#endif
    registered=set(L"InstallLocation",home.wstring())&&set(L"UninstallString",quoted(home/L"Uninstall.exe"))&&
        set(L"DisplayVersion",L"0.4.0")&&set(L"DisplayIcon",quoted(home/L"PlayerQV.exe")+L",0")&&
        num(L"NoModify",1)&&num(L"NoRepair",1)&&num(L"EstimatedSize",kb)&&set(L"DisplayName",title);
}
struct Replacement {fs::path dst,old;bool replaced=false,written=false;};
static void install(){
    checkFolders();
    bool upgrade=managed();
    need(upgrade||!fs::exists(home)||fs::is_empty(home),L"В месте установки уже есть посторонние файлы. Перемести их в другую папку и повтори попытку.\n"+home.wstring());
    checkIdle();
    fs::create_directories(home.parent_path());
    GUID g{};CoCreateGuid(&g);wchar_t id[64];StringFromGUID2(g,id,64);
    fs::path stage=home.parent_path()/(wstring(L"PlayerQV-")+id);
    need(fs::create_directory(stage),L"Не удалось создать временную папку.");
    vector<Replacement> changes;changes.reserve(size(names)+3);
    fs::path tempLinks[2];
    auto cleanup=[&](){
        for(auto& t:tempLinks)if(!t.empty())DeleteFileW(t.c_str());
        for(auto& e:changes)if(!e.old.empty()&&(!e.replaced||e.written))DeleteFileW(e.old.c_str());
        std::error_code ignored;
        fs::remove_all(stage/L"downloads",ignored);
        for(int i=0;i<int(size(names));++i)DeleteFileW((stage/to_wstring(i)).c_str());
        DeleteFileW((stage/infoFile).c_str());RemoveDirectoryW(stage.c_str());
    };
    bool hadKey=regString(key,L"InstallLocation")==home.wstring();
    auto swapFile=[&](const fs::path& dst,const fs::path& source,const fs::path& old){
        changes.push_back({dst,old});auto& e=changes.back();
        if(fs::exists(dst)){
            need(MoveFileW(dst.c_str(),old.c_str()),L"Не удалось обновить файл. Закрой PlayerQV и повтори попытку.\n"+dst.wstring());
            e.replaced=true;
        }
        if(!source.empty())need(MoveFileW(source.c_str(),dst.c_str()),L"Не удалось установить файл.\n"+dst.wstring());
        e.written=true;
    };
    try{
        for(int i=0;i<int(size(items));++i){
            extract(items[i],stage/to_wstring(i));
#ifdef QV_ONLINE
            progress(1+int((i+1)*3/size(items)));
#else
            progress(3+int((i+1)*77/size(items)));
#endif
        }
#ifdef QV_ONLINE
        fetchComponents(stage,size(items));progress(80);
#endif
        fs::create_directories(home/L"wallpapers");
        fs::create_directories(home/L"codecs");fs::create_directories(home/L"licenses");
        for(int i=0;i<int(size(names));++i)swapFile(home/names[i],stage/to_wstring(i),stage/(L"old"+to_wstring(i)));
        progress(85);
        auto ini=stage/infoFile;
        need(WritePrivateProfileStringW(title,L"Owner",signature,ini.c_str()),L"Не удалось записать параметры установки.");
        for(int i=0;i<2;i++){
            const auto& link=links[i];
            bool ours=ownsLink(link);
            if(flags[i]){
                need(ours||!fs::exists(link),L"Одноимённый ярлык указывает на другую программу. Переименуй его или сними флажок.\n"+link.wstring());
                fs::create_directories(link.parent_path());
                tempLinks[i]=link.parent_path()/(wstring(id)+L".lnk");writeShortcut(tempLinks[i]);
                need(ownsLink(tempLinks[i]),L"Не удалось проверить созданный ярлык.");
            }
            if(flags[i]||ours)swapFile(link,tempLinks[i],link.parent_path()/(wstring(id)+L".old"));
            need(WritePrivateProfileStringW(title,choices[i],flags[i]?L"1":L"0",ini.c_str()),L"Не удалось сохранить выбор ярлыков.");
        }
        swapFile(home/infoFile,ini,stage/L"old.ini");
        progress(95);registerApp();cleanup();progress(100);
    }catch(...){
        for(auto i=changes.rbegin();i!=changes.rend();++i){
            if(i->written)DeleteFileW(i->dst.c_str());
            if(i->replaced)MoveFileW(i->old.c_str(),i->dst.c_str());
            i->written=false;
        }
        if(!hadKey&&regString(key,L"InstallLocation")==home.wstring())RegDeleteKeyW(HKEY_CURRENT_USER,key);
        if(!upgrade){RemoveDirectoryW((home/L"codecs").c_str());RemoveDirectoryW((home/L"wallpapers").c_str());RemoveDirectoryW((home/L"licenses").c_str());RemoveDirectoryW(home.c_str());}
        cleanup();throw;
    }
}
#include "wizard.h"
#endif
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,LPWSTR args,int){
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int rc=1;
    try{
        paths();
        auto mutex=CreateMutexW(nullptr,FALSE,L"Local\\PlayerQV.Setup.09bea18e493f");
        need(mutex&&GetLastError()!=ERROR_ALREADY_EXISTS,L"Установка или удаление уже выполняется.");
#ifdef REMOVE_APP
        rc=runRemoval();
#else
        if(managed())for(int i=0;i<2;i++)flags[i]=GetPrivateProfileIntW(title,choices[i],1,(home/infoFile).c_str())!=0;
        rc=wizard(app,args);
#endif
        CloseHandle(mutex);
    }catch(...){
#ifdef QV_TEST
        ofstream("test-error.txt")<<fs::path(errorText()).u8string();
#else
        qvui::show(nullptr,L"Не удалось завершить операцию",errorText());
#endif
    }
    CoUninitialize();return rc;
}
