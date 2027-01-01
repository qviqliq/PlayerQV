#define _CRT_RAND_S
#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <ocidl.h>
#include <olectl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include "media.h"

#include "out/art.h"
#include <windowsx.h>
#include <deque>
#include <memory>
#define API extern "C" int
static ULONG_PTR token;
static HICON icon;
static HICON appIcon(){
    return (HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),IMAGE_ICON,64,64,0);
}
static int dragOrigin=0,dragRate=100,displayRate=100,hoverX=-1,focused=0;
static bool movedRate=false;
static int startMark=-1;
static int W=1080,H=680,panel=0,current=-1,firstAdded=0,over=0,drag=0,slider=0;
static bool bench=false,full=false,top=false,hidden=false,preview=false,wasMax=false;
static RECT old{};
static float scale=1;
static vector<wstring> files;
static deque<int> actions;
static DWORD lastMove,until;
static wstring toast,prevCap;
static HWND subtitleWnd;
static unique_ptr<Bitmap> artImg,buffer;
static unique_ptr<Graphics> dc;
static ComPtr<IStream> artStream;
static Color bg(255,10,13,24),white(255,244,247,255),pale(255,167,178,205),hot(255,103,221,255);
struct Hit {int id,x,y,w,h;};
static vector<Hit> hits;
static int hit(int x,int y){
    for(auto &a:hits)if(x>=a.x&&x<a.x+a.w&&y>=a.y&&y<a.y+a.h)return a.id;
    return 0;
}
static void notify(const wstring& s){toast=s;until=GetTickCount()+2100;}
static wstring timeStr(i64 ms){
    int t=int(ms/1000);wchar_t out[40];
    if(t>=3600)swprintf_s(out,L"%d:%02d:%02d",t/3600,t/60%60,t%60);
    else swprintf_s(out,L"%02d:%02d",t/60,t%60);
    return out;
}
static wstring leaf(wstring s){
    if(s.find(L"://")!=wstring::npos)return L"Сетевой поток";
    return fs::path(s).filename().wstring();
}
static void box(int x,int y,int w,int h,Color color,int radius=0){
    if(w<1||h<1)return;
    SolidBrush b(color);
    if(!radius){dc->FillRectangle(&b,x,y,w,h);return;}
    int d=min({2*radius,w,h});
    GraphicsPath p;p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
    p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
    dc->FillPath(&b,&p);
}
static void label(wstring s,int x,int y,int w,int h,int size,Color c,int align=0,int weight=0){
    Font f(weight==2?L"Segoe MDL2 Assets":weight==1?L"Segoe UI Semibold":L"Segoe UI",float(size),FontStyleRegular,UnitPixel);
    StringFormat fmt;
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    fmt.SetAlignment(StringAlignment(align));fmt.SetLineAlignment(StringAlignmentCenter);
    SolidBrush b(c);
    dc->DrawString(s.c_str(),-1,&f,RectF(float(x),float(y),float(w),float(h)),&fmt,&b);
}
static void glyph(int code,int x,int y,int w,int h,int sz,Color c){
    label(wstring(1,wchar_t(code)),x,y,w,h,sz,c,1,2);
}
#include "skin.h"
static int setting(const wchar_t*,int,int,int);
static void save(const wchar_t*,int);
static fs::path selectedArt;
static void chooseWallpaper(){
    const auto dir=fs::path(appFile).parent_path()/L"wallpapers";
    const int last=setting(L"lastWallpaper",-1,-1,99);
    vector<int> ids;
    auto path=[&](int n){return dir/(to_wstring(100+n).substr(1)+L".jpg");};
    for(int n=0;n<100;++n){
        if(GetFileAttributesW(path(n).c_str())!=INVALID_FILE_ATTRIBUTES)ids.push_back(n);
    }
    if(ids.empty())return;
    if(ids.size()>1)ids.erase(remove(ids.begin(),ids.end(),last),ids.end());
    unsigned int random=0;
    if(rand_s(&random))random=GetTickCount();
    const int id=ids[random%ids.size()];
    selectedArt=path(id);
    save(L"lastWallpaper",id);
}
static void beginFrame(int which){
    panel=which;
    hits.clear();
    bool clean=hidden&&!panel;
    int w=W-(panel?320:0),h=clean?H:H-166;
    if(!buffer||buffer->GetWidth()!=UINT(ceil(W*scale))||buffer->GetHeight()!=UINT(ceil(H*scale)))
        buffer.reset(new Bitmap(int(ceil(W*scale)),int(ceil(H*scale)),PixelFormat32bppPARGB));
    dc.reset(Graphics::FromImage(buffer.get()));dc->ScaleTransform(scale,scale);
    dc->SetSmoothingMode(SmoothingModeAntiAlias);dc->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    dc->Clear(bg);
    if(player.hasVideo){
        artImg.reset();
        int sw=int(w*scale),sh=int(h*scale),sy=clean?0:int(56*scale);
        RECT r{};GetWindowRect(screenWnd,&r);MapWindowPoints(nullptr,win,(POINT*)&r,2);
        if(r.right!=sw||r.top!=sy||r.bottom!=sy+sh){
            MoveWindow(screenWnd,0,sy,sw,sh,TRUE);player.size();
        }
    }else{
        if(!artImg&&!selectedArt.empty()){
            artImg.reset(Bitmap::FromFile(selectedArt.c_str()));
            if(!artImg||artImg->GetLastStatus()!=Ok||!artImg->GetWidth()||!artImg->GetHeight()){
                artImg.reset();selectedArt.clear();
            }
        }
        if(!artImg){LARGE_INTEGER z{};artStream->Seek(z,STREAM_SEEK_SET,nullptr);artImg.reset(Bitmap::FromStream(artStream.Get()));}
        bool idle=player.name.empty();
        float bh=idle?float(H):float(H-110);
        float iw=float(artImg->GetWidth()),ih=float(artImg->GetHeight());
        float k=bh/ih;
        dc->SetSmoothingMode(SmoothingModeNone);
        if(!selectedArt.empty()){
            k=max(k,w/iw);
            dc->SetInterpolationMode(InterpolationModeHighQualityBilinear);
            dc->DrawImage(artImg.get(),RectF(0.f,0.f,float(w),bh),(iw-w/k)*.5f,(ih-bh/k)*.5f,w/k,bh/k,UnitPixel);
            dc->SetInterpolationMode(InterpolationModeBilinear);
        }else if(w>iw*k){
            // Keep the portal circular on ultrawide displays.
            float core=iw*.42f,out=ceil(core*k);
            float l=ceil((w-out)*.5f),m=(iw-core)*.5f;
            dc->DrawImage(artImg.get(),RectF(0,0,l,bh),0,0,m,ih,UnitPixel);
            dc->DrawImage(artImg.get(),RectF(l,0,out,bh),m,0,core,ih,UnitPixel);
            dc->DrawImage(artImg.get(),RectF(l+out,0,w-l-out,bh),m+core,0,m,ih,UnitPixel);
        }else{
            dc->DrawImage(artImg.get(),RectF(0.f,0.f,float(w),bh),(iw-w/k)*.5f,0,w/k,ih,UnitPixel);
        }
        LinearGradientBrush shade(Point(0,0),Point(0,100),Color(206,5,8,22),Color(0,5,8,22));
        shade.SetWrapMode(WrapModeTileFlipXY);
        dc->FillRectangle(&shade,0,0,w,100);
        int edge=int(bh)-185;
        LinearGradientBrush surf(Point(0,edge),Point(0,int(bh)),Color(0,7,11,23),idle?Color(230,7,11,23):bg);
        surf.SetWrapMode(WrapModeTileFlipXY);
        dc->FillRectangle(&surf,0,edge,w,185);
        dc->SetSmoothingMode(SmoothingModeAntiAlias);
    }
}
static void saveUI(const wchar_t *path){
    CLSID png;CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}",&png);
    buffer->Save(path,&png);
}
static void updateCaption(){
    wstring text=caption(player.pos());
    if(!player.hasVideo||text.empty()||IsIconic(win)||!IsWindowVisible(win)){
        ShowWindow(subtitleWnd,SW_HIDE);prevCap.clear();return;
    }
    RECT r;GetWindowRect(screenWnd,&r);
    int h=int(captionSize*scale*3.6);
    SetWindowPos(subtitleWnd,HWND_TOP,r.left,r.bottom-h-12,r.right-r.left,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    if(prevCap!=text){prevCap=text;InvalidateRect(subtitleWnd,nullptr,TRUE);}
}
static const map<int,wstring> hints={
    {1,L"Открыть файл   Ctrl+O"},{3,L"Старт / пауза   Пробел"},{4,L"Предыдущий   P"},{5,L"Следующий   N"},{6,L"Назад   ←"},{7,L"Вперёд   →"},
    {8,L"Звук   M"},{12,L"Режим повтора   R"},{13,L"Полный экран   F"},{14,L"Очередь   Q"},{15,L"Настройки   S"},
    {65,L"Скорость   ·   потяни вбок или нажми X"},{62,L"Сохранить очередь   Ctrl+S"},{19,L"Добавить файлы"},{28,L"Отметить A / B / сбросить   B"},{29,L"Очистить очередь"}};
#include "render.h"
static int setting(const wchar_t* key,int fallback,int low,int high){
    return clamp(int(GetPrivateProfileIntW(L"player",key,fallback,config.c_str())),low,high);
}
static void save(const wchar_t* key,int n){
    if(!preview)WritePrivateProfileStringW(L"player",key,to_wstring(n).c_str(),config.c_str());
}
#include "dialog.h"
#include "updates.h"
static wstring bookmark(){
    return L"pos_"+to_wstring(hash<wstring>{}(player.name));
}
static void remember(){
    if(!player.name.empty()&&setting(L"resume",1,0,1)&&player.name.find(L"://")==wstring::npos)
        save(bookmark().c_str(),int(player.pos()));
}
#include "playlist.h"
static int browse(bool sub){
    vector<wchar_t> buf(65536);
    OPENFILENAMEW o{sizeof(o)};o.hwndOwner=win;o.lpstrFile=buf.data();o.nMaxFile=DWORD(buf.size());
    o.lpstrFilter=sub?L"SubRip\0*.srt\0\0":L"Видео и аудио\0*.mkv;*.mp4;*.m4v;*.avi;*.mov;*.webm;*.wmv;*.flv;*.ts;*.m2ts;*.mpg;*.mpeg;*.mxf;*.vob;*.3gp;*.mp3;*.m4a;*.aac;*.opus;*.ogg;*.flac;*.alac;*.ape;*.wma;*.wav;*.ac3;*.aiff;*.mka;*.m3u;*.m3u8\0Все файлы\0*.*\0\0";
    o.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|(sub?0:OFN_ALLOWMULTISELECT);
    if(!GetOpenFileNameW(&o))return -1;
    wstring path=buf.data();
    if(sub){notify(subtitles(path)?L"Субтитры загружены":L"Не удалось прочитать SRT");return 0;}
    int index=int(files.size());
    auto next=buf.data()+path.size()+1;
    if(!*next&&index<9999)importPath(path);
    else while(*next&&files.size()<9999){importPath(path+L"\\"+next);next+=wcslen(next)+1;}
    return files.size()>index?index:-1;
}
static int pasteLink(){
    wstring s;
    if(OpenClipboard(win)){
        HANDLE data=GetClipboardData(CF_UNICODETEXT);
        if(data){
            auto p=(const wchar_t*)GlobalLock(data);
            if(p)s=p;
            GlobalUnlock(data);
        }
        CloseClipboard();
    }
    if((s.rfind(L"https://",0)&&s.rfind(L"http://",0))||s.size()>4096||s.find_first_of(L" \r\n\t\"")!=wstring::npos||files.size()>=9999){
        notify(L"Скопируй прямую HTTP(S)-ссылку и нажми ещё раз");return -1;
    }
    if(qvui::show(win,L"Сетевой поток",L"Открыть ссылку из буфера обмена?\n\n"+s.substr(0,240),L"Открыть поток",MB_OKCANCEL)!=IDOK)return -1;
    files.push_back(s);return int(files.size())-1;
}
static void fullscreen(){
    if(!full){
        wasMax=IsZoomed(win);if(wasMax)ShowWindow(win,SW_RESTORE);
        GetWindowRect(win,&old);
        MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&m);
        auto r=m.rcMonitor;full=true;
        SetWindowPos(win,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
    }else{
        full=false;hidden=false;
        SetWindowPos(win,nullptr,old.left,old.top,old.right-old.left,old.bottom-old.top,SWP_NOZORDER|SWP_FRAMECHANGED);
        if(wasMax)ShowWindow(win,SW_MAXIMIZE);
    }
    lastMove=GetTickCount();
}
static void grab(){
    wchar_t path[2048]=L"Frame.png";
    OPENFILENAMEW o{sizeof(o)};o.hwndOwner=win;o.lpstrFile=path;o.nMaxFile=2048;
    o.lpstrFilter=L"PNG\0*.png\0\0";o.lpstrDefExt=L"png";o.Flags=OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT;
    if(!player.hasVideo)notify(L"Открой видео");
    else if(GetSaveFileNameW(&o))notify(player.snapshot(path)?L"Кадр сохранён":L"Ошибка сохранения");
}
#include "tools.h"
#include "association.h"
static int keyEvent(int k){
    switch(k){
    case 'O':return GetKeyState(VK_SHIFT)<0?63:1;case 'V':return GetKeyState(VK_CONTROL)<0?2:52;
    case VK_SPACE:case 'K':case VK_MEDIA_PLAY_PAUSE:return 3;
    case 'P':case VK_MEDIA_PREV_TRACK:return 4;case 'N':case VK_MEDIA_NEXT_TRACK:return 5;
    case VK_LEFT:return 6;case VK_RIGHT:return 7;case 'M':return 8;case VK_UP:return 9;case VK_DOWN:return 10;
    case 'X':return 11;case 'R':return 12;case 'F':case VK_RETURN:case VK_F11:return 13;
    case 'Q':return 14;case 'S':return GetKeyState(VK_CONTROL)<0?62:15;case VK_ESCAPE:return 25;case VK_MEDIA_STOP:return 26;
    case 'G':return 48;case VK_F1:return 56;case 'C':return 27;case 'B':return 28;case 'A':return 35;case 'T':return 38;case 'L':return 39;
    case VK_OEM_4:return 44;case VK_OEM_6:return 42;
    }return 0;
}
static void updateSlider(int x){
    if(drag==65){
        int delta=x-dragOrigin;
        if(abs(delta)>3)movedRate=true;
        int newRate=clamp(dragRate+int(round(delta/9.))*5,50,200);
        if(newRate!=displayRate){displayRate=newRate;actions.push_back(0);}return;
    }
    for(auto a:hits)if(a.id==drag){
        slider=clamp((x-a.x)*10000/a.w,0,10000);
        actions.push_back(drag==20?24:drag);break;
    }
}
static void cancelGesture(){
    drag=0;over=0;hoverX=-1;ReleaseCapture();actions.push_back(0);
}
static bool focusKey(int k){
    if(k==VK_ESCAPE&&drag){cancelGesture();return true;}
    if(k==VK_ESCAPE)focused=0;
    if(k==VK_TAB){
        if(hidden)hidden=false;
        lastMove=GetTickCount();
        vector<int> ids;
        for(auto a:hits)if(a.id!=20&&a.id!=21)ids.push_back(a.id);
        int count=int(ids.size());if(!count){actions.push_back(0);return true;}
        auto f=find(ids.begin(),ids.end(),focused);bool back=GetKeyState(VK_SHIFT)<0;
        int i=(f==ids.end()?(back?0:-1):int(f-ids.begin()));
        focused=ids[(i+count+(back?-1:1))%count];actions.push_back(0);return true;
    }
    if(focused==65&&(k==VK_LEFT||k==VK_RIGHT)){
        displayRate=clamp(rate+(k==VK_LEFT?-5:5),50,200);actions.push_back(65);return true;
    }
    if(focused&&(k==VK_RETURN||k==VK_SPACE)){
        for(auto a:hits)if(a.id==focused){actions.push_back(focused==65?11:focused);return true;}
    }
    return false;
}
static LRESULT CALLBACK childProc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    switch(m){
    case WM_ERASEBKGND:return 1;
    case WM_NCHITTEST:return HTTRANSPARENT;
    case WM_PAINT:{
        PAINTSTRUCT ps{};HDC d=BeginPaint(h,&ps);
        if(h==screenWnd&&player.video){
            RECT rc{};GetClientRect(h,&rc);
            RECT box{};player.video->GetVideoPosition(nullptr,&box);
            int s=SaveDC(d);ExcludeClipRect(d,box.left,box.top,box.right,box.bottom);
            FillRect(d,&rc,(HBRUSH)GetStockObject(BLACK_BRUSH));RestoreDC(d,s);
            player.video->RepaintVideo(h,d);
        }else{
            RECT r;GetClientRect(h,&r);FillRect(d,&r,(HBRUSH)GetStockObject(BLACK_BRUSH));
            SetBkMode(d,TRANSPARENT);SetTextColor(d,RGB(255,255,255));
            HFONT f=CreateFontW(-int(captionSize*scale),0,0,0,600,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
            auto oldFont=SelectObject(d,f);RECT t=r;
            DrawTextW(d,prevCap.c_str(),-1,&t,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);
            r.top=max(0L,r.bottom-t.bottom);
            DrawTextW(d,prevCap.c_str(),-1,&r,DT_CENTER|DT_WORDBREAK|DT_NOPREFIX);
            SelectObject(d,oldFont);DeleteObject(f);
        }
        EndPaint(h,&ps);return 0;}
    }return DefWindowProcW(h,m,wp,lp);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    int x=int(GET_X_LPARAM(lp)/scale),y=int(GET_Y_LPARAM(lp)/scale);
    switch(m){
    case WM_CLOSE:actions.push_back(-1);return 0;
    case WM_ERASEBKGND:return 1;
    // PlayerQV draws its own header. Both forms of WM_NCCALCSIZE use the full window.
    case WM_NCCALCSIZE:return 0;
    case WM_NCACTIVATE:return DefWindowProcW(h,m,wp,-1);
    case WM_NCLBUTTONDBLCLK:
        if(wp==HTCAPTION&&!full){ShowWindow(h,IsZoomed(h)?SW_RESTORE:SW_MAXIMIZE);return 0;}
        break;
    case WM_GETMINMAXINFO:{
        auto mi=(MINMAXINFO*)lp;
        mi->ptMinTrackSize={LONG(ceil(850*scale)),LONG(ceil(590*scale))};
        MONITORINFO info{sizeof(info)};GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&info);
        auto r=info.rcWork;auto a=info.rcMonitor;
        mi->ptMaxPosition={r.left-a.left,r.top-a.top};mi->ptMaxSize={r.right-r.left,r.bottom-r.top};return 0;}
    case WM_NCHITTEST:{
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&p);x=int(p.x/scale);y=int(p.y/scale);
        if(!full&&!IsZoomed(h)){
            if(y<5)return x<8?HTTOPLEFT:x>W-8?HTTOPRIGHT:HTTOP;
            if(y>=H-5)return x<8?HTBOTTOMLEFT:x>W-8?HTBOTTOMRIGHT:HTBOTTOM;
            if(x<5)return HTLEFT;if(x>=W-5)return HTRIGHT;
        }
        if(!full&&y<56&&!hit(x,y))return HTCAPTION;
        return HTCLIENT;}
    case WM_PAINT:{
        PAINTSTRUCT ps;auto d=BeginPaint(h,&ps);
        if(buffer&&!dc){
            Graphics g(d);auto r=ps.rcPaint;
            Rect part(r.left,r.top,r.right-r.left,r.bottom-r.top);
            g.DrawImage(buffer.get(),part,part.X,part.Y,part.Width,part.Height,UnitPixel);
        }
        EndPaint(h,&ps);return 0;}
    case WM_SIZE:if(wp!=SIZE_MINIMIZED){
        W=max(1,int(LOWORD(lp)/scale));H=max(1,int(HIWORD(lp)/scale));actions.push_back(0);
    }else ShowWindow(subtitleWnd,SW_HIDE);return 0;
    case WM_MOVE:if(subtitleWnd)updateCaption();return 0;
    case WM_APPCOMMAND:{
        int id=GET_APPCOMMAND_LPARAM(lp);
        if(id==APPCOMMAND_MEDIA_NEXTTRACK)actions.push_back(5);
        else if(id==APPCOMMAND_MEDIA_PREVIOUSTRACK)actions.push_back(4);
        else if(id==APPCOMMAND_MEDIA_PLAY_PAUSE)actions.push_back(3);
        else if(id==APPCOMMAND_MEDIA_STOP)actions.push_back(26);
        else break;
        return TRUE;}
    case WM_KEYDOWN:{if(focusKey(int(wp)))return 0;int e=keyEvent(int(wp));if(e)actions.push_back(e);return 0;}
    case WM_LBUTTONDOWN:{
        lastMove=GetTickCount();focused=0;int id=hit(x,y);
        if(id==65){
            drag=65;dragOrigin=x;displayRate=dragRate=rate;movedRate=false;
            SetCapture(h);actions.push_back(0);
        }else if(id==20||id==21){
            drag=id;hoverX=x;SetCapture(h);updateSlider(x);
        }
        else if(id)actions.push_back(id);
        else if(y>=56&&y<H-110&&(!panel||x<W-320)&&player.control)actions.push_back(3);
        else if(hidden)actions.push_back(3);
        return 0;}
    case WM_LBUTTONDBLCLK:if(player.control&&!hit(x,y)&&(!panel||x<W-320)){actions.push_back(3);actions.push_back(13);}return 0;
    case WM_LBUTTONUP:if(drag){
        int target=drag;updateSlider(x);drag=0;ReleaseCapture();hoverX=x;over=hit(x,y);
        if(target==20)actions.push_back(20);
        if(target==65)actions.push_back(movedRate?65:11);
    }return 0;
    case WM_CAPTURECHANGED:if(drag){drag=0;actions.push_back(0);}return 0;
    case WM_MOUSELEAVE:if(!drag){hoverX=-1;over=0;actions.push_back(0);}return 0;
    case WM_RBUTTONUP:actions.push_back(15);return 0;
    case WM_MOUSEWHEEL:{
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&p);bool up=GET_WHEEL_DELTA_WPARAM(wp)>0;
        if(hit(int(p.x/scale),int(p.y/scale))==65){
            displayRate=clamp(rate+(up?5:-5),50,200);
            actions.push_back(65);return 0;
        }
        actions.push_back(panel==1&&p.x/scale>=W-320?(up?53:54):(up?9:10));return 0;}
    case WM_MOUSEMOVE:{
        lastMove=GetTickCount();
        if(hidden){hidden=false;actions.push_back(0);}
        int id=hit(x,y);
        if(hoverX<0){TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}
        if(!drag&&id==20&&over==20&&hoverX!=x)actions.push_back(24);
        hoverX=x;
        if(id!=over){over=id;actions.push_back(0);}
        if(drag)updateSlider(x);
        if(id)SetCursor(LoadCursorW(nullptr,IDC_HAND));return 0;}
    case WM_DROPFILES:{
        HDROP drop=(HDROP)wp;firstAdded=int(files.size());int n=DragQueryFileW(drop,0xffffffff,nullptr,0);
        for(int i=0;i<n&&files.size()<9999;i++){
            wchar_t path[32768];DragQueryFileW(drop,i,path,32768);
            if(!_wcsicmp(fs::path(path).extension().c_str(),L".srt")){
                notify(subtitles(path)?L"SRT загружены":L"Ошибка SRT");actions.push_back(0);
            }else importPath(path);
        }
        DragFinish(drop);actions.push_back(int(files.size())>firstAdded?23:0);return 0;}
    case updates::resultMessage:updates::complete(int(lp));return 0;
    case WM_TIMER:{
        if(wp==2){updates::start(false);return 0;}
        pollGif();if(hidden)updateCaption();
        auto now=GetTickCount();
        if(bench&&now-lastMove>6500){actions.push_back(-1);return 0;}
        if(!toast.empty()&&int(now-until)>=0){toast.clear();actions.push_back(0);}
        if(full&&player.hasVideo&&player.running&&!panel&&!hidden&&!drag&&now-lastMove>2600){hidden=true;actions.push_back(0);}
        int end=player.poll();
        if(end==1){if(drag)cancelGesture();actions.push_back(22);}
        else if(end<0){player.play(false);notify(L"Ошибка воспроизведения");actions.push_back(0);}
        else if(player.running)actions.push_back(24);
        return 0;}
    }
    return DefWindowProcW(h,m,wp,lp);
}


