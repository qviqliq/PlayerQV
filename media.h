#pragma once
#include <dshow.h>
#include <d3d9.h>
#include <vmr9.h>
#include <wrl/client.h>
#include <algorithm>
#include <string>
#include <vector>
#include <cmath>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <map>
using namespace Microsoft::WRL;
using namespace std;
using namespace Gdiplus;
namespace fs = std::filesystem;
using Filter = ComPtr<IBaseFilter>;
using Pin = ComPtr<IPin>;
using i64 = long long;
static HWND win, screenWnd;
static wstring appFile,lav,config;
static bool locateCodecs(){
    wchar_t path[32768]{};
    DWORD len=GetModuleFileNameW(nullptr,path,32768);
    if(!len||len>=32768)return false;
    appFile=path;
    lav=(fs::path(path).parent_path()/L"codecs").wstring()+L"\\";
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_USER_DIRS);
    AddDllDirectory(lav.c_str());
    for(auto name:{L"LAVSplitter.ax",L"LAVAudio.ax",L"LAVVideo.ax",L"avcodec-lav-63.dll",
         L"avformat-lav-63.dll",L"avutil-lav-61.dll",L"avfilter-lav-12.dll",L"swresample-lav-7.dll",
         L"swscale-lav-10.dll",L"libbluray.dll",L"LAVFilters.Dependencies.manifest"}){
        if(GetFileAttributesW((lav+name).c_str())==INVALID_FILE_ATTRIBUTES)return false;
    }
    return true;
}
static int zoom=100,aspect=0,volume=75,muted=0,rate=100,balance=0;
static wstring lastError;
static map<wstring,HMODULE> modules;
static Filter filterFrom(const wstring &file,const wchar_t* guid){
    auto &m=modules[file];
    if(!m)m=LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if(!m)return {};
    auto make=(HRESULT(WINAPI*)(REFCLSID,REFIID,void**))GetProcAddress(m,"DllGetClassObject");
    CLSID id{};CLSIDFromString(guid,&id);
    ComPtr<IClassFactory> factory;
    Filter r;
    if(make && SUCCEEDED(make(id,IID_PPV_ARGS(&factory))))factory->CreateInstance(nullptr,IID_PPV_ARGS(&r));
    return r;
}
static void freeType(AM_MEDIA_TYPE *t){
    if(!t)return;
    if(t->pbFormat)CoTaskMemFree(t->pbFormat);
    if(t->pUnk)t->pUnk->Release();
    CoTaskMemFree(t);
}
static Pin pin(IBaseFilter* f,PIN_DIRECTION d,GUID type=GUID_NULL,bool any=false){
    ComPtr<IEnumPins> e;
    if(!f||FAILED(f->EnumPins(&e)))return {};
    Pin p;
    while(e->Next(1,p.ReleaseAndGetAddressOf(),nullptr)==S_OK){
        PIN_DIRECTION dir; p->QueryDirection(&dir);
        ComPtr<IPin> peer;
        if(dir!=d||(!any&&SUCCEEDED(p->ConnectedTo(&peer))))continue;
        if(type==GUID_NULL)return p;
        ComPtr<IEnumMediaTypes> types;
        if(FAILED(p->EnumMediaTypes(&types)))continue;
        AM_MEDIA_TYPE* t;
        while(types->Next(1,&t,nullptr)==S_OK){
            bool ok=t->majortype==type;freeType(t);
            if(ok)return p;
        }
    }
    return {};
}
static bool linked(IBaseFilter* f){
    auto p=pin(f,PINDIR_INPUT,GUID_NULL,true);
    Pin other;return p&&SUCCEEDED(p->ConnectedTo(&other));
}
static wstring fromUtf8(const char* s,int n){
    if(n<=0)return {};
    int cp=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,n,nullptr,0)?CP_UTF8:1251;
    wstring r(MultiByteToWideChar(cp,0,s,n,nullptr,0),0);
    MultiByteToWideChar(cp,0,s,n,r.data(),int(r.size()));return r;
}
struct Caption {i64 start,end; wstring line;};
static vector<Caption> caps;
static int offset=0,captionSize=24;
static bool showCaps=true;
static bool subtitles(const wstring& path){
    ifstream f{fs::path(path),ios::binary|ios::ate};
    if(!f||f.tellg()>8*1024*1024)return false;
    f.seekg(0);
    string line;vector<Caption> v;
    while(getline(f,line)){
        int a,b,c,d,e,g,h,j;
        if(sscanf_s(line.c_str(),"%d:%d:%d%*1[,.]%d --> %d:%d:%d%*1[,.]%d",&a,&b,&c,&d,&e,&g,&h,&j)!=8)continue;
        wstring s;
        while(getline(f,line)&&line!=""&&line!="\r"){
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            if(!s.empty())s+=L"\n";
            bool tag=false;
            for(auto ch:fromUtf8(line.data(),int(line.size()))){
                if(ch==L'<')tag=true;
                if(!tag)s+=ch;
                if(ch==L'>')tag=false;
            }
        }
        v.push_back({3600000LL*a+60000LL*b+1000LL*c+d,3600000LL*e+60000LL*g+1000LL*h+j,s});
    }
    if(v.empty())return false;
    sort(v.begin(),v.end(),[](auto&a,auto&b){return a.start<b.start;});
    caps.swap(v);showCaps=true;return true;
}
static wstring caption(i64 pos){
    if(!showCaps||caps.empty())return {};
    pos-=offset;
    auto it=upper_bound(caps.begin(),caps.end(),pos,[](auto t,const Caption& c){return t<c.start;});
    if(it==caps.begin())return {};
    --it;return pos<it->end?it->line:L"";
}
#include "audio.h"
struct Player{
    ComPtr<IGraphBuilder> graph;
    ComPtr<IMediaControl> control;
    ComPtr<IMediaSeeking> seek;
    ComPtr<IMediaEvent> events;
    ComPtr<IBasicAudio> audio;
    ComPtr<IVMRWindowlessControl9> video;
    Filter source,vd,ad,renderer,sub;
    long vw=0,vh=0,arx=0,ary=0;
    bool running=false,hasAudio=false,hasVideo=false;
    i64 duration=0;
    wstring name;
    void close(){
        if(control)control->Stop();
        ShowWindow(screenWnd,SW_HIDE);
        *this=Player{};tone.ready=false; caps.clear();offset=0;
        SetThreadExecutionState(ES_CONTINUOUS);
    }
    void size(){
        if(!video)return;
        RECT rc{};GetClientRect(screenWnd,&rc);
        if(rc.right==0||rc.bottom==0)return;
        double ratio=arx&&ary?double(arx)/ary:double(max(1L,vw))/max(1L,vh);
        if(aspect==1)ratio=16.0/9;
        if(aspect==2)ratio=4.0/3;
        int w=rc.right,h=rc.bottom;
        if(aspect!=3){
            if(w>h*ratio)w=int(h*ratio);
            else h=int(w/ratio);
        }
        int x=(rc.right-w)/2,y=(rc.bottom-h)/2;
        RECT box{x,y,x+w,y+h};
        int cx=int(vw*(1.0-100.0/zoom)*0.5)&~1,cy=int(vh*(1.0-100.0/zoom)*0.5)&~1;
        RECT crop{cx,cy,vw-cx,vh-cy};
        video->SetVideoPosition(vw&&vh?&crop:nullptr,&box);
        InvalidateRect(screenWnd,nullptr,FALSE);
    }
    void mix(){
        if(!audio)return;
        audio->put_Volume(muted||!volume?-10000:long(2000*log10(volume/100.0)));
        audio->put_Balance(balance*100);
    }
    bool speed(int pct){
        if(seek&&FAILED(seek->SetRate(pct/100.0)))return false;
        rate=pct;return true;
    }
    i64 pos(){
        LONGLONG t=0;
        if(seek)seek->GetCurrentPosition(&t);
        return t/10000;
    }
    bool jump(i64 ms){
        if(!seek)return false;
        i64 t=clamp(ms,0LL,max(0LL,duration-1))*10000;
        return SUCCEEDED(seek->SetPositions(&t,AM_SEEKING_AbsolutePositioning,nullptr,AM_SEEKING_NoPositioning));
    }
    bool play(bool on){
        if(!control||FAILED(on?control->Run():control->Pause()))return false;
        running=on;
        SetThreadExecutionState(ES_CONTINUOUS|(on&&hasVideo?ES_DISPLAY_REQUIRED:0));
        return true;
    }
    int poll(){
        if(!events)return 0;
        long code;LONG_PTR a,b;
        while(events->GetEvent(&code,&a,&b,0)==S_OK){
            events->FreeEventParams(code,a,b);
            if(code==EC_COMPLETE&&running)return 1;
            if(code==EC_ERRORABORT)return -1;
            if(code==EC_VIDEO_SIZE_CHANGED&&video){
                video->GetNativeVideoSize(&vw,&vh,&arx,&ary);size();
            }
        }return 0;
    }
    bool join(Pin out,Filter in){
        auto p=pin(in.Get(),PINDIR_INPUT);
        return out&&p&&SUCCEEDED(graph->ConnectDirect(out.Get(),p.Get(),nullptr));
    }
    bool open(const wstring& path){
        close();lastError=L"Файл не открылся";
        if(FAILED(CoCreateInstance(CLSID_FilterGraph,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&graph))))return false;
        source=filterFrom(lav+L"LAVSplitter.ax",L"{B98D13E7-55DB-4385-A33D-09FD1BA26338}");
        if(!source){lastError=L"Не найден LAV Splitter";return false;}
        graph->AddFilter(source.Get(),L"LAV Splitter Source");
        ComPtr<IFileSourceFilter> load;
        if(FAILED(source.As(&load))||FAILED(load->Load(path.c_str(),nullptr)))return false;
        auto vp=pin(source.Get(),PINDIR_OUTPUT,MEDIATYPE_Video);
        auto ap=pin(source.Get(),PINDIR_OUTPUT,MEDIATYPE_Audio);
        if(vp){
            vd=filterFrom(lav+L"LAVVideo.ax",L"{EE30215D-164F-4A92-A4EB-9D4C13390F9F}");
            if(vd)graph->AddFilter(vd.Get(),L"LAV Video");
            if(!join(vp,vd)){lastError=L"Нет видеодекодера";return false;}
            if(FAILED(CoCreateInstance(CLSID_VideoMixingRenderer9,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&renderer)))){lastError=L"Ошибка VMR9";return false;}
            graph->AddFilter(renderer.Get(),L"Video");
            ComPtr<IVMRFilterConfig9> cfg;
            if(FAILED(renderer.As(&cfg))||FAILED(cfg->SetRenderingMode(VMR9Mode_Windowless))||
               FAILED(renderer.As(&video))||FAILED(video->SetVideoClippingWindow(screenWnd))){
                lastError=L"VMR9 недоступен";return false;
            }
            video->SetAspectRatioMode(VMR9ARMode_None);
            video->SetBorderColor(0);
            auto decoded=pin(vd.Get(),PINDIR_OUTPUT);
            const GUID subType={0xe487eb08,0x6b26,0x4be9,{0x9d,0xd3,0x99,0x34,0x34,0xd3,0x13,0xfd}};
            auto sp=pin(source.Get(),PINDIR_OUTPUT,subType);
            if(sp){
                sub=filterFrom(lav+L"VSFilter.dll",L"{9852A670-F845-491B-9BE6-EBD841B8A613}");
                if(sub){
                    graph->AddFilter(sub.Get(),L"Subtitles");
                    if(join(decoded,sub)&&join(sp,sub)&&join(pin(sub.Get(),PINDIR_OUTPUT),renderer))hasVideo=true;
                    if(!hasVideo){graph->RemoveFilter(sub.Get());sub.Reset();}
                }
            }
            if(!hasVideo)hasVideo=join(decoded,renderer);
            if(!hasVideo){lastError=L"Ошибка вывода видео";return false;}
            video->GetNativeVideoSize(&vw,&vh,&arx,&ary);
            size();
        }
        if(ap){
            ad=filterFrom(lav+L"LAVAudio.ax",L"{E8E73B6B-4CB3-44A4-BE99-4F7BCB96E491}");
            if(ad)graph->AddFilter(ad.Get(),L"LAV Audio");
            
            if(join(ap,ad)){
                
                auto out=pin(ad.Get(),PINDIR_OUTPUT);
                auto fx=insertTone(graph.Get(),out);
                for(auto id:{CLSID_DSoundRender,CLSID_AudioRender}){
                    Filter audioOut;
                    auto hr=CoCreateInstance(id,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&audioOut));
                    
                    if(!audioOut)continue;
                    graph->AddFilter(audioOut.Get(),L"Audio output");
                    auto audioIn=pin(audioOut.Get(),PINDIR_INPUT);
                    if(out&&audioIn){
                        hr=graph->Connect(out.Get(),audioIn.Get());
                        
                        if(SUCCEEDED(hr)){hasAudio=true;break;}
                    }
                    graph->RemoveFilter(audioOut.Get());
                }
                if(!hasAudio&&fx){
                    graph->RemoveFilter(fx.Get());tone.ready=false;out=pin(ad.Get(),PINDIR_OUTPUT);
                }
                if(!hasAudio&&out){auto hr=graph->Render(out.Get());hasAudio=SUCCEEDED(hr);}
            }
        }
        if(!hasVideo&&!hasAudio){lastError=L"Нет звука или видео";return false;}
        graph.As(&audio);graph.As(&seek);graph.As(&control);graph.As(&events);
        if(!control||!seek)return false;
        LONGLONG dur=0;seek->GetDuration(&dur);duration=dur/10000;
        if(hasVideo&&path.find(L"://")==wstring::npos&&!sub)subtitles(fs::path(path).replace_extension(L".srt").wstring());
        mix();if(rate!=100&&!speed(rate))rate=100;
        if(!play(true)){lastError=L"Ошибка запуска";return false;}
        name=path;ShowWindow(screenWnd,hasVideo?SW_SHOWNA:SW_HIDE);
        lastError.clear();return true;
    }
    wstring track(DWORD group,bool next){
        ComPtr<IAMStreamSelect> sel;
        if(!source||FAILED(source.As(&sel)))return L"—";
        DWORD n=0;sel->Count(&n);
        vector<int> ids;int cur=-1;wstring title;
        for(DWORD i=0;i<n;i++){
            DWORD flags=0,g=0;WCHAR* text=nullptr;
            if(SUCCEEDED(sel->Info(i,nullptr,&flags,nullptr,&g,&text,nullptr,nullptr))&&g==group){
                if(flags){cur=int(ids.size());if(text)title=text;}
                ids.push_back(i);
            }
            CoTaskMemFree(text);
        }
        if(ids.empty())return L"—";
        if(next){
            if(FAILED(sel->Enable(ids[(cur+1)%ids.size()],AMSTREAMSELECTENABLE_ENABLE)))return L"Ошибка смены дорожки";
            return track(group,false);
        }
        return to_wstring(cur+1)+L"/"+to_wstring(ids.size())+L"  "+title;
    }
    bool snapshot(const wstring& path){
        BYTE *bits=nullptr;
        if(!video||FAILED(video->GetCurrentImage(&bits))||!bits)return false;
        auto header=(BITMAPINFOHEADER*)bits;
        Bitmap frame((BITMAPINFO*)bits,bits+header->biSize);
        CLSID png;CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}",&png);
        bool ok=frame.Save(path.c_str(),&png)==Ok;CoTaskMemFree(bits);return ok;
    }
} player;






