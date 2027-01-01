// Build in the same way as probe.cpp. Run in a temporary test folder.
#include "platform.cpp"
#include <cassert>
int wmain(){
    using namespace updates;
    assert(parseTag(L"https://github.com/qviqliq/PlayerQV/releases/tag/v0.4.0")==updates::current);
    assert(parseTag(L"https://github.com/qviqliq/PlayerQV/releases/tag/v0.10.0")>updates::current);
    assert(parseTag(L"https://github.com/qviqliq/PlayerQV/releases/tag/0.3.99")<updates::current);
    assert(parseTag(L"https://example.org/qviqliq/PlayerQV/releases/tag/v5.0.0")==-1);
    for(auto tail:{L"1.2",L"v2.0.1-rc1",L"v1.2.3/other",L"v0000.0.0",L"v1.2.3?url=x",L"v.."}){
        assert(parseTag(wstring(L"https://github.com/qviqliq/PlayerQV/releases/tag/")+tail)==-1);
    }
    assert(due(90000,0)&&due(90000,3600)&&!due(90000,3601));
    assert(!due(50,50)&&due(50,51));
    config=(fs::current_path()/L"checks.ini").wstring();
    assert(!fs::exists(config));
    save(L"lastUpdateAttempt",seconds());
    toggle();assert(!enabled&&setting(L"autoUpdates",1,0,1)==0);
    start(false);assert(!busy);
    toggle();assert(enabled&&!busy&&setting(L"autoUpdates",0,0,1)==1);
    interactive=true;complete(-1);assert(!toast.empty()&&!busy);
    interactive=true;complete(updates::current);assert(latest==updates::current);
    complete(updates::current+1);assert(latest>updates::current);
    assert(locateCodecs());
    fs::path last;
    for(int i=0;i<150;i++){
        chooseWallpaper();
        assert(last!=selectedArt&&fs::is_regular_file(selectedArt));
        last=selectedArt;
    }
    fs::remove(config);
    GdiplusStartupInput input;ULONG_PTR startup;
    assert(GdiplusStartup(&startup,&input,nullptr)==Ok);
    {
        qvui::Dialog d;d.title=L"Горячие клавиши";d.shortcuts=true;
        d.logo=appIcon();d.layout(L"Понятно",MB_OK,L"");
        Bitmap canvas(d.w,d.h,PixelFormat32bppPARGB);
        {Graphics g(&canvas);d.draw(g);}
        CLSID png;CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}",&png);
        assert(canvas.Save(L"shortcuts.png",&png)==Ok);
        assert(d.hit(d.w-45,34)==1&&d.hit(d.w-80,d.h-45)==0);
        if(d.logo)DestroyIcon(d.logo);
        qvui::Dialog prompt;
        prompt.title=L"Приложение по умолчанию";
        prompt.body=L"PlayerQV уже есть в списке приложений Windows. Можно выбрать форматы или убрать плеер из списка.";
        prompt.layout(L"Форматы",MB_YESNOCANCEL,L"Убрать из списка");
        prompt.logo=appIcon();
        Bitmap dialog(prompt.w,prompt.h,PixelFormat32bppPARGB);
        {Graphics g(&dialog);prompt.draw(g);}
        assert(dialog.Save(L"prompt.png",&png)==Ok);
        if(prompt.logo)DestroyIcon(prompt.logo);
        assert(prompt.buttons[0].result==IDYES&&prompt.buttons[1].result==IDNO&&prompt.buttons[2].result==IDCANCEL);
        HWND test=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,2,2,nullptr,nullptr,nullptr,nullptr);
        SetWindowLongPtrW(test,GWLP_USERDATA,(LONG_PTR)&prompt);
        qvui::handler(test,WM_KEYDOWN,VK_TAB,0);
        qvui::handler(test,WM_KEYDOWN,VK_RETURN,0);
        assert(prompt.finished&&prompt.answer==IDNO);
        SetWindowLongPtrW(test,GWLP_USERDATA,(LONG_PTR)&d);
        qvui::handler(test,WM_KEYDOWN,VK_ESCAPE,0);assert(d.finished&&d.answer==IDCANCEL);
        d.finished=false;
        qvui::handler(test,WM_LBUTTONDOWN,0,MAKELPARAM(d.w-80,d.h-45));
        qvui::handler(test,WM_LBUTTONUP,0,MAKELPARAM(d.w-80,d.h-45));
        assert(d.finished&&d.answer==IDOK);
        DestroyWindow(test);
        puts("Passed: dialogs, click, Escape, Tab and Enter");
    }
    GdiplusShutdown(startup);
    puts("Passed: release tags and origin, 24h schedule, preference, failure, update, 150 wallpaper selections");
}
