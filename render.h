#pragma once
static void endFrame(int mark){
    if(mark>=0&&player.duration>0)box(23+int((W-48)*double(mark)/player.duration),H-109,3,14,violet,1);
    if(focused&&none_of(hits.begin(),hits.end(),[](const Hit& a){return a.id==focused;}))focused=0;
    if(focused){
        for(auto& a:hits)if(a.id==focused)rim(a.x-1,a.y-1,a.w+2,a.h+2,min(18,a.h/2),hot,1.5f);
    }
    if(drag==65)speedDial();
    wstring msg=toast;
    if(msg.empty()&&!drag&&hints.count(over)&&!(player.name.empty()&&over==1))msg=hints.at(over);
    if(!msg.empty()&&(!hidden||panel)&&drag!=65){
        int w=min(550,40+int(msg.size())*8);
        int x=(W-w)/2,y=player.name.empty()?66:H-92;
        box(x,y,w,24,Color(248,36,45,71),12);label(msg,x,y,w,24,13,white,1);
    }
    dc.reset();updateCaption();
    InvalidateRect(win,nullptr,FALSE);UpdateWindow(win);
}
extern "C" void qv_draw(int id,int style,int x,int y,int w,int h,int g,const char* data,size_t n){
    if(id)hits.push_back({id,x,y,w,h});
    auto s=fromUtf8(data,int(n));bool hover=id&&id==over;
    if(style>=1&&style<=4&&id){
        if(hover||style>1)box(x,y,w,h,id==18?Color(255,186,48,79):Color(255,35,46,72),12);
        if(id==28)label(L"A·B",x,y,w,h,14,style>1?hot:pale,1,1);
        else glyph(style==3?0xE8ED:g,x,y,w,h,id>=16&&id<=18?12:id==6||id==7?16:18,style>1?hot:white);
    }else if(style==3){
        logo(x,y+4);label(s,x+39,y-1,w-39,h,21,white,0,1);
    }else if(style==5||style==8)launchAction(id,x,y,w,h,g,s,hover);
    else if(style==6)label(s,x,y,w,h,15,pale,1);
    else if(style==7)label(s,x,y,w,h,20,white,0,1);
    else if(style==9){
        ink(x,y,w,h,27,hover?Color(255,77,201,255):Color(255,47,159,251),Color(255,132,75,251));
        rim(x,y,w,h,27,Color(120,183,219,255));
        playMark(x+27,y+27,g==0xE768);
    }else if(style==10){
        box(x,y,w,h,Color(255,15,20,35));box(x,y,1,h,line);
        if(g>1)box(x+18,y+59,w-36,34,bg,11);
    }else if(style==11||style==16)optionRow(id,x,y,w,h,style==16?player.track(g,false):s,hover);
    else if(style==12)optionValue(x,y,w,h,s);
    else if(style==13||style==14)queueRow(x,y,w,h,g,style==14,hover);
    else if(style==15){
        if(!g||hover)box(x,y,w,h,!g?Color(255,42,55,89):card,10);
        label(s,x,y,w,h,14,!g?hot:hover?white:pale,1,1);
    }else if(style==17)label(leaf(player.name),x,y,w,h,15,pale,0,1);
    else if(style==18){
        label(player.running?L"СЕЙЧАС ИГРАЕТ":L"ПАУЗА",x,y-26,w,25,12,hot,1,1);
        label(leaf(player.name),x,y,w,h,26,white,1,1);
    }else if(style==20)timeRail(x,y,w,h,g);
    else if(style==21)timeCounter(x,y,w,h);
    else if(style==22){
        int p=muted?0:volume*w/100;
        box(x,y+h/2-2,w,4,line,2);box(x,y+h/2-2,p,4,hot,2);
        box(x+p-5,y+h/2-5,10,10,white,5);
    }else if(style==23)deck(x,y,w,h);
    else if(style==24)drawNav(id,x,y,w,h,g,s,hover);
    else if(style==25){
        box(x,y,w,h,hover?line:card,12);
        label(multiplier(rate),x,y,w,h,14,rate==100?white:hot,1,1);
    }else if(style==26)box(x,y,w,h,Color(222,11,17,34),h/2);
}
static void progress(int a,int b){
    if(!buffer||IsIconic(win)||player.name.empty())return;
    dc.reset(Graphics::FromImage(buffer.get()));
    dc->ScaleTransform(scale,scale);
    dc->SetSmoothingMode(SmoothingModeAntiAlias);
    dc->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    box(17,H-110,W-34,17,bg);box(23,H-65,178,38,bg);
    timeRail(24,H-114,W-48,24,a);timeCounter(25,H-65,174,38);
    if(b>=0&&player.duration>0)box(23+int((W-48)*double(b)/player.duration),H-109,3,14,violet,1);
    dc.reset();updateCaption();
    RECT r{0,int((H-110)*scale),LONG(ceil(W*scale)),LONG(ceil(H*scale))};
    InvalidateRect(win,&r,FALSE);UpdateWindow(win);
}
