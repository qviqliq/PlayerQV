#pragma once
// Optional, per-user registration. Windows owns the choice of the default app.
static bool putSetting(const wstring& key,const wchar_t* name,const wstring& value){
    return RegSetKeyValueW(HKEY_CURRENT_USER,key.c_str(),name,REG_SZ,value.c_str(),DWORD((value.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
static void defaultApps(){
    const wstring base=L"Software\\PlayerQV\\Capabilities";
    const wstring prog=L"Software\\Classes\\PlayerQV.Media";
    const wstring apps=L"Software\\RegisteredApplications";
    const wstring command=L"\""+appFile+L"\" \"%1\"";
    wchar_t old[32768]{};DWORD length=sizeof(old);
    bool registered=RegGetValueW(HKEY_CURRENT_USER,(prog+L"\\shell\\open\\command").c_str(),nullptr,RRF_RT_REG_SZ,nullptr,old,&length)==ERROR_SUCCESS && old==command;
    if(registered){
        int action=MessageBoxW(win,L"Да — выбрать форматы в параметрах Windows.\nНет — убрать регистрацию PlayerQV для этого пользователя.\nОтмена — ничего не менять.",L"PlayerQV · Приложения по умолчанию",MB_YESNOCANCEL|MB_ICONQUESTION);
        if(action==IDCANCEL)return;
        if(action==IDNO){
            if(MessageBoxW(win,L"Убрать PlayerQV из списка приложений по умолчанию? Файлы останутся на месте.",L"PlayerQV",MB_OKCANCEL|MB_ICONQUESTION)!=IDOK)return;
            auto a=RegDeleteKeyValueW(HKEY_CURRENT_USER,apps.c_str(),L"PlayerQV");
            auto b=RegDeleteTreeW(HKEY_CURRENT_USER,base.c_str());
            auto c=RegDeleteTreeW(HKEY_CURRENT_USER,prog.c_str());
            SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
            notify(a||b||c?L"Проверь регистрацию в параметрах Windows":L"Регистрация удалена");return;
        }
    }else if(MessageBoxW(win,L"Добавить PlayerQV в список приложений Windows для текущего пользователя?\n\nСначала помести папку плеера в постоянное место. В следующем окне ты сам выберешь форматы.",L"PlayerQV",MB_OKCANCEL|MB_ICONQUESTION)!=IDOK)return;
    wstring iconPath=L"\""+appFile+L"\",0";
    bool ok=putSetting(prog,nullptr,L"Медиафайл PlayerQV")&&
        putSetting(prog+L"\\DefaultIcon",nullptr,iconPath)&&
        putSetting(prog+L"\\shell\\open\\command",nullptr,command)&&
        putSetting(base,L"ApplicationName",L"PlayerQV")&&
        putSetting(base,L"ApplicationIcon",iconPath)&&
        putSetting(base,L"ApplicationDescription",L"Видео и аудио с поддержкой нескольких дорожек и субтитров");
    for(auto ext:{L".mp4",L".mkv",L".avi",L".mov",L".m4v",L".webm",L".wmv",L".mpg",L".mpeg",L".ts",L".m2ts",L".vob",L".flv",L".3gp",L".mp3",L".m4a",L".flac",L".wav",L".ogg",L".opus",L".wma",L".ape",L".aac",L".mka",L".ac3",L".aiff",L".m3u",L".m3u8"})
        ok=ok&&putSetting(base+L"\\FileAssociations",ext,L"PlayerQV.Media");
    if(!ok||!putSetting(apps,L"PlayerQV",base)){notify(L"Не удалось зарегистрировать PlayerQV");return;}
    SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
    if((INT_PTR)ShellExecuteW(win,L"open",L"ms-settings:defaultapps?registeredAppUser=PlayerQV",nullptr,nullptr,SW_SHOWNORMAL)<=32)
        ShellExecuteW(win,L"open",L"ms-settings:defaultapps",nullptr,nullptr,SW_SHOWNORMAL);
}

