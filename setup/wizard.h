#pragma once
static constexpr int cw=780,ch=464,artWidth=290;
static float scale=1;
static int px(int v){return int(v*scale+.5f);}
static HWND checks[2],primary,secondary;
static HICON logo;

static unique_ptr<Bitmap> photo;
static ComPtr<IStream> stream;
static Color white(255,245,248,255),pale(255,173,185,211),cyan(255,102,220,255),back(255,12,16,30);
static bool busy=false,done=false;
static int percent=0,code=1;
static thread worker;
static wstring failure;
static bool replacing=false;
static void text(Graphics& g,const wstring& s,int x,int y,int w,int h,int size,Color color,bool bold=false,bool centered=false){
    Font f(bold?L"Segoe UI Semibold":L"Segoe UI",float(size),FontStyleRegular,UnitPixel);
    StringFormat opt;opt.SetLineAlignment(StringAlignmentCenter);
    opt.SetAlignment(centered?StringAlignmentCenter:StringAlignmentNear);
    opt.SetTrimming(StringTrimmingEllipsisCharacter);
    SolidBrush brush(color);
    g.DrawString(s.c_str(),-1,&f,RectF(float(x),float(y),float(w),float(h)),&opt,&brush);
}
static void rounded(GraphicsPath& p,int x,int y,int w,int h,int r){
    int d=min({r*2,w,h});
    p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
    p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
}
static void rect(Graphics& g,int x,int y,int w,int h,Color c,int r=0){
    if(w<1)return;SolidBrush b(c);
    if(!r){g.FillRectangle(&b,x,y,w,h);return;}
    GraphicsPath p;rounded(p,x,y,w,h,r);g.FillPath(&b,&p);
}
static void checkmark(Graphics& g,int x,int y){
    Pen p(white,2.3f);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    g.DrawLine(&p,x,y+5,x+4,y+9);g.DrawLine(&p,x+4,y+9,x+12,y);
}
static void control(Graphics& g,int id,int w,int h,bool pressed,bool focus,bool checked,const wchar_t* value,bool hot=false){
    bool choice=id==10||id==11;
    // The backing surface is already filled, including the rounded corners.
    if(choice){
        rect(g,1,2,w-2,h-4,checked?Color(255,26,35,60):Color(255,20,26,44),11);
        rect(g,15,15,21,21,checked?Color(255,91,102,244):Color(255,80,92,121),6);
        if(checked)checkmark(g,19,21);else rect(g,17,17,17,17,Color(255,20,26,44),4);
        text(g,value,47,0,w-64,h,16,white,true);
    }else{
        if(id==12){
            GraphicsPath p;rounded(p,1,1,w-2,h-2,12);
            LinearGradientBrush fill(Point(0,0),Point(w,h/4),Color(255,30,144,245),Color(255,115,69,238));
            fill.SetWrapMode(WrapModeTileFlipXY);g.FillPath(&fill,&p);
        }else rect(g,1,1,w-2,h-2,Color(255,31,39,60),12);
        text(g,value,0,0,w,h,16,white,true,true);
    }
    if(pressed||focus||hot){
        Color tint=pressed?Color(45,0,0,0):focus?Color(55,148,216,255):Color(23,255,255,255);
        rect(g,1,choice?2:1,w-2,h-(choice?4:2),tint,choice?11:12);
    }
}
static void scene(Graphics& g){
    g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.ScaleTransform(scale,scale);g.Clear(back);
    if(photo){
        float iw=float(photo->GetWidth()),ih=float(photo->GetHeight()),sw=artWidth*ih/ch;
        g.DrawImage(photo.get(),RectF(0,0,artWidth,ch),.5f*(iw-sw),0,sw,ih,UnitPixel);
        LinearGradientBrush fade(Point(0,324),Point(0,ch),Color(0,3,7,18),Color(245,3,7,18));
        fade.SetWrapMode(WrapModeTileFlipXY);g.FillRectangle(&fade,0,324,artWidth,ch-324);
    }
    text(g,L"PlayerQV",0,350,artWidth,53,34,white,true,true);
    text(g,L"0.4.1    /    Windows x64",0,402,artWidth,26,14,pale,false,true);
    const int x=326,w=417;
    text(g,busy?L"Установка PlayerQV":done?L"Всё готово":replacing?L"Обновление PlayerQV":L"Установка PlayerQV",x,28,w,48,29,white,true);
    if(!busy&&!done){
#ifdef QV_ONLINE
        text(g,L"Загрузка с GitHub  ·  50 МБ  ·  Нужен интернет",x+1,80,w,28,15,pale);
#else
        text(g,L"Для текущего пользователя",x+1,80,w,28,15,pale);
#endif
        text(g,L"Создать ярлыки",x+1,132,w,30,18,white,true);
        text(g,L"Папка установки",x+1,298,w,24,14,cyan,true);
        text(g,home.wstring(),x+1,322,w,42,14,pale);
    }else if(busy){
#ifdef QV_ONLINE
        text(g,percent<5?L"Подготовка файлов":percent<24?L"Кодеки LAV Filters":percent<29?L"Субтитры xy-VSFilter":percent<73?L"Экспорт GIF · FFmpeg":L"Проверка и установка",x,82,w,34,16,pale);
#else
        text(g,L"Проверяем и распаковываем компоненты",x,82,w,34,16,pale);
#endif
        text(g,to_wstring(percent)+L"%",x,172,w,70,42,white,true);
        rect(g,x,258,w,7,Color(255,45,55,82),4);
        rect(g,x,258,percent*w/100,7,cyan,4);
        text(g,percent<80?L"Плеер и кодеки":percent<95?L"Ярлыки":L"Регистрация в Windows",x,283,w,34,15,pale);
    }else{
        text(g,L"PlayerQV установлен вместе с кодеками.",x,81,w,33,16,pale);
        rect(g,x,155,w,100,Color(255,24,32,56),14);
        text(g,L"Ярлыки",x+16,164,w-32,30,15,cyan,true);
        text(g,flags[0]?(flags[1]?L"Рабочий стол и меню «Пуск»":L"Рабочий стол"):(flags[1]?L"Меню «Пуск»":L"Не создавались"),x+16,192,w-32,47,19,white,true);
        if(registered){
            text(g,L"Выбрать форматы по умолчанию можно в плеере.",x,282,w,35,15,pale);
            text(g,L"Настройки  →  Ещё  →  По умолчанию",x,318,w,28,15,white,true);
        }else{
            text(g,L"Windows не добавила плеер в список приложений.",x,274,w,40,15,pale);
            text(g,L"Для удаления запусти Uninstall.exe в папке PlayerQV.",x,312,w,50,15,white,true);
        }
    }
}
// Copy a fully opaque image to the actual client rectangle in one operation.
// At fractional DPI a scaled background rectangle can leave a one-pixel seam.
static bool keyboardFocus=false;
static HWND hotButton=nullptr;
static void drawButton(HWND button,HDC dest,bool pressed){
    const int id=GetDlgCtrlID(button);
    RECT r{};GetClientRect(button,&r);
    const int w=r.right,h=r.bottom;
    if(!dest||w<=0||h<=0)return;
    int logicalW=id<12?417:id==12?203:130,logicalH=id<12?51:48;
    wchar_t value[150]{};GetWindowTextW(button,value,150);
    vector<DWORD> pixels(w*h,back.GetValue());
    {
        Bitmap b(w,h,4*w,PixelFormat32bppPARGB,(BYTE*)pixels.data());
        Graphics g(&b);g.Clear(back);
        g.ScaleTransform(float(w)/logicalW,float(h)/logicalH);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        control(g,id,logicalW,logicalH,pressed,keyboardFocus&&GetFocus()==button,
                id<12&&flags[id-10],value,hotButton==button);
    }
    BITMAPINFO info{};auto& hdr=info.bmiHeader;
    hdr.biSize=sizeof(hdr);hdr.biWidth=w;hdr.biHeight=-h;
    hdr.biPlanes=1;hdr.biBitCount=32;hdr.biCompression=BI_RGB;
    SetDIBitsToDevice(dest,0,0,w,h,0,0,0,h,pixels.data(),&info,DIB_RGB_COLORS);
}
static LRESULT CALLBACK buttonProc(HWND b,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
    switch(msg){
    case WM_ERASEBKGND:return 1;
    case WM_NCPAINT:return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps{};HDC dc=BeginPaint(b,&ps);
        drawButton(b,dc,(SendMessageW(b,BM_GETSTATE,0,0)&BST_PUSHED)!=0);
        EndPaint(b,&ps);return 0;}
    case WM_PRINTCLIENT:
        drawButton(b,(HDC)wp,(SendMessageW(b,BM_GETSTATE,0,0)&BST_PUSHED)!=0);return 0;
    case WM_MOUSEMOVE:
        if(hotButton!=b){
            hotButton=b;TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,b,0};
            TrackMouseEvent(&track);InvalidateRect(b,nullptr,FALSE);
        }break;
    case WM_MOUSELEAVE:
        if(hotButton==b)hotButton=nullptr;
        InvalidateRect(b,nullptr,FALSE);break;
    case WM_LBUTTONDOWN:keyboardFocus=false;break;
    case WM_NCDESTROY:RemoveWindowSubclass(b,buttonProc,id);break;
    }
    return DefSubclassProc(b,msg,wp,lp);
}
static void showButtons(){
    keyboardFocus=false;hotButton=nullptr;
    ShowWindow(checks[0],!done&&!busy?SW_SHOWNA:SW_HIDE);ShowWindow(checks[1],!done&&!busy?SW_SHOWNA:SW_HIDE);
    if(!busy){
        SetWindowTextW(primary,done?L"Запустить PlayerQV":replacing?L"Обновить":L"Установить");
        SetWindowTextW(secondary,done?L"Закрыть":L"Отмена");
    }
    ShowWindow(primary,busy?SW_HIDE:SW_SHOWNA);ShowWindow(secondary,busy?SW_HIDE:SW_SHOWNA);
    if(!busy)SetFocus(primary);InvalidateRect(win,nullptr,FALSE);
}
#ifdef QV_TEST
// Exercise the same window callbacks used by the visible wizard on a white test surface.
static bool testButtons(){
    for(int dpi:{96,120,144,192}){
        int height=MulDiv(48,dpi,96),gap=MulDiv(15,dpi,96),left=MulDiv(130,dpi,96);
        int width=left+gap+MulDiv(203,dpi,96);
        HDC dc=CreateCompatibleDC(nullptr);
        BITMAPINFO info{};auto& hdr=info.bmiHeader;
        hdr.biSize=sizeof(hdr);hdr.biWidth=width;hdr.biHeight=-height;
        hdr.biPlanes=1;hdr.biBitCount=32;hdr.biCompression=BI_RGB;
        void* bits=nullptr;
        auto dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!dib||!bits){DeleteDC(dc);return false;}
        auto old=SelectObject(dc,dib);
        bool ok=true;
        PatBlt(dc,0,0,width,height,BLACKNESS);
        for(HWND b:{secondary,primary}){
            int x=b==secondary?0:left+gap,w=b==secondary?left:width-x;
            SetWindowPos(b,nullptr,0,0,w,height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
            SetViewportOrgEx(dc,x,0,nullptr);
            for(int mode:{0,1,2,0}){
                hotButton=mode==1?b:nullptr;
                SendMessageW(b,BM_SETSTATE,mode==2,0);
                PatBlt(dc,0,0,w,height,WHITENESS);
                SendMessageW(b,WM_PRINTCLIENT,(WPARAM)dc,PRF_CLIENT);
                if(GetPixel(dc,0,0)!=RGB(12,16,30)||GetPixel(dc,w-1,height-1)!=RGB(12,16,30))ok=false;
                auto color=GetPixel(dc,w/2,8);
                SendMessageW(b,WM_ERASEBKGND,(WPARAM)dc,0);
                if(color==RGB(255,255,255)||GetPixel(dc,w/2,8)!=color)ok=false;
            }
        }
        SetViewportOrgEx(dc,0,0,nullptr);
        GdiFlush();
        if(dpi==120){
            for(int y=0;y<height;y++)for(int x=left;x<left+gap;x++)((DWORD*)bits)[y*width+x]=back.GetValue();
            Bitmap img(width,height,width*4,PixelFormat32bppRGB,(BYTE*)bits);
            CLSID png;CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}",&png);
            ok=ok&&img.Save(L"finish-buttons.png",&png)==Ok;
        }
        SelectObject(dc,old);DeleteObject(dib);DeleteDC(dc);
        if(!ok)return false;
    }
    return true;
}
#endif
static void begin(){
    if(busy)return;
    busy=true;percent=0;failure.clear();showButtons();
    worker=thread([]{
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        try{install();}catch(...){failure=errorText();}
        CoUninitialize();PostMessageW(win,WM_APP+2,0,0);
    });
}
static LRESULT CALLBACK windowProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps{};auto d=BeginPaint(h,&ps);
        Bitmap b(px(cw),px(ch),PixelFormat32bppPARGB);
        {Graphics g(&b);scene(g);}
        {Graphics g(d);g.DrawImage(&b,0,0,px(cw),px(ch));}
        EndPaint(h,&ps);return 0;}
    case WM_CTLCOLORBTN:return (LRESULT)GetStockObject(NULL_BRUSH);
    case WM_DRAWITEM:{
        auto& item=*(DRAWITEMSTRUCT*)lp;
        drawButton(item.hwndItem,item.hDC,(item.itemState&ODS_SELECTED)!=0);return TRUE;}
    case WM_COMMAND:
        if(busy)return 0;
        switch(LOWORD(wp)){
        case 10:case 11:{
            int id=LOWORD(wp)-10;
            flags[id]=!flags[id];InvalidateRect(checks[id],nullptr,FALSE);
            NotifyWinEvent(EVENT_OBJECT_STATECHANGE,checks[id],OBJID_CLIENT,CHILDID_SELF);
            return 0;}
        case 12:case IDOK:
            if(!done)begin();
            else{
                if((INT_PTR)ShellExecuteW(h,L"open",(home/L"PlayerQV.exe").c_str(),nullptr,home.c_str(),SW_SHOWNORMAL)<=32){
                    qvui::show(h,L"Ошибка запуска",L"Не удалось запустить PlayerQV.");return 0;
                }
                DestroyWindow(h);
            }return 0;
        case 13:case IDCANCEL:DestroyWindow(h);return 0;
        }break;
    case WM_APP+1:percent=(int)wp;InvalidateRect(h,nullptr,FALSE);return 0;
    case WM_APP+2:
        worker.join();busy=false;done=failure.empty();
        if(done)code=0;
