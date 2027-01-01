#pragma once
#include <winhttp.h>
#include <ctime>
#include <thread>
#include <string_view>
#pragma comment(lib,"winhttp.lib")

namespace updates {
constexpr int current=4000; // major * 1,000,000 + minor * 1,000 + patch
constexpr UINT resultMessage=WM_APP+27;
constexpr wchar_t releases[]=L"https://github.com/qviqliq/PlayerQV/releases/latest";
static bool enabled=true,busy=false,interactive=false;
static int latest=0;
static int seconds(){ return int(time(nullptr)); }

static int parseTag(wstring_view url){
    constexpr wstring_view prefix=L"https://github.com/qviqliq/PlayerQV/releases/tag/";
    if(url.size()<prefix.size()||_wcsnicmp(url.data(),prefix.data(),prefix.size()))return -1;
    url.remove_prefix(prefix.size());
    if(!url.empty()&&url.front()==L'v')url.remove_prefix(1);
    int n=0;
    for(int i=0;i<3;i++){
        size_t digits=0;
        int part=0;
        while(!url.empty()&&url.front()>=L'0'&&url.front()<=L'9'){
            if(++digits>3)return -1;
            part=part*10+(url.front()-L'0');url.remove_prefix(1);
        }
        if(!digits)return -1;
        n=n*1000+part;
        if(i<2){
            if(url.empty()||url.front()!=L'.')return -1;
            url.remove_prefix(1);
        }
    }
    return url.empty()?n:-1;
}
static wstring version(int n){
    return to_wstring(n/1000000)+L"."+to_wstring(n/1000%1000)+L"."+to_wstring(n%1000);
}
static int fetch(){
    struct Handle { HINTERNET h; ~Handle(){if(h)WinHttpCloseHandle(h);} };
    Handle s{WinHttpOpen(L"PlayerQV",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0)};
    if(!s.h||!WinHttpSetTimeouts(s.h,5000,5000,6000,8000))return -1;
    Handle c{WinHttpConnect(s.h,L"github.com",443,0)};
    if(!c.h)return -1;
    Handle q{WinHttpOpenRequest(c.h,L"GET",L"/qviqliq/PlayerQV/releases/latest",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH)};
    DWORD disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES;
    if(!q.h||!WinHttpSetOption(q.h,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable))||
       !WinHttpSendRequest(q.h,nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponse(q.h,nullptr))return -1;
    DWORD code=0,len=sizeof(code);
    if(!WinHttpQueryHeaders(q.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&len,nullptr)||code<300||code>=400)return -1;
    wchar_t location[512]{};len=sizeof(location);
    if(!WinHttpQueryHeaders(q.h,WINHTTP_QUERY_LOCATION,nullptr,location,&len,nullptr))return -1;
    return parseTag(location);
}
static void open(){
    if((INT_PTR)ShellExecuteW(win,L"open",releases,nullptr,nullptr,SW_SHOWNORMAL)<=32)
        notify(L"Не удалось открыть GitHub");
}
static void complete(int n){
    busy=false;
    const bool user=interactive;
    interactive=false;
    if(!user&&!enabled)return;
    if(n<0){
        if(user)notify(L"GitHub недоступен. Повторите позже");
    }else{
        latest=n;
        if(n>current){
            if(user){
                auto msg=L"Доступна версия "+version(n)+L". Установлена "+version(current)+L".\n\nОткрыть страницу релиза на GitHub?";
                if(MessageBoxW(win,msg.c_str(),L"PlayerQV · Обновления",MB_YESNO|MB_ICONINFORMATION)==IDYES)open();
            }else{
                notify(L"Доступна версия "+version(n)+L" · Настройки → Ещё");
                until=GetTickCount()+9000;
            }
        }else if(user)notify(L"Установлена актуальная версия "+version(current));
    }
    actions.push_back(0);
}
static bool due(int now,int last){return last==0||now<last||now-last>=86400;}
static void start(bool user){
    if(preview||(!user&&!enabled))return;
    if(busy){if(user)interactive=true;return;}
    const auto now=seconds();
    if(!user&&!due(now,setting(L"lastUpdateAttempt",0,0,INT_MAX)))return;
    save(L"lastUpdateAttempt",now);
    busy=true;interactive=user;
    try{thread([target=win](){PostMessageW(target,resultMessage,0,fetch());}).detach();}
    catch(...){complete(-1);}
}
static void toggle(){
    enabled=!enabled;save(L"autoUpdates",enabled);
    if(enabled)start(false);
}
}
