#pragma once
static HANDLE gifProcess=nullptr;
static bool startGif(const wstring& src,const wstring& target,i64 ms){
    if(gifProcess||src.find(L"://")!=wstring::npos||src.find(L'"')!=wstring::npos||target.find(L'"')!=wstring::npos)return false;
    auto exe=lav+L"ffmpeg.exe";
    wstring cmd=L"\""+exe+L"\" -nostdin -v error -y -ss "+to_wstring(ms/1000.)+L" -i \""+src+
        L"\" -t 5 -an -vf fps=12,scale=480:-2 -loop 0 -f gif \""+target+L"\"";
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION p{};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,nullptr,nullptr,&si,&p))return false;
    CloseHandle(p.hThread);gifProcess=p.hProcess;return true;
}
static void gifDialog(){
    if(!player.hasVideo||player.name.find(L"://")!=wstring::npos){notify(L"Открой локальное видео");return;}
    if(gifProcess){notify(L"GIF уже создаётся");return;}
    wchar_t path[2048]=L"PlayerQV.gif";
    OPENFILENAMEW o{sizeof(o)};o.hwndOwner=win;o.lpstrFile=path;o.nMaxFile=2048;
    o.lpstrFilter=L"GIF\0*.gif\0\0";o.lpstrDefExt=L"gif";o.Flags=OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT;
    i64 pos=player.pos();
    if(GetSaveFileNameW(&o))notify(startGif(player.name,path,pos)?L"Создаю GIF…":L"Не удалось запустить FFmpeg");
}
static void pollGif(){
    if(!gifProcess||WaitForSingleObject(gifProcess,0)!=WAIT_OBJECT_0)return;
    DWORD code=1;GetExitCodeProcess(gifProcess,&code);
    CloseHandle(gifProcess);gifProcess=nullptr;
    notify(code==0?L"GIF сохранён":L"Ошибка создания GIF");actions.push_back(0);
}
static void info(){
    if(player.name.empty()){notify(L"Сначала открой файл");return;}
    wstring s=leaf(player.name)+L"\n\nДлительность    "+timeStr(player.duration);
    if(player.hasVideo)s+=L"\nВидео    "+to_wstring(player.vw)+L" × "+to_wstring(player.vh)+L" · LAV Video / VMR9";
    if(player.hasAudio)s+=L"\nАудио    "+player.track(1,false)+L"\nLAV Audio";
    if(player.sub)s+=L"\nСубтитры    "+player.track(2,false);
    if(!caps.empty())s+=L"\nSRT    "+to_wstring(caps.size())+L" строк";
    MessageBoxW(win,s.c_str(),L"PlayerQV · Данные файла",MB_OK);
}
static void help(){
    MessageBoxW(win,L"Ctrl+Shift+O     Папка\nCtrl+O     Открыть файл или плейлист\nCtrl+S     Сохранить очередь M3U8\nCtrl+V     Прямая ссылка из буфера\nПробел    Пауза или старт\n← / →      Перемотка\n↑ / ↓       Громкость\nM             Звук\nP / N        Предыдущий / следующий\nX              Скорость · потяни 1× для шага 5%\nR              Повтор\nB              Начало, конец и сброс A–B\nA              Аудиодорожка\nT              Встроенные субтитры\nL              Загрузить SRT\n[ / ]           Сдвиг SRT\nC / G        Кадр PNG / ролик GIF\nQ / S        Очередь / настройки\nF / Esc     Полный экран / выход",L"PlayerQV · Управление",MB_OK);
}

static bool properties(HWND owner,IBaseFilter* filter,bool display){
    if(!filter)return false;
    ComPtr<ISpecifyPropertyPages> pages;
    if(FAILED(filter->QueryInterface(IID_PPV_ARGS(&pages))))return false;
    CAUUID ids{};
    if(FAILED(pages->GetPages(&ids))||!ids.cElems)return false;
    HRESULT hr=S_OK;
    if(display){
        IUnknown *target=filter;
        hr=OleCreatePropertyFrame(owner,0,0,L"PlayerQV",1,&target,ids.cElems,ids.pElems,0,0,nullptr);
    }
    CoTaskMemFree(ids.pElems);
    return SUCCEEDED(hr);
}
static void showDecoder(int cmd){
    auto f=cmd==57?player.vd:cmd==58?player.ad:player.source;
    if(!properties(win,f.Get(),false)){notify(L"Открой подходящий файл");return;}
    if(MessageBoxW(win,L"Открыть системные свойства фильтра LAV?\nИзменения могут затронуть другие плееры. Некоторые параметры применяются при следующем открытии файла.",L"PlayerQV · Фильтры",MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return;
    if(!properties(win,f.Get(),true))notify(L"Свойства недоступны");
}
