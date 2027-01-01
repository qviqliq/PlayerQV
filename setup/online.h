#pragma once
#include <winhttp.h>
#pragma comment(lib,"winhttp.lib")

struct Package {
    const wchar_t* path;
    const char* sha;
    int first,last;
    vector<pair<const wchar_t*,const wchar_t*>> files;
};
static vector<Package> packages(){
    return {
        {L"/Nevcairiel/LAVFilters/releases/download/0.83/LAVFilters-0.83-x64.zip",
         "0126982F47157BB86A6DBB43C4F332F7F98BEBA9AD552C19B65F9DB2E7D4F186",5,23,{
            {L"avcodec-lav-63.dll",L""},{L"avfilter-lav-12.dll",L""},{L"avformat-lav-63.dll",L""},
            {L"avutil-lav-61.dll",L""},{L"IntelQuickSyncDecoder.dll",L""},{L"LAVAudio.ax",L""},
            {L"LAVFilters.Dependencies.manifest",L""},{L"LAVSplitter.ax",L""},{L"LAVVideo.ax",L""},
            {L"libbluray.dll",L""},{L"swresample-lav-7.dll",L""},{L"swscale-lav-10.dll",L""},
            {L"COPYING",L"licenses\\LAV.txt"}}},
        {L"/pinterf/xy-VSFilter/releases/download/3.2.0.810/xyVSFilterSubFilter-pfmod-3.2.0.810.7z",
         "742202308B27E94B016877FE4F4637AB810D5319B2E633BCE950B2ED53113EBD",24,28,{
            {L"x64/VSFilter.dll",L"codecs\\VSFilter.dll"},{L"License.txt",L"licenses\\VSFilter.txt"}}},
        {L"/GyanD/codexffmpeg/releases/download/9.1/ffmpeg-9.1-essentials_build.7z",
         "835B9A733445BA7A56A37A26CF7BDE84E2F3CE7DA2A8EC984276BB2ABB1B922C",29,73,{
            {L"ffmpeg-9.1-essentials_build/bin/ffmpeg.exe",L"codecs\\ffmpeg.exe"},
            {L"ffmpeg-9.1-essentials_build/LICENSE",L"licenses\\FFmpeg.txt"}}}
    };
}
static fs::path installedName(const pair<const wchar_t*,const wchar_t*>& f){
    return *f.second?fs::path(f.second):fs::path(L"codecs")/f.first;
}
#ifndef REMOVE_APP
static void progress(int n);
static DWORD onlineKB=0;
static void download(const Package& p,const fs::path& file){
    const auto name=fs::path(p.path).filename();
    const wstring err=L"Не удалось получить "+name.wstring()+L". Проверь подключение к GitHub и повтори установку.";
    constexpr DWORD limit=64*1024*1024;
    vector<BYTE> data;
    const auto cache=self.parent_path()/name;
    if(fs::is_regular_file(cache)&&fs::file_size(cache)<=limit){
        data.resize(size_t(fs::file_size(cache)));
        ifstream in(cache,ios::binary);
        need(bool(in.read((char*)data.data(),data.size())),err);
    }else{
        struct Net{HINTERNET h;~Net(){if(h)WinHttpCloseHandle(h);}};
        Net s{WinHttpOpen(L"PlayerQV Setup",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0)};
        need(s.h&&WinHttpSetTimeouts(s.h,15000,15000,30000,60000),err);
        Net c{WinHttpConnect(s.h,L"github.com",443,0)};need(c.h!=nullptr,err);
        Net q{WinHttpOpenRequest(c.h,L"GET",p.path,nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE)};
        DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
        need(q.h&&WinHttpSetOption(q.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy))&&
             WinHttpSendRequest(q.h,nullptr,0,nullptr,0,0,0)&&WinHttpReceiveResponse(q.h,nullptr),err);
        DWORD status=0,len=sizeof(status),total=0;
        need(WinHttpQueryHeaders(q.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr)&&status==200,err);
        len=sizeof(total);
        WinHttpQueryHeaders(q.h,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&total,&len,nullptr);
        need(total<=limit,err);data.reserve(total);
        int prev=p.first;
        for(;;){
            BYTE buf[65536];DWORD n=0;
            need(WinHttpReadData(q.h,buf,sizeof(buf),&n)&&data.size()+n<=limit,err);
            if(!n)break;
            data.insert(data.end(),buf,buf+n);
            if(total&&data.size()<=total){
                int pct=p.first+int(data.size()*(p.last-p.first)/total);
                if(pct!=prev)progress(prev=pct);
            }
        }
    }
    UCHAR digest[32]{};
    BCRYPT_ALG_HANDLE alg{};
    need(!data.empty()&&BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0,err);
    auto result=BCryptHash(alg,nullptr,0,data.data(),ULONG(data.size()),digest,32);
    BCryptCloseAlgorithmProvider(alg,0);need(result==0,err);
    const char hex[]="0123456789ABCDEF";
    for(int j=0;j<32;j++)need(p.sha[j*2]==hex[digest[j]>>4]&&p.sha[j*2+1]==hex[digest[j]&15],
        L"Проверка SHA-256 не пройдена. Удали локальный архив рядом с установщиком и повтори попытку.\n"+name.wstring());
    ofstream out(file,ios::binary);out.write((char*)data.data(),data.size());out.close();
    need(!out.fail(),L"Не удалось записать архив.");
}
static void fetchComponents(const fs::path& stage,size_t index){
    onlineKB=0;
    wchar_t sys[MAX_PATH]{};
    need(GetSystemDirectoryW(sys,MAX_PATH)>0,L"Системная папка не найдена.");
    const auto tar=fs::path(sys)/L"tar.exe";
    const auto dir=stage/L"downloads";
    need(fs::create_directory(dir),L"Не удалось подготовить каталог загрузки.");
    for(const auto& p:packages()){
        const auto file=dir/fs::path(p.path).filename();
        progress(p.first);download(p,file);progress(p.last);
        wstring cmd=quoted(tar)+L" -xf "+quoted(file)+L" -C "+quoted(dir);
        for(auto& f:p.files)cmd+=L" "+quoted(fs::path(f.first));
        STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
        const wstring err=L"Не удалось распаковать "+file.filename().wstring()+L". Нужна Windows 10 или 11 с tar.exe.";
        need(CreateProcessW(tar.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,sys,&si,&pi),err);
        CloseHandle(pi.hThread);
        WaitForSingleObject(pi.hProcess,INFINITE);DWORD code=1;
        GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);need(!code,err);
        for(auto& f:p.files){
            auto src=dir/f.first;
            need(fs::is_regular_file(src)&&!isLinkDir(src),err);
            onlineKB+=DWORD((fs::file_size(src)+1023)/1024);
            fs::rename(src,stage/to_wstring(index++));
        }
        fs::remove(file);
    }
}
#endif
