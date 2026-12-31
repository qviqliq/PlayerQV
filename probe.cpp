#include "platform.cpp"
int wmain(int argc,wchar_t**argv){
    CoInitialize(nullptr);GdiplusStartupInput input;ULONG_PTR tok;GdiplusStartup(&tok,&input,nullptr);
    if(!locateCodecs())return 2;
    win=screenWnd=CreateWindowW(L"static",L"",WS_POPUP,0,0,640,400,nullptr,nullptr,nullptr,nullptr);
    for(int i=1;i<argc;i++){
        wprintf(L"%s ",argv[i]);fflush(stdout);
        tone.mode=2;bool ok=player.open(argv[i]);printf("EQ=%d ",int(tone.ready)); Sleep(350);
        auto t=player.pos();auto multi=player.track(1,false);
        bool image=player.snapshot(L"frame.png");
        bool speed=player.speed(125);
        player.play(false);auto seek=player.jump(1100);Sleep(80);
        wprintf(L"ok=%d err=%s V=%d A=%d sub=%d %ldx%ld %lld/%lld seek=%d:%lld png=%d rate=%d track=%.4s -> %.4s\n",
         ok,lastError.c_str(),player.hasVideo,player.hasAudio,!!player.sub,player.vw,player.vh,t,player.duration,seek,player.pos(),image,speed,multi.c_str(),player.track(1,true).c_str());
        fflush(stdout);player.close();rate=100;
    }
    GdiplusShutdown(tok);CoUninitialize();
}


