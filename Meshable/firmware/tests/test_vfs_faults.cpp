// Linux host-only syscall fault injection; never linked into firmware.
#include "storage/vfs_sd.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
using namespace meshable::pager_storage;
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed at "<<__LINE__<<": " #x<<'\n';return false;}}while(false)
enum class Fault { none, short_read, short_write, sync, close_after_write, readback, final_scan };
static Fault fault=Fault::none;
static int write_fd=-1;
static bool wrote=false;
static unsigned after_write_reads=0,hits=0;
extern "C" ssize_t __real_read(int,void*,size_t);
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_fsync(int);
extern "C" int __real_close(int);
extern "C" ssize_t __wrap_read(int fd,void* buf,size_t n){
    if(fault==Fault::short_read&&n>1){fault=Fault::none;++hits;return __real_read(fd,buf,n-1);}
    const auto got=__real_read(fd,buf,n);
    if(wrote&&got>0){++after_write_reads;
        if((fault==Fault::readback&&after_write_reads==1)||(fault==Fault::final_scan&&after_write_reads==3)){
            static_cast<unsigned char*>(buf)[0]^=1;fault=Fault::none;++hits;
        }
    }
    return got;
}
extern "C" ssize_t __wrap_write(int fd,const void* buf,size_t n){
    write_fd=fd;wrote=true;
    if(fault==Fault::short_write&&n>1){fault=Fault::none;++hits;return __real_write(fd,buf,n-1);}
    return __real_write(fd,buf,n);
}
extern "C" int __wrap_fsync(int fd){
    if(fault==Fault::sync&&fd==write_fd){fault=Fault::none;++hits;errno=EIO;return -1;}
    return __real_fsync(fd);
}
extern "C" int __wrap_close(int fd){
    const int result=__real_close(fd);
    // Simulate an uncertain reported completion after actually closing the host fd.
    if(fault==Fault::close_after_write&&fd==write_fd){fault=Fault::none;++hits;errno=EIO;return -1;}
    return result;
}
class Owner final:public MountedMediaPort {
public:
    MountedIdentity identity{1,{1},true};bool held{},inhibited{};unsigned claims{},releases{},recoveries{};
    bool claim()noexcept override{if(held||inhibited)return false;held=true;++claims;return true;}
    bool observe(MountedIdentity& out)noexcept override{if(!held||inhibited)return false;out=identity;return true;}
    bool missing(const char* path)noexcept override{struct stat st{};return held&&!inhibited&&::stat(path,&st)<0&&errno==ENOENT;}
    bool relinquish()noexcept override{held=false;++releases;return true;}
    void recovery_required()noexcept override{inhibited=true;++recoveries;}
};
static std::vector<char> bytes(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
static bool scenario(Fault mode,bool workspace){
    char dir[]="/tmp/meshable-vfs-fault-XXXXXX";CHECK(::mkdtemp(dir));
    struct Cleanup{const char* p;~Cleanup(){std::error_code e;std::filesystem::remove_all(p,e);}} cleanup{dir};
    Owner owner;SessionAccess session(owner,owner.identity);
    VfsSdSlots prefs(session,1,dir);VfsWorkspaceSlots slots(session,1,dir);
    SdSettings settings(prefs);SdWorkspace journal(slots);SettingsBlob result{};Workspace live{};
    CHECK(settings.read(result)==StorageRead::missing);CHECK(journal.load(live)==StorageRead::missing);
    meshable::pager_app::PreferencesState p{};CHECK(settings.write(meshable::pager_app::encode_settings(p)));
    CHECK(journal.save(live));
    const auto pref_path=std::filesystem::path(dir)/"meshable-prefs-a.bin";
    const auto ws_path=std::filesystem::path(dir)/"meshable-workspace-a.bin";
    const auto old_prefs=bytes(pref_path),old_ws=bytes(ws_path);
    CHECK(old_prefs.size()==Record{}.size()&&old_ws.size()==WorkspaceRecord{}.size());
    p.mute=true;live.set_recording(true);result.fill(0x57);const auto sentinel=result;
    wrote=false;write_fd=-1;after_write_reads=hits=0;fault=mode;
    if(mode==Fault::short_read){
        if(workspace){CHECK(journal.load(live)==StorageRead::unavailable&&live.recording());}
        else {CHECK(settings.read(result)==StorageRead::unavailable&&result==sentinel);}
    }else if(workspace){CHECK(!journal.save(live)&&live.recording());}
    else {CHECK(!settings.write(meshable::pager_app::encode_settings(p)));}
    CHECK(hits==1&&fault==Fault::none&&owner.inhibited&&owner.recoveries==1);
    const auto claims=owner.claims;
    CHECK(settings.read(result)==StorageRead::unavailable&&result==sentinel);
    CHECK(journal.load(live)==StorageRead::unavailable&&live.recording());
    CHECK(!prefs.begin()&&!slots.begin()&&owner.claims==claims&&owner.releases==claims&&owner.recoveries==1);
    CHECK(bytes(pref_path)==old_prefs&&bytes(ws_path)==old_ws);
    return true;
}
int main(){
    for(auto f:{Fault::short_read,Fault::short_write,Fault::sync,Fault::close_after_write,Fault::readback})
        for(bool workspace:{false,true})if(!scenario(f,workspace))return EXIT_FAILURE;
    for(bool workspace:{false,true})if(!scenario(Fault::final_scan,workspace))return EXIT_FAILURE;
    std::cout<<"12 fault scenarios passed: actual host calls, injected reported faults, sibling inhibition and old slots preserved\n";
    return EXIT_SUCCESS;
}
