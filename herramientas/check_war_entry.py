"""Exercise the local server's war admission code with a deterministic event clock."""
from pathlib import Path
import subprocess
import tempfile

SERVER = Path(__file__).resolve().parents[2] / "server-src/src/game/input_login.cpp"

STUBS = r"""
#include <cassert>
#include <cstdio>
#include <unordered_set>
using DWORD=unsigned;
enum { PHASE_LOADING, PHASE_GAME, PHASE_CLOSE };
struct Character {
    long map=1100000;
    DWORD pid=1;
    long GetMapIndex(){return map;}
    DWORD GetPlayerID(){return pid;}
} ch;
using LPCHARACTER=Character*;
struct Desc {
    int phase=PHASE_LOADING;
    DWORD GetHandle(){return 42;}
    bool IsPhase(int p){return p==phase;}
    void SetPhase(int p){phase=p;}
    LPCHARACTER GetCharacter(){return &ch;}
} desc;
using LPDESC=Desc*;
bool connected=true,exists=true,loaded=false;
struct DESC_MANAGER {
    static DESC_MANAGER& instance(){static DESC_MANAGER x;return x;}
    LPDESC FindByHandle(DWORD handle){return connected&&handle==42?&desc:nullptr;}
};
struct CWarMapManager {
    static CWarMapManager& instance(){static CWarMapManager x;return x;}
    bool Find(long map){return exists&&IsWarMap(map);}
    bool IsWarMap(long map){return map/10000==110||map/10000==111;}
};
namespace quest {
struct CQuestManager {
    static CQuestManager& instance(){static CQuestManager x;return x;}
    CQuestManager* GetPCForce(DWORD){return this;}
    bool IsLoaded(){return loaded;}
};
}
struct CInputLogin {void Entergame(LPDESC,const char*);} login;
DWORD now=0;
DWORD get_dword_time(){return now;}
struct Event {void* info=nullptr;} timer;
#define EVENTINFO(name) struct name
#define EVENTFUNC(name) long name(Event* event,long)
#define sys_log(...) ((void)0)
#define sys_err(...) ((void)0)
template<class T> T* AllocEventInfo(){static T x;return &x;}
void event_create(long (*)(Event*,long),void* info,int delay){
    assert(!timer.info&&delay==1);timer.info=info;
}
"""
CASES = r"""
int entries=0;
static void CompleteWorldEntry(LPDESC d){++entries;d->SetPhase(PHASE_GAME);}
void enter(){login.Entergame(&desc,nullptr);}
void tick(DWORD ms){
    now+=ms;
    assert(timer.info);
    if(!war_entry_event(&timer,1))timer.info=nullptr;
}
void reset(){
    assert(!timer.info&&pendingWarEntries.empty());
    ch={};desc={};connected=exists=true;loaded=false;entries=0;
}
int main(){
    enter();enter();tick(100);
    assert(entries==0&&desc.IsPhase(PHASE_LOADING));
    loaded=true;tick(40);enter();assert(entries==1);reset();
    puts("PASS delayed flags + duplicate entry");
    ch.map=1110000;loaded=true;enter();assert(entries==1);reset();
    ch.map=1;enter();assert(entries==1);reset();
    ch.map=3520000;enter();assert(entries==1);reset();
    puts("PASS ready flag war, town and unrelated dungeon");
    enter();connected=false;tick(40);assert(entries==0);reset();
    enter();++ch.pid;loaded=true;tick(40);assert(entries==0);reset();
    enter();++ch.map;loaded=true;tick(40);assert(entries==0);reset();
    enter();desc.phase=PHASE_CLOSE;tick(40);assert(entries==0);reset();
    puts("PASS disconnect, changed character, changed map and closed phase");
    enter();exists=false;tick(40);assert(!entries&&desc.IsPhase(PHASE_CLOSE));reset();
    enter();tick(14999);assert(!entries&&timer.info);tick(1);
    assert(!entries&&desc.IsPhase(PHASE_CLOSE));reset();
    puts("PASS destroyed map and 15 second timeout");
}
"""


def main():
    source=SERVER.read_bytes()
    start=source.index(b"static void CompleteWorldEntry(LPDESC d);")
    end=source.index(b"static void CompleteWorldEntry(LPDESC d)",start+1)
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)/"entry.cpp"
        path.write_text(STUBS+source[start:end].decode("ascii")+CASES,encoding="ascii")
        subprocess.run(["cl","/nologo","/std:c++17","/EHsc",path.name],cwd=tmp,check=True)
        subprocess.run([str(path.with_suffix(".exe"))],cwd=tmp,check=True)


if __name__=="__main__":
    main()

