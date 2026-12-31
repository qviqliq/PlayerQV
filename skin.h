#pragma once
// Shared buttons and timeline primitives use logical pixels.
static Color card(255,21,26,44),line(255,43,51,74),violet(255,165,147,255);
static void rounded(GraphicsPath& p,int x,int y,int w,int h,int r){
    int d=min({r*2,w,h});
    p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
    p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
}
static void rim(int x,int y,int w,int h,int r,Color c,float weight=1.f){
    GraphicsPath p;rounded(p,x,y,w,h,r);Pen stroke(c,weight);dc->DrawPath(&stroke,&p);
}
static void ink(int x,int y,int w,int h,int r,Color a,Color b){
    if(w<=0)return;
    GraphicsPath p;rounded(p,x,y,w,h,r);
    LinearGradientBrush fill(Point(x,y),Point(x+w,y+h/3),a,b);
    fill.SetWrapMode(WrapModeTileFlipXY);dc->FillPath(&fill,&p);
}
static void logo(int x,int y){
    if(!icon)return;
    auto d=dc->GetHDC();int side=int(33*scale);
    DrawIconEx(d,int(x*scale),int(y*scale),icon,side,side,0,nullptr,DI_NORMAL);
    dc->ReleaseHDC(d);
}
static void playMark(int x,int y,bool play){
    SolidBrush fill(white);
    if(play){
        GraphicsPath p;
        p.AddBezier(x-7,y-9,x-7,y-12,x-5,y-12,x-3,y-11);
        p.AddLine(x-3,y-11,x+11,y-2);p.AddBezier(x+11,y-2,x+13,y-1,x+13,y+1,x+11,y+2);
        p.AddLine(x+11,y+2,x-3,y+11);p.AddBezier(x-3,y+11,x-5,y+12,x-7,y+12,x-7,y+9);
        p.CloseFigure();dc->FillPath(&fill,&p);
    }else{
        box(x-8,y-10,6,20,white,3);box(x+2,y-10,6,20,white,3);
    }
}
static wstring multiplier(int pct){
    wstring s=to_wstring(pct/100);
    if(pct%100){s+=L",";s+=to_wstring(pct/10%10);if(pct%10)s+=to_wstring(pct%10);}
    return s+L"×";
}
static void speedDial(){
    int gap=W<970?37:48;
    int x=W/2-gap*4-64,right=W/2+gap*3+28,y=H-47;
    int w=right-x;
    box(x-2,y-34,w+5,68,bg);
    box(x,y-31,w,62,card,18);rim(x,y-31,w,62,18,line);
    label(multiplier(displayRate),x+4,y-23,75,46,19,hot,1,1);
    for(int k=0;k<=30;k++){
        int px=x+93+(w-114)*k/30,v=50+5*k,bar=k%5?8:16;
        if(v==displayRate)bar=24;
        box(px,y-6-bar/2,v==displayRate?4:2,bar,v==displayRate?hot:v<displayRate?violet:Color(255,96,108,143),1);
        if(k%5==0)label(multiplier(v),px-23,y+6,48,20,11,v==displayRate?white:pale,1,1);
    }
}
static void timeRail(int x,int y,int w,int h,int a){
    bool moving=drag==20,pointing=(over==20&&hoverX>=0)||moving;
    double now=player.duration?clamp(double(player.pos())/player.duration,0.,1.):0;
    double target=moving?slider/10000.:clamp(double(hoverX-x)/w,0.,1.);
    int pos=int((moving?target:now)*w),cy=y+h/2;
    int size=pointing?6:4;
    box(x,cy-size/2,w,size,Color(255,48,56,80),3);
    if(pos>0)ink(x,cy-size/2,pos,size,3,Color(255,69,218,255),Color(255,153,99,255));
    for(int k=1;k<10;k++)box(x+w*k/10,cy-2,1,4,Color(135,10,13,24));
    if(pointing&&player.duration>0){
        int dx=x+int(target*w);
        box(dx-1,cy-7,2,14,white,1);
    }
    if(a>=0&&player.duration>0)box(x+int(w*double(a)/player.duration),cy-7,3,14,hot,1);
    box(x+pos-5,cy-5,10,10,white,5);
}
static void timeCounter(int x,int y,int w,int h){
    bool moving=drag==20||over==20;
    i64 p=player.pos();
    if(moving){
        double u=drag==20?slider/10000.:clamp(double(hoverX-24)/(W-48),0.,1.);
        p=i64(player.duration*u);
    }
    auto t=timeStr(p);
    int left=t.size()>5?70:48;
    label(t,x,y,left,h,15,moving?hot:white,0,1);
    label(L"/  "+timeStr(player.duration),x+left+2,y,w-left-2,h,14,pale);
}
static void deck(int x,int y,int w,int h){
    box(x-3,y-3,w+6,h+6,Color(48,5,8,22),h/2+3);
    ink(x,y,w,h,h/2,Color(240,18,34,56),Color(240,30,21,52));
    rim(x,y,w,h,h/2,Color(95,178,204,255));
}
static void launchAction(int id,int x,int y,int w,int h,int g,const wstring& text,bool hover){
    if(id==1){
        ink(x,y,w,h,h/2,hover?Color(255,79,191,255):Color(255,39,150,250),
            hover?Color(255,143,107,255):Color(255,110,79,245));
        rim(x,y,w,h,h/2,Color(100,200,222,255));
    }else if(hover)box(x,y,w,h,Color(55,167,173,242),h/2);
    if(id==63){
        Pen p(white,1.55f);p.SetLineJoin(LineJoinRound);
        int tx=x+14,ty=y+h/2-7;
        Point pts[]={{tx,ty},{tx+7,ty},{tx+10,ty+3},{tx+18,ty+3},{tx+18,ty+15},{tx,ty+15}};
        dc->DrawPolygon(&p,pts,6);dc->DrawLine(&p,tx,ty+6,tx+18,ty+6);
    }else glyph(g,x+(id==1?15:9),y,28,h,18,white);
    label(text,x+(id==1?48:40),y,w-(id==1?50:41),h,16,white,0,1);
}
static void drawNav(int id,int x,int y,int w,int h,int g,const wstring& text,bool hover){
    bool chosen=id==64?panel==0:id==14?panel==1:panel>1;
    if(chosen||hover)box(x,y,w,h,chosen?Color(255,42,53,83):Color(190,34,42,64),h/2);
    glyph(g,x+11,y,24,h,15,chosen?hot:pale);
    label(text,x+38,y,w-40,h,14,chosen?white:pale,0,1);
}
static void optionRow(int id,int x,int y,int w,int h,wstring text,bool hover){
    if(hover)box(x,y,w,h,Color(255,31,40,62),9);
    else box(x+10,y+h,w-20,1,Color(255,32,40,62));
    if(id==35||id==38){
        if(text==L"—")text=id==35?L"Нет аудиодорожек":L"Нет встроенных субтитров";
        glyph(id==35?0xE8D6:0xE7F0,x+6,y,26,h,16,hot);
        label(text,x+38,y,w-56,h,14,white);
    }else label(text,x+7,y,152,h,14,white);
}
static void optionValue(int x,int y,int w,int h,const wstring& s){
    if(s==L"Вкл"||s==L"Выкл"){
        bool yes=s==L"Вкл";
        int right=x+w-39;
        box(right,y+10,39,20,yes?Color(255,92,99,246):Color(255,55,66,92),10);
        box(right+(yes?22:3),y+13,14,14,yes?white:pale,7);
    }else label(s,x,y,w,h,14,hot,2,1);
}
static void queueRow(int x,int y,int w,int h,int index,bool active,bool hover){
    if(index<0||index>=int(files.size()))return;
    if(active||hover)box(x,y,w,h,active?Color(255,33,45,78):card,10);
    if(active){
        for(int k=0;k<4;k++){
            int bar=player.running?int(6+(k*11)%13):5;
            box(x+12+k*4,y+h/2-bar/2,2,bar,hot,1);
        }
    }else label(to_wstring(index+1),x+1,y,36,h,13,pale,1,1);
    label(leaf(files[index]),x+38,y,w-42,h,14,active?hot:white,0,1);
}