#ifdef QV_TEST
        if(done){showButtons();if(!testButtons()){ofstream("wizard-error.txt")<<"Button repaint failed";code=3;}}
        if(!done){ofstream("wizard-error.txt")<<fs::path(failure).u8string();code=2;}
        PostMessageW(h,WM_CLOSE,0,0);
#else
        showButtons();
        if(!done)qvui::show(h,L"Ошибка установки",failure);
#endif
        return 0;
    case WM_CLOSE:if(!busy)DestroyWindow(h);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static int wizard(HINSTANCE app,LPWSTR args){
    SetProcessDPIAware();replacing=managed();
    GdiplusStartupInput input;ULONG_PTR token;GdiplusStartup(&token,&input,nullptr);
    auto [data,len]=asset(2);
    CreateStreamOnHGlobal(nullptr,TRUE,&stream);
    stream->Write(data,len,nullptr);LARGE_INTEGER z{};stream->Seek(z,STREAM_SEEK_SET,nullptr);
    photo.reset(Bitmap::FromStream(stream.Get()));
    RECT wa;SystemParametersInfoW(SPI_GETWORKAREA,0,&wa,0);
    int sw=wa.right-wa.left,sh=wa.bottom-wa.top;
    scale=min({GetDpiForSystem()/96.f,sw/820.f,sh/550.f});
    WNDCLASSW wc{};wc.hInstance=app;wc.lpszClassName=L"PlayerQVSetup";
    wc.lpfnWndProc=windowProc;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIcon=logo=LoadIconW(app,MAKEINTRESOURCEW(1));RegisterClassW(&wc);
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT r{0,0,px(cw),px(ch)};AdjustWindowRect(&r,style,FALSE);
    int w=r.right-r.left,h=r.bottom-r.top;
    win=CreateWindowExW(0,wc.lpszClassName,L"PlayerQV  ·  Установка",style,wa.left+(sw-w)/2,wa.top+(sh-h)/2,w,h,nullptr,nullptr,app,nullptr);
    need(win!=nullptr,L"Не удалось открыть установщик.");
    int dark=1;DwmSetWindowAttribute(win,20,&dark,sizeof(dark));
    auto make=[&](int id,int x,int y,int width,int height,const wchar_t* label){
        HWND b=CreateWindowW(L"BUTTON",label,WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            px(x),px(y),px(width),px(height),win,(HMENU)(INT_PTR)id,app,nullptr);
        need(b&&SetWindowSubclass(b,buttonProc,id,0),L"Не удалось создать кнопку.");
        return b;
    };
    checks[0]=make(10,326,173,417,51,L"На рабочем столе");
    checks[1]=make(11,326,230,417,51,L"В меню «Пуск»");
    secondary=make(13,395,387,130,48,L"Отмена");
    primary=make(12,540,387,203,48,replacing?L"Обновить":L"Установить");
#ifdef QV_TEST
    Bitmap snap(px(cw),px(ch),PixelFormat32bppPARGB);
    {Graphics g(&snap);scene(g);
        for(int i=0;i<4;i++){
            auto state=g.Save();g.TranslateTransform(float(i<2?326:i==2?540:395),float(i<2?173+i*57:387));
            wchar_t txt[120]{};GetWindowTextW(i<2?checks[i]:i==2?primary:secondary,txt,120);
            control(g,10+i,i<2?417:i==2?203:130,i<2?51:48,false,false,i<2&&flags[i],txt);g.Restore(state);
        }}
    CLSID png;CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}",&png);snap.Save(L"setup-ui.png",&png);
    int wanted=_wtoi(args);
    for(int i=0;i<2;i++)if(flags[i]!=bool(wanted&(1<<i)))SendMessageW(checks[i],BM_CLICK,0,0);
    PostMessageW(primary,BM_CLICK,0,0);
#else
    ShowWindow(win,SW_SHOWDEFAULT);SetFocus(primary);UpdateWindow(win);
#endif
    MSG m;
    while(GetMessageW(&m,nullptr,0,0)>0){
        if(m.message==WM_KEYDOWN&&!busy){
            if(m.wParam==VK_ESCAPE){PostMessageW(win,WM_CLOSE,0,0);continue;}
            if(m.wParam==VK_TAB){keyboardFocus=true;SetFocus(GetNextDlgTabItem(win,GetFocus(),GetKeyState(VK_SHIFT)<0));continue;}
            if(m.wParam==VK_RETURN){auto target=GetFocus();SendMessageW(target&&IsChild(win,target)?target:primary,BM_CLICK,0,0);continue;}
        }
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    if(worker.joinable())worker.join();
    photo.reset();stream.Reset();
#ifndef QV_TEST
    GdiplusShutdown(token);
#endif
    return code;
}
