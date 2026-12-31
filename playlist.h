#pragma once
static bool mediaExtension(const fs::path& p){
    static const wstring known=L"|.mp4|.mkv|.mov|.m4v|.avi|.webm|.wmv|.flv|.ts|.m2ts|.mpg|.mpeg|.mxf|.vob|.3gp|.mp3|.m4a|.aac|.opus|.ogg|.flac|.alac|.ape|.wma|.wav|.ac3|.aiff|.mka|.mp2|.m4b|.dts|.ogv|.mts|.asf|.divx|.m2v|.hevc|.h264|.av1|.amr|.aif|.wv|";
    auto ext=p.extension().wstring();for(auto& c:ext)c=towlower(c);
    return !ext.empty()&&known.find(L"|"+ext+L"|")!=wstring::npos;
}
static void importPath(const fs::path& file){
    if(files.size()>=9999)return;
    error_code ec;
    if(fs::is_directory(file,ec)){
        auto start=files.size();
        fs::directory_iterator it(file,fs::directory_options::skip_permission_denied,ec),end;
        for(;!ec&&it!=end&&files.size()<9999;it.increment(ec)){
            error_code ignored;
            if(mediaExtension(it->path())&&it->is_regular_file(ignored))files.push_back(it->path().wstring());
        }
        sort(files.begin()+start,files.end(),[](auto&a,auto&b){return _wcsicmp(a.c_str(),b.c_str())<0;});
        if(files.size()==start)notify(L"В папке нет медиафайлов");return;
    }
    if(!fs::is_regular_file(file,ec))return;
    auto ext=file.extension().wstring();
    if(_wcsicmp(ext.c_str(),L".m3u8")&&_wcsicmp(ext.c_str(),L".m3u")){
        files.push_back(file.wstring());return;
    }
    // Local entries only. Do not follow URLs or recursively resolve playlists.
    if(fs::file_size(file,ec)>4*1024*1024||ec){notify(L"Список слишком большой");return;}
    ifstream in(file,ios::binary);string row;auto start=files.size();
    while(files.size()<9999&&getline(in,row)){
        if(row.rfind("\xef\xbb\xbf",0)==0)row.erase(0,3);
        if(!row.empty()&&row.back()=='\r')row.pop_back();
        if(row.empty()||row[0]=='#'||row.size()>32000||row.find('\0')!=string::npos)continue;
        auto line=fromUtf8(row.data(),int(row.size()));
        if(line.find(L"://")!=wstring::npos||line.rfind(L"\\\\",0)==0||line.rfind(L"//",0)==0)continue;
        auto entry=(file.parent_path()/line).lexically_normal();
        if(mediaExtension(entry)&&fs::is_regular_file(entry,ec))files.push_back(entry.wstring());
    }
    if(files.size()==start)notify(L"Нет доступных локальных файлов");
}
static bool saveList(const fs::path& path){
    ofstream out(path,ios::binary);out<<"#EXTM3U\r\n";
    for(auto& item:files){
        if(item.find(L"://")!=wstring::npos)continue;
        auto s=fs::path(item).u8string();out<<s<<"\r\n";
    }
    out.close();return !out.fail();
}
static void savePlaylist(){
    if(none_of(files.begin(),files.end(),[](auto& s){return s.find(L"://")==wstring::npos;})){
        notify(L"Добавь локальные файлы");return;
    }
    wchar_t path[2048]=L"PlayerQV.m3u8";
    OPENFILENAMEW o{sizeof(o)};o.hwndOwner=win;o.lpstrFile=path;o.nMaxFile=2048;
    o.lpstrFilter=L"M3U8\0*.m3u8\0\0";o.lpstrDefExt=L"m3u8";o.Flags=OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT;
    if(!GetSaveFileNameW(&o))return;
    if(_wcsicmp(fs::path(path).extension().c_str(),L".m3u8")){notify(L"Выбери расширение .m3u8");return;}
    notify(saveList(path)?L"Список локальных файлов сохранён":L"Не удалось записать список");
}

static int chooseFolder(){
    ComPtr<IFileOpenDialog> dialog;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))))return -1;
    DWORD flags=0;dialog->GetOptions(&flags);
    dialog->SetOptions(flags|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT|FOS_NOCHANGEDIR);
    dialog->SetTitle(L"Открыть папку с медиафайлами");
    ComPtr<IShellItem> selected;
    if(FAILED(dialog->Show(win))||FAILED(dialog->GetResult(&selected)))return -1;
    PWSTR path=nullptr;if(FAILED(selected->GetDisplayName(SIGDN_FILESYSPATH,&path)))return -1;
    int start=int(files.size());importPath(path);CoTaskMemFree(path);
    return start<int(files.size())?start:-1;
}
