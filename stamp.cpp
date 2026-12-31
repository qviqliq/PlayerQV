#define UNICODE
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <gdiplus.h>
#include <fstream>
#include <vector>
using namespace Gdiplus;
static std::vector<unsigned char> blocks[5];
#pragma pack(push,2)
struct ImageEntry{BYTE w,h,colors,pad; WORD planes,bpp;DWORD len;WORD id;};
struct Group{WORD reserved,type,count;ImageEntry entries[5];};
#pragma pack(pop)
static bool iconResource(HANDLE update,ImageEntry& e,int id,int n){
    Bitmap im(n,n,PixelFormat32bppARGB);
    {
        Bitmap src(L"mark.png");
        if(src.GetLastStatus()!=Ok)return false;
        Graphics g(&im);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.DrawImage(&src,Rect(0,0,n,n),0,0,src.GetWidth(),src.GetHeight(),UnitPixel);
    }
    CLSID png{};CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}",&png);
    IStream* stream=nullptr;
    if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)))return false;
    HGLOBAL data{};STATSTG st{};
    bool ok=im.Save(stream,&png)==Ok&&SUCCEEDED(GetHGlobalFromStream(stream,&data))&&SUCCEEDED(stream->Stat(&st,STATFLAG_NONAME));
    if(ok){
        e={BYTE(n),BYTE(n),0,0,1,32,st.cbSize.LowPart,WORD(id)};
        void* bytes=GlobalLock(data);
        ok=bytes&&UpdateResourceW(update,RT_ICON,MAKEINTRESOURCE(id),0x409,bytes,e.len);
        if(ok)blocks[id-1].assign((BYTE*)bytes,(BYTE*)bytes+e.len);
        GlobalUnlock(data);
    }
    stream->Release();return ok;
}
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;
    auto update=BeginUpdateResourceW(argv[1],FALSE);if(!update)return 2;
    GdiplusStartupInput input;ULONG_PTR tok;GdiplusStartup(&tok,&input,nullptr);
    Group group{0,1,5};int sizes[]={16,32,48,64,256};bool ok=true;
    for(int i=0;i<5;i++)ok=ok&&iconResource(update,group.entries[i],1+i,sizes[i]);
    ok=ok&&UpdateResourceW(update,RT_GROUP_ICON,MAKEINTRESOURCE(1),0x409,&group,sizeof(group));
    auto res=FindResourceW(nullptr,MAKEINTRESOURCE(1),RT_VERSION);
    ok=ok&&res&&UpdateResourceW(update,RT_VERSION,MAKEINTRESOURCE(1),0x409,LockResource(LoadResource(nullptr,res)),SizeofResource(nullptr,res));
    GdiplusShutdown(tok);
    if(!EndUpdateResourceW(update,!ok)||!ok)return 3;
    std::ofstream ico("out/PlayerQV.ico",std::ios::binary);
    ico.write((const char*)&group,6);
    DWORD offset=6+16*5;
    for(auto& e:group.entries){
        ico.write((const char*)&e,12);
        ico.write((const char*)&offset,4);offset+=e.len;
    }
    for(auto& bytes:blocks)ico.write((const char*)bytes.data(),bytes.size());
    return ico?0:4;
}