API qv_init(){
    SetProcessDPIAware();CoInitialize(nullptr);
    GdiplusStartupInput si;GdiplusStartup(&token,&si,nullptr);
    CreateStreamOnHGlobal(nullptr,TRUE,&artStream);
    artStream->Write(art,sizeof(art),nullptr);
    LARGE_INTEGER z{};artStream->Seek(z,STREAM_SEEK_SET,nullptr);
    wchar_t dir[MAX_PATH]{};
    if(!locateCodecs()){
        qvui::show(nullptr,L"Не найдены кодеки",L"В папке codecs не хватает компонентов. Запусти установщик PlayerQV повторно, чтобы восстановить файлы.");
        artStream.Reset();GdiplusShutdown(token);CoUninitialize();return -1;
    }
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    for(int i=1;i<argc;i++){
        #ifdef PLAYERQV_TEST
        if(wstring(argv[i])==L"--small"){W=850;H=590;continue;}
        if(wstring(argv[i])==L"--wide"){W=1480;H=640;continue;}
        if(wstring(argv[i])==L"--preview"){preview=true;continue;}
        if(wstring(argv[i])==L"--bench"){bench=true;preview=true;continue;}
        #endif
        auto attr=GetFileAttributesW(argv[i]);
        if(attr!=INVALID_FILE_ATTRIBUTES){
            importPath(fs::absolute(argv[i]));
        }
    }LocalFree(argv);
    SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir);
    config=preview?L".\\preview.ini":wstring(dir)+L"\\PlayerQV.ini";
    chooseWallpaper();
    volume=setting(L"volume",75,0,100);aspect=setting(L"aspect",0,0,3);
    captionSize=setting(L"size",24,18,40);balance=setting(L"balance",0,-50,50);
    HINSTANCE app=GetModuleHandle(nullptr);
    WNDCLASSW c{};c.hInstance=app;c.lpfnWndProc=proc;c.lpszClassName=L"PlayerQV";c.style=CS_DBLCLKS;
    c.hCursor=LoadCursor(nullptr,IDC_ARROW);icon=appIcon();c.hIcon=icon;
    RegisterClassW(&c);c.lpfnWndProc=childProc;c.lpszClassName=L"PlayerQVView";RegisterClassW(&c);
    RECT wa;SystemParametersInfoW(SPI_GETWORKAREA,0,&wa,0);
    int sw=wa.right-wa.left,sh=wa.bottom-wa.top;
    if(!preview)scale=min({GetDpiForSystem()/96.f,sw/900.f,sh/630.f});
    int w=preview?W:min(int(W*scale),sw-24),h=preview?H:min(int(H*scale),sh-24);
    constexpr DWORD frame=WS_POPUP|WS_CLIPCHILDREN|WS_THICKFRAME|WS_SYSMENU|WS_MINIMIZEBOX|WS_MAXIMIZEBOX;
    win=CreateWindowExW(WS_EX_APPWINDOW|WS_EX_ACCEPTFILES,L"PlayerQV",L"PlayerQV",frame,
        wa.left+(sw-w)/2,wa.top+(sh-h)/2,w,h,nullptr,nullptr,app,nullptr);
    if(!win)return -1;
    int dark=1;DwmSetWindowAttribute(win,20,&dark,sizeof(dark));
    screenWnd=CreateWindowW(L"PlayerQVView",L"",WS_CHILD,0,56,W,H-166,win,nullptr,app,nullptr);
    subtitleWnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"PlayerQVView",L"",WS_POPUP,0,0,1,1,win,nullptr,app,nullptr);
    SetLayeredWindowAttributes(subtitleWnd,0,255,LWA_COLORKEY);
    if(!preview)ShowWindow(win,SW_SHOW);
    lastMove=GetTickCount();SetTimer(win,1,200,nullptr);
    updates::enabled=setting(L"autoUpdates",1,0,1)!=0;
    if(!preview){SetTimer(win,2,3600000,nullptr);updates::start(false);}
    return int(files.size());
}
API qv_event(){
    #ifdef PLAYERQV_TEST
    if(preview&&!bench){
        static int step=0;
        switch(step++){
        case 0:{
            RECT outer{},client{};
            GetWindowRect(win,&outer);GetClientRect(win,&client);
            POINT topLeft{};ClientToScreen(win,&topLeft);
            auto zone=[&](int x,int y){return SendMessageW(win,WM_NCHITTEST,0,MAKELPARAM(outer.left+x,outer.top+y));};
            bool single=!(GetWindowLongPtrW(win,GWL_STYLE)&WS_CAPTION)&&
                topLeft.x==outer.left&&topLeft.y==outer.top&&client.right==outer.right-outer.left&&client.bottom==outer.bottom-outer.top;
            bool dragOK=zone(192,32)==HTCAPTION&&zone(W-27,26)==HTCLIENT;
            bool edges=zone(0,0)==HTTOPLEFT&&zone(W-1,H-1)==HTBOTTOMRIGHT&&zone(0,H/2)==HTLEFT;
            ofstream("window.txt")<<single<<" "<<dragOK<<" "<<edges;
            saveUI(L"home.png");return 15;}
        case 1:saveUI(L"settings.png");return 52;
        case 2:saveUI(L"captions.png");return 55;

        case 3:saveUI(L"more.png");return 51;

        case 4:saveUI(L"audio.png");return 14;
        case 5:saveUI(L"queue.png");return 25;
        case 6:if(files.empty())return -1;Sleep(400);SendMessageW(win,WM_KEYDOWN,VK_RIGHT,0);return actions.back();
        case 7:Sleep(200);player.snapshot(L"capture.png");SendMessageW(win,WM_LBUTTONDOWN,0,MAKELPARAM(W/2,H-46));return actions.back();
        case 8:return 46;
        case 9:return 47;
        case 10:{
            auto t=find_if(hits.begin(),hits.end(),[](const Hit& a){return a.id==65;});
            if(t==hits.end())return -1;
            SendMessageW(win,WM_LBUTTONDOWN,0,MAKELPARAM(t->x+30,H-46));
            SendMessageW(win,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(t->x+75,H-46));
            return 0;}
        case 11:saveUI(L"dial.png");SendMessageW(win,WM_KEYDOWN,VK_ESCAPE,0);return 0;
        case 12:SendMessageW(win,WM_LBUTTONDOWN,0,MAKELPARAM(W/3,H-102));
            SendMessageW(win,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(3*W/4,H-102));return 0;
        case 13:saveUI(L"seek.png");SendMessageW(win,WM_KEYDOWN,VK_ESCAPE,0);return 0;
        case 14:SendMessageW(win,WM_KEYDOWN,VK_TAB,0);return 0;
        case 15:{{std::ofstream log("gestures.txt");log<<displayRate<<" "<<rate<<" "<<slider<<" "<<drag<<" "<<focused;}
            saveList(L"queue.m3u8");ofstream out("playback.txt");out<<player.hasVideo<<" "<<player.hasAudio<<" "<<player.pos()<<" "<<player.running<<" "<<tone.mode.load()<<" "<<zoom<<" "<<properties(win,player.vd.Get(),false)<<properties(win,player.ad.Get(),false)<<properties(win,player.source.Get(),false);out.close();
            {
                int xx=W/2-(W<970?37:48)*4-34;
                SendMessageW(win,WM_LBUTTONDOWN,0,MAKELPARAM(xx,H-46));
                SendMessageW(win,WM_LBUTTONUP,0,MAKELPARAM(xx+18,H-46));return actions.back();
            }
        }
        case 16:{
            SendMessageW(win,WM_LBUTTONDOWN,0,MAKELPARAM(W/2,H-102));
            SendMessageW(win,WM_LBUTTONUP,0,MAKELPARAM(W/4,H-102));return actions.back();
        }
        case 17:{std::ofstream result("commit.txt");result<<rate<<" "<<player.pos()<<" "<<drag;return -1;}
        }return -1;
    }
    #endif
    MSG m;
    while(actions.empty()){
        if(GetMessageW(&m,nullptr,0,0)<=0)return -1;
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    int e=actions.front();actions.pop_front();
    if(e==0)while(!actions.empty()&&!actions.front())actions.pop_front();
    return e;
}
API qv_get(int k){
    switch(k){
    case 0:return W;case 1:return H;case 2:return !player.name.empty();case 3:return player.running;
    case 4:return int(player.pos());case 5:return int(player.duration);case 6:return volume;case 7:return muted;
    case 8:return rate;case 9:return int(files.size());case 10:return current;case 11:return full;case 12:return hidden&&!panel;
    case 13:return aspect;case 14:return balance;case 15:return offset;case 16:return captionSize;
    case 17:return showCaps;case 18:return top;case 19:return player.hasVideo;
    case 20:return setting(L"resume",1,0,1);case 22:return setting(L"step",5,5,30);
    case 24:return setting(L"auto",1,0,1);case 25:return slider;case 26:return setting(bookmark().c_str(),0,0,INT_MAX);
    case 27:return firstAdded;
    case 31:return updates::enabled;case 32:return updates::busy;
    case 33:return updates::latest>updates::current;
    case 34:return IsZoomed(win)!=FALSE;
    case 30:return displayRate;case 28:return zoom;case 29:return tone.mode.load();
    }return 0;
}
API qv_call(int k,int v){
    switch(k){
    case 1:case 19:return browse(false);
    case 2:return pasteLink();
    case 3:player.play(v!=0);if(!v)hidden=false;lastMove=GetTickCount();break;
    case 8:muted=!muted;player.mix();break;
    case 11:if(player.speed(v))notify(to_wstring(v)+L" %");else notify(L"Скорость недоступна");break;
    case 12:notify(v==1?L"Повтор файла":v==2?L"Повтор очереди":L"Повтор выключен");break;
    case 13:fullscreen();break;
    case 16:ShowWindow(win,SW_MINIMIZE);break;
    case 17:if(full)fullscreen();else ShowWindow(win,IsZoomed(win)?SW_RESTORE:SW_MAXIMIZE);break;
    case 20:player.jump(v);break;
    case 21:volume=v;muted=0;player.mix();break;
    case 26:case 29:remember();player.close();current=-1;hidden=false;if(k==29)files.clear();break;
    case 27:grab();break;
    case 28:notify(!v?L"Фрагмент сброшен":v==1?L"Точка A установлена":L"Повтор A — B");break;
    case 30:aspect=v;player.size();break;
    case 31:save(L"step",v);break;
    case 32:save(L"resume",v);break;
    case 33:save(L"auto",v);break;
    case 34:top=!top;SetWindowPos(win,top?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE);break;
    case 35:notify(player.track(1,true));break;
    case 36:balance=v;player.mix();break;
    case 46:if(player.control&&!tone.ready)notify(L"Эквалайзер недоступен для потока");else tone.mode=v;break;
    case 47:zoom=v;player.size();break;
    case 48:gifDialog();break;
    case 49:info();break;
    case 56:help();break;
    case 67:updates::toggle();break;
    case 68:if(updates::latest>updates::current)updates::open();else updates::start(true);break;
    case 57:case 58:case 59:showDecoder(k);break;
    case 37:tone.mode=0;balance=0;volume=75;muted=0;player.mix();player.speed(100);break;
    case 38:notify(player.sub?player.track(2,true):L"Нет встроенных субтитров");break;
    case 39:return browse(true);
    case 40:showCaps=!showCaps;break;
    case 41:captionSize=v;prevCap.clear();break;
    case 42:offset=v;notify(to_wstring(v)+L" мс");break;
    case 43:defaultApps();break;
    case 63:return chooseFolder();
    case 62:savePlaylist();break;
    case 60:{
        if(v<0||v>=int(files.size()))break;
        remember();current=v;hidden=false;lastMove=GetTickCount();
        SetCursor(LoadCursor(nullptr,IDC_WAIT));
        if(!player.open(files[v])){player.close();notify(lastError);}
        else if(!player.hasAudio&&pin(player.source.Get(),PINDIR_OUTPUT,MEDIATYPE_Audio,true))notify(L"Не удалось вывести звук");
        SetCursor(LoadCursor(nullptr,IDC_ARROW));over=0;break;}
    case 61:if(v>=0&&v<int(files.size())){
        if(current==v){remember();player.close();current=-1;hidden=false;}
        else if(current>v)--current;
        files.erase(files.begin()+v);
    }break;
    case 80:beginFrame(v);break;
    case 81:endFrame(v);break;
    case 82:startMark=v;break;
    case 83:progress(startMark,v);break;
    case 99:
        if(gifProcess)CloseHandle(gifProcess);
        remember();save(L"volume",volume);save(L"aspect",aspect);save(L"size",captionSize);save(L"balance",balance);
        player.close();KillTimer(win,1);DestroyWindow(win);dc.reset();buffer.reset();artImg.reset();artStream.Reset();
        if(icon)DestroyIcon(icon);GdiplusShutdown(token);CoUninitialize();break;
    }return 0;
}
