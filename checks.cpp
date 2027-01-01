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
    puts("Passed: release tags and origin, 24h schedule, preference, failure, update, 150 wallpaper selections");
}
