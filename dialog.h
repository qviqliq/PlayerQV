#pragma once
#include <windowsx.h>
#include <cmath>
#include <algorithm>
#include <string>
#include <vector>

// A single modal surface shared by the player, setup and uninstaller.
namespace qvui {
using namespace Gdiplus;
using std::wstring;
struct Action { int result; wstring label; int x,y,w,h; };
struct Dialog {
    wstring title,body;
    bool shortcuts=false;
    int w=540,h=282,hover=-1,down=-1,focus=0,answer=IDCANCEL;
    float scale=1;
    HICON logo=nullptr;
    bool finished=false,keyboard=false;
    std::vector<Action> buttons;
    void layout(const wstring& primary,UINT flags,const wstring& alternate){
        if(shortcuts){w=816;h=590;}
        else{
            int lines=1,run=0;
            for(auto c:body){
                if(c=='\n'||++run>47){lines++;run=0;}
            }
            h=std::clamp(176+lines*24,230,580);
        }
        int width=std::clamp(int(primary.size())*9+38,128,208);
        int x=w-26-width;
        const int type=flags&MB_TYPEMASK;
        const bool yes=type==MB_YESNO||type==MB_YESNOCANCEL;
        buttons.push_back({yes?IDYES:IDOK,primary,x,h-65,width,40});
        if(type==MB_YESNOCANCEL){
            x-=176;buttons.push_back({IDNO,alternate,x,h-65,166,40});
        }
        if(type!=MB_OK){
            x-=112;buttons.push_back({type==MB_YESNO?IDNO:IDCANCEL,L"Отмена",x,h-65,102,40});
            if(flags&MB_DEFBUTTON2){focus=int(buttons.size())-1;keyboard=true;}
        }
        buttons.push_back({IDCANCEL,L"×",w-57,15,34,34});
    }
    int hit(int x,int y) const{
        for(int i=0;i<int(buttons.size());i++){
            auto& b=buttons[i];
            if(x>=b.x*scale&&x<(b.x+b.w)*scale&&y>=b.y*scale&&y<(b.y+b.h)*scale)return i;
        }
        return -1;
    }
    void draw(Graphics& g){
        g.ScaleTransform(scale,scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        const Color white(244,247,255),accent(103,222,255),secondary(161,179,211);
        auto pill=[&](int x,int y,int width,int height,int r,Color a,Color b){
            GraphicsPath p;int d=r*2;
            p.AddArc(x,y,d,d,180,90);p.AddArc(x+width-d,y,d,d,270,90);
            p.AddArc(x+width-d,y+height-d,d,d,0,90);p.AddArc(x,y+height-d,d,d,90,90);p.CloseFigure();
            LinearGradientBrush brush(Point(x,y),Point(x+width,y+height),a,b);
            g.FillPath(&brush,&p);
        };
        auto txt=[&](const wstring& s,int x,int y,int width,int height,int pt,Color ink,bool bold=false,int align=0,bool flow=false){
            Font f(bold?L"Segoe UI Semibold":L"Segoe UI",float(pt),FontStyleRegular,UnitPixel);
            StringFormat fmt;fmt.SetAlignment(StringAlignment(align));
            fmt.SetLineAlignment(flow?StringAlignmentNear:StringAlignmentCenter);
            if(!flow)fmt.SetFormatFlags(StringFormatFlagsNoWrap);
            fmt.SetTrimming(StringTrimmingEllipsisCharacter);
            SolidBrush brush(ink);
            g.DrawString(s.c_str(),-1,&f,RectF(float(x),float(y),float(width),float(height)),&fmt,&brush);
        };
        g.Clear(Color(12,16,30));
        LinearGradientBrush head(Point(0,0),Point(w,85),Color(21,39,67),Color(36,27,68));
        g.FillRectangle(&head,0,0,w,65);
        if(logo){Bitmap icon(logo);g.DrawImage(&icon,23,16,32,32);}
        txt(L"PlayerQV",62,12,100,40,18,white,true);
        Pen divider(Color(62,76,107),1);g.DrawLine(&divider,163,22,163,43);
        txt(title,180,11,w-244,41,17,white,true);
        if(shortcuts){
            auto group=[&](int x,int y,const wchar_t* name,std::initializer_list<std::pair<const wchar_t*,const wchar_t*>> rows){
                int n=int(rows.size());
                pill(x,y,376,44+n*33,15,Color(23,31,52),Color(17,24,42));
                txt(name,x+15,y+6,342,25,14,accent,true);
                int pos=y+35;
                for(auto row:rows){
                    txt(row.second,x+15,pos,228,27,14,white);
                    int right=x+360;wstring keys=row.first;
                    for(;;){
                        size_t cut=keys.rfind(L' ');
                        auto token=keys.substr(cut==wstring::npos?0:cut+1);
                        int tw=std::max(27,16+int(token.size())*8);right-=tw;
                        pill(right,pos+1,tw,25,6,Color(47,60,92),Color(36,46,74));
                        txt(token,right,pos,tw,26,13,white,true,1);
                        if(cut==wstring::npos)break;
                        keys.resize(cut);right-=4;
                    }
                    pos+=33;
                }
            };
            group(24,83,L"Файлы и очередь",{{L"Ctrl O",L"Открыть файл или плейлист"},{L"Ctrl Shift O",L"Добавить папку"},{L"Ctrl V",L"Открыть ссылку"},{L"Ctrl S",L"Сохранить плейлист"},{L"Q",L"Очередь"}});
            group(416,83,L"Воспроизведение",{{L"Пробел",L"Пауза или воспроизведение"},{L"← →",L"Перемотка"},{L"P N",L"Назад или вперёд по очереди"},{L"X",L"Изменить скорость"},{L"R",L"Режим повтора"}});
            group(24,304,L"Звук и субтитры",{{L"↑ ↓",L"Громкость"},{L"M",L"Выключить или вернуть звук"},{L"A T",L"Аудиодорожка или субтитры"},{L"L",L"Загрузить SRT"},{L"[ ]",L"Сдвиг субтитров на 0,25 с"}});
            group(416,304,L"Инструменты и окно",{{L"B",L"Отметить A, B или сбросить"},{L"C G",L"Сохранить кадр или GIF"},{L"F",L"На весь экран"},{L"S",L"Настройки"},{L"Esc",L"Закрыть панель или выйти"}});
            txt(L"Точная настройка скорости — потяни кнопку 1× в сторону.",24,530,600,30,14,secondary);
        }else{
            txt(body,25,87,w-50,h-162,16,white,false,0,true);
        }
        for(int i=0;i<int(buttons.size());i++){
            const auto& b=buttons[i];bool close=i==int(buttons.size())-1,hot=hover==i;
            int x=b.x,y=b.y+(down==i?1:0);
            if(focus==i&&keyboard)pill(x-2,y-2,b.w+4,b.h+4,close?17:15,accent,Color(155,134,255));
            if(i==0)pill(x,y,b.w,b.h,13,hot?Color(58,167,255):Color(41,128,249),hot?Color(133,94,255):Color(99,74,240));
            else if(!close||hot||(focus==i&&keyboard))pill(x,y,b.w,b.h,close?16:13,hot?Color(49,64,95):Color(33,43,68),Color(35,43,68));
            txt(b.label,x,y-(close?2:0),b.w,b.h,close?23:15,white,!close,1);
        }
    }
};
static LRESULT CALLBACK handler(HWND h,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_NCCREATE)SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
    auto p=(Dialog*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(!p)return DefWindowProcW(h,m,wp,lp);
    Dialog& d=*p;
    auto choose=[&](int i){if(i>=0){d.answer=d.buttons[i].result;d.finished=true;}};
    switch(m){
    case WM_CLOSE:d.finished=true;return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);
        {RECT r{};GetClientRect(h,&r);Bitmap buf(r.right,r.bottom,PixelFormat32bppPARGB);
        {Graphics g(&buf);d.draw(g);}
        Graphics out(dc);out.DrawImage(&buf,0,0,int(r.right),int(r.bottom));}
        EndPaint(h,&ps);return 0;}
    case WM_NCHITTEST:{
        POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&pt);
        return pt.y<65*d.scale&&d.hit(pt.x,pt.y)<0?HTCAPTION:HTCLIENT;}
    case WM_KEYDOWN:{
        if(wp==VK_ESCAPE||wp==VK_F1)d.finished=true;
        else if(wp==VK_RETURN||wp==VK_SPACE)choose(d.focus);
        else if(wp==VK_TAB||wp==VK_LEFT||wp==VK_RIGHT){
            int n=int(d.buttons.size());
            d.focus=(d.focus+n+((wp==VK_LEFT||(wp==VK_TAB&&GetKeyState(VK_SHIFT)<0))?-1:1))%n;
            d.keyboard=true;InvalidateRect(h,nullptr,FALSE);
        }
        return 0;}
    case WM_MOUSEMOVE:{
        int i=d.hit(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
        SetCursor(LoadCursorW(nullptr,i<0?IDC_ARROW:IDC_HAND));
        if(i!=d.hover){
            TRACKMOUSEEVENT ev{sizeof(ev),TME_LEAVE,h,0};TrackMouseEvent(&ev);
            d.hover=i;InvalidateRect(h,nullptr,FALSE);
        }return 0;}
    case WM_MOUSELEAVE:d.hover=-1;InvalidateRect(h,nullptr,FALSE);return 0;
    case WM_LBUTTONDOWN:
        d.down=d.hit(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
        if(d.down>=0){d.keyboard=false;SetCapture(h);InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_LBUTTONUP:{
        int i=d.down;d.down=-1;ReleaseCapture();
        if(i==d.hit(GET_X_LPARAM(lp),GET_Y_LPARAM(lp)))choose(i);
        InvalidateRect(h,nullptr,FALSE);return 0;}
    case WM_CAPTURECHANGED:d.down=-1;return 0;
    }
    return DefWindowProcW(h,m,wp,lp);
}
static int show(HWND owner,const wstring& title,const wstring& body,const wstring& primary=L"Понятно",UINT flags=MB_OK,const wstring& alternate=L"",bool keys=false){
    ULONG_PTR token{};GdiplusStartupInput input;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok)return IDCANCEL;
    Dialog d;d.title=title;d.body=body;d.shortcuts=keys;d.layout(primary,flags,alternate);
    auto inst=GetModuleHandleW(nullptr);
    d.logo=(HICON)LoadImageW(inst,MAKEINTRESOURCEW(1),IMAGE_ICON,64,64,0);
    WNDCLASSW wc{};wc.hInstance=inst;wc.lpszClassName=L"PlayerQV.Dialog";wc.lpfnWndProc=handler;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);
    MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTOPRIMARY),&mi);
    RECT r=mi.rcWork,o=r;if(owner&&!IsIconic(owner))GetWindowRect(owner,&o);
    d.scale=std::min({GetDpiForSystem()/96.f,(r.right-r.left-18.f)/d.w,(r.bottom-r.top-18.f)/d.h});
    int w=int(ceil(d.scale*d.w)),h=int(ceil(d.scale*d.h));
    int x=std::clamp((o.left+o.right-w)/2,r.left,r.right-w);
    int y=std::clamp((o.top+o.bottom-h)/2,r.top,r.bottom-h);
    HWND dlg=CreateWindowExW(WS_EX_DLGMODALFRAME,wc.lpszClassName,(L"PlayerQV · "+title).c_str(),WS_POPUP,
        x,y,w,h,owner,nullptr,inst,&d);
    if(dlg){
        int radius=int(30*d.scale);HRGN shape=CreateRoundRectRgn(0,0,w+1,h+1,radius,radius);
        if(!SetWindowRgn(dlg,shape,FALSE))DeleteObject(shape);
        bool restore=owner&&IsWindowEnabled(owner);
        if(restore)EnableWindow(owner,FALSE);
        ShowWindow(dlg,SW_SHOW);SetFocus(dlg);
        MSG m{};
        while(!d.finished&&IsWindow(dlg)){
            auto status=GetMessageW(&m,nullptr,0,0);
            if(status<=0){if(!status)PostQuitMessage(int(m.wParam));break;}
            TranslateMessage(&m);DispatchMessageW(&m);
        }
        if(restore){EnableWindow(owner,TRUE);SetActiveWindow(owner);}
        DestroyWindow(dlg);
    }
    if(d.logo)DestroyIcon(d.logo);
    GdiplusShutdown(token);return d.answer;
}
}
