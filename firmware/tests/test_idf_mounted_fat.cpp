// Native API-shape doubles + actual host POSIX files. The latter are not routed
// through FatFs: separate direct callback tests verify the guarded sector path.
#include "../native-idf/main/idf_mounted_fat.hpp"
#include "../native-idf/main/idf_prepared_sd_platform.hpp"
#include "storage/vfs_sd.hpp"
#include "storage/storage_worker.hpp"
#include "app/runtime.hpp"
#include <filesystem>
#include <fstream>
#include <sys/wait.h>
#include <cstdlib>
#include <iostream>
#include <thread>
using namespace meshable;using namespace native_sd;using namespace pager_storage;using namespace pager_app;using namespace pager_bus;using namespace dualmesh;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";std::abort();}}while(false)
struct Owner final:PreparedSdOwner {
    PreparedSdConditions evidence{7,12,1,true,true,true,true,true,true,true};
    bool held{},allowed{true},fat_allowed{true},inhibited{},finish_ok{true};unsigned faults{},finishes{},window_checks{};SpiGate* during_finish{};
    bool claim_prepared(std::uint64_t g)noexcept override{if(!allowed||held||g!=7)return false;held=true;return true;}
    PreparedSdConditions snapshot()noexcept override{return evidence;}
    bool public_fat_window(std::uint64_t g,const char* path)noexcept override{++window_checks;return held&&!inhibited&&fat_allowed&&g==7&&path&&path[0]=='/';}
    bool finish_prepared(std::uint64_t g,std::uint64_t e)noexcept override{++finishes;if(!held||!finish_ok||g!=7||e!=evidence.edge_epoch)return false;held=false;if(during_finish)during_finish->radio_pending(true);return true;}
    void latch_recovery()noexcept override{++faults;inhibited=true;}
};
struct Fixture {
    FakeI2cDevice dev;Owner owner;IdfSdDetect detector{&dev,IdfSdDetect::ActiveLevel::low};
    IdfPreparedSdPlatform platform{owner,detector};SpiGate gate;IdfOfflineSdBoard board{platform};IdfSdSession raw{board,gate};IdfMountedFat fat{raw};
    Fixture(){dev.registers[7]=4;}
};
static unsigned volume_start_for_bridge{};
// Bridge actual journal write/sync calls to the mocked sector boundary. This
// is an authorization probe, not a filesystem emulator or FAT data mapping.
static bool bridge_journal{};
static unsigned bridged_writes{},bridged_syncs{};
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_fsync(int);
extern "C" ssize_t __wrap_write(int fd,const void* buf,size_t n){
    if(bridge_journal&&(n==Record{}.size()||n==WorkspaceRecord{}.size())){
        std::array<BYTE,512> sample{};std::memcpy(sample.data(),buf,n<512?n:512);
        CHECK(sdk_fat_stub::disk.write(0,sample.data(),volume_start_for_bridge,1)==RES_OK);++bridged_writes;
    }
    return __real_write(fd,buf,n);
}
extern "C" int __wrap_fsync(int fd){
    if(bridge_journal){CHECK(sdk_fat_stub::disk.ioctl(0,CTRL_SYNC,nullptr)==RES_OK);++bridged_syncs;}
    return __real_fsync(fd);
}
static Owner* active_owner{};
static unsigned volume_start{};
static void sector(std::size_t lba,void* ptr){
    auto* data=static_cast<std::uint8_t*>(ptr);std::memset(data,0,512);
    auto put=[&](unsigned off,std::uint32_t v,unsigned len){for(unsigned k=0;k<len;++k)data[off+k]=static_cast<std::uint8_t>(v>>(8*k));};
    if(volume_start&&lba==0){data[450]=0x0c;put(454,volume_start,4);put(458,68000,4);put(510,0xaa55,2);return;}
    if(lba==volume_start||lba==volume_start+6){data[0]=0xeb;data[2]=0x90;put(11,512,2);data[13]=1;put(14,32,2);data[16]=2;put(28,volume_start,4);put(32,66583,4);put(36,513,4);put(44,2,4);put(48,1,2);put(50,6,2);put(510,0xaa55,2);}
    else if(lba==volume_start+1){put(0,0x41615252,4);put(484,0x61417272,4);put(488,0xffffffff,4);put(492,0xffffffff,4);put(508,0xaa550000,4);}
    else std::memset(data,static_cast<int>(lba&255),512);
}
class Radio final:public IProtocol{Network n_;public:explicit Radio(Network n):n_(n){}Network network()const noexcept override{return n_;}bool start()noexcept override{return true;}bool stop()noexcept override{return true;}ServiceState service(DecodedMessage&)noexcept override{return ServiceState::idle;}Error submit(const Message&)noexcept override{return Error::offline;}};
class Power final:public pager_power::RegisterIo,public pager_gauge::WordReader{public:bool read(std::uint8_t,std::uint8_t&)noexcept override{return false;}bool write(std::uint8_t,std::uint8_t)noexcept override{return false;}bool read(std::uint8_t,std::uint8_t&,std::uint8_t&)noexcept override{return false;}};
static void journals(Fixture& f,const char* path){
    SessionAccess access(f.fat,f.fat.identity());
    VfsSdSlots wrong(access,7,"/unowned");CHECK(!wrong.begin());
    VfsSdSlots ps(access,7,path);VfsWorkspaceSlots ws(access,7,path);SdSettings prefs(ps);SdWorkspace disk(ws);
    Radio mt(Network::meshtastic),mc(Network::meshcore);MessagingService messages(mt,mc);Inbox inbox;Power power;pager_monitor::Monitor monitor(power,power);Workspace w;
    Shell shell(messages,inbox,monitor,&w);Controller c(shell);StorageWorker worker(&prefs,&disk,nullptr,nullptr,&access);
    CHECK(!c.settings().load(prefs)&&c.settings().status()==SettingsStatus::missing);CHECK(disk.load(w)==StorageRead::missing);c.workspace_loaded(StorageRead::missing);
    auto p=c.settings().value();p.volume=80;CHECK(c.settings().replace(p)&&c.settings().request_save()&&worker.capture(c)&&worker.authorize(c));auto ticket=*worker.authorized_ticket();
    std::thread task([&]{CHECK(worker.execute(ticket));});task.join();CHECK(worker.publish(c)->verified);
    w.set_recording(true);CHECK(c.request_workspace_save()&&worker.capture(c)&&worker.authorize(c));ticket=*worker.authorized_ticket();task=std::thread([&]{CHECK(worker.execute(ticket));});task.join();CHECK(worker.publish(c)->verified);
    CHECK(c.settings().request_revalidation()&&worker.capture(c)&&worker.dispatch(c)&&worker.publish(c)->verified);
    Workspace saved;CHECK(disk.load(saved)==StorageRead::ok&&saved.recording());SettingsBlob b{};CHECK(prefs.read(b)==StorageRead::ok);PreferencesState decoded{};CHECK(decode_settings(b,decoded)&&decoded.volume==80);
    // A clean logical retirement is required before the prepared FAT owner
    // closes. Revocation must not call any physical teardown or write.
    CHECK(c.request_workspace_save()&&worker.capture(c)&&worker.authorize(c));
    const auto revoked=*worker.authorized_ticket();const auto writes=sdk_raw_sd_stub::writes;
    CHECK(worker.retire_media(c)&&worker.retired()&&!worker.execute(revoked)&&!worker.publish(c));
    CHECK(!c.request_workspace_save()&&!c.settings().request_save()&&!worker.capture(c)&&!c.workspace_save_requested()&&sdk_raw_sd_stub::writes==writes&&c.storage_retired());
    CHECK(fs::exists(fs::path(path)/"meshable-prefs-a.bin")&&fs::exists(fs::path(path)/"meshable-workspace-a.bin"));
}
static void clean(const char* path,bool mbr){
    using namespace sdk_fat_stub;volume_start=mbr?128:0;sdk_sd_stub::next_card.csd.capacity=70000;sdk_sd_stub::next_card.fill_sector=sector;sdk_fat_stub::fs.volbase=volume_start;
    Fixture f;CHECK(f.raw.acquire(7));const auto inspected=f.raw.inspect(7);CHECK(inspected.result==LayoutResult::fat32_candidate&&inspected.fat32_volume_sectors==66583);
    CHECK(f.fat.mount_public(7,path)&&f.fat.identity().usable()&&f.owner.held&&f.fat.stage()==IdfMountedFat::Stage::held);
    CHECK(!f.raw.release(7)&&f.raw.inspect(7).result==LayoutResult::unavailable&&!f.raw.offline_exclusive(7)&&!f.gate.may_suspend());
    IdfMountedFat another(f.raw);CHECK(!another.mount_public(7,path));CHECK(disk.status(0)==STA_NOINIT);
    CHECK(f.fat.claim()&&!f.fat.claim()&&!f.fat.close());MountedIdentity id{};CHECK(f.fat.observe(id)&&id.same(f.fat.identity()));
    std::array<BYTE,1024> buf{};auto reads=sdk_raw_sd_stub::calls;CHECK(disk.read(0,buf.data(),volume_start+32,2)==RES_OK&&sdk_raw_sd_stub::calls==reads+2&&buf[0]==32+volume_start&&buf[512]==33+volume_start);
    CHECK(disk.read(1,buf.data(),volume_start,1)==RES_NOTRDY);
    const auto write_path=std::string(path)+"/meshable-prefs-a.bin";
    CHECK(!f.fat.authorize_replace("/other/meshable-prefs-a.bin")&&f.fat.authorize_replace(write_path.c_str())&&!f.fat.authorize_replace(write_path.c_str()));
    CHECK(disk.write(0,buf.data(),volume_start+32,2)==RES_OK&&sdk_raw_sd_stub::writes==2&&sdk_raw_sd_stub::last_write==volume_start+33);
    DWORD capacity=0;WORD size=0;CHECK(disk.ioctl(0,GET_SECTOR_COUNT,&capacity)==RES_OK&&capacity==70000&&disk.ioctl(0,GET_SECTOR_SIZE,&size)==RES_OK&&size==512);
    CHECK(disk.ioctl(0,CTRL_SYNC,nullptr)==RES_OK&&sdk_raw_sd_stub::statuses==1&&disk.ioctl(0,CTRL_TRIM,&capacity)==RES_PARERR);
    CHECK(f.fat.finish_replace()&&!f.fat.finish_replace()&&!f.fat.authorize_replace(write_path.c_str()));
    auto leaf=std::string(path)+"/meshable-prefs-a.bin";CHECK(f.fat.missing(leaf.c_str())&&!f.fat.missing("/other/meshable-prefs-a.bin"));
    {std::ofstream out(std::string(path)+"/MESHABLE-PREFS-A.BIN");out<<"public";}CHECK(!f.fat.missing(leaf.c_str()));fs::remove(std::string(path)+"/MESHABLE-PREFS-A.BIN");
    CHECK(f.fat.relinquish()&&!f.fat.relinquish());CHECK(disk.write(0,buf.data(),volume_start+32,1)==RES_NOTRDY&&sdk_raw_sd_stub::writes==2);
    volume_start_for_bridge=volume_start+32;bridge_journal=true;journals(f,path);bridge_journal=false;
    CHECK(bridged_writes==2&&bridged_syncs==2&&sdk_raw_sd_stub::writes==4);
    CHECK(f.fat.close()&&f.fat.state()==IdfMountedFat::State::closed&&f.raw.state()==IdfSdSession::State::closed&&f.owner.finishes==1&&!f.owner.held&&!f.owner.faults&&f.gate.may_suspend());
    CHECK(unmounts==1&&vfs_unregisters==1&&unregisters==1&&!registered&&!vfs_registered&&sdk_sd_stub::removes==1&&sdk_bus_stub::frees==1);
    CHECK(disk.read(0,buf.data(),0,1)==RES_NOTRDY&&!f.fat.mount_public(7,path));
}
// A fresh process per poisoned registration models explicit no-recovery in this
// lifetime without a test-only reset in production code.
static void fault(const char* path,unsigned scenario){
    using namespace sdk_fat_stub;using S=IdfMountedFat::State;
    sdk_sd_stub::next_card.csd.capacity=70000;sdk_sd_stub::next_card.fill_sector=sector;Fixture f;active_owner=&f.owner;
    CHECK(f.raw.acquire(7));
    if(scenario==0){f.owner.fat_allowed=false;CHECK(!f.fat.mount_public(7,path)&&!registers&&!f.owner.faults&&f.raw.release(7));return;}
    if(scenario==1){drive_busy=true;CHECK(!f.fat.mount_public(7,path)&&!registers&&!f.owner.faults&&f.raw.release(7));return;}
    if(scenario==2){CHECK(!f.fat.mount_public(7,"/../unsafe")&&!registers&&f.raw.release(7));return;}
    if(scenario==3)register_lost=true;
    if(scenario==4)vfs_result=ESP_ERR_INVALID_STATE;
    if(scenario==5)null_fs=true;
    if(scenario==6)mount_result=FR_NO_FILESYSTEM;
    if(scenario==7)sdk_fat_stub::fs.fs_type=2;
    if(scenario==8)sdk_fat_stub::fs.volbase=1;
    if(scenario==9)during_mount=[](){++active_owner->evidence.edge_epoch;};
    if(scenario<=9){CHECK(!f.fat.mount_public(7,path)&&!sdk_raw_sd_stub::writes&&!unmounts&&!vfs_unregisters&&!unregisters&&!sdk_sd_stub::removes);}
    else {
        CHECK(f.fat.mount_public(7,path));std::array<BYTE,1024> buf{};buf.fill(0x5a);
        if((scenario>=10&&scenario<=19)||scenario>=26){CHECK(f.fat.claim());auto before=sdk_raw_sd_stub::writes;
            const auto leaf=std::string(path)+"/meshable-prefs-a.bin";
            if(scenario==10||scenario==12||scenario==13||scenario==17||scenario==27||scenario==28)CHECK(f.fat.authorize_replace(leaf.c_str()));
            if(scenario==26)CHECK(disk.write(0,buf.data(),32,1)==RES_PARERR&&sdk_raw_sd_stub::writes==before);
            if(scenario==27){CHECK(f.fat.finish_replace());CHECK(disk.write(0,buf.data(),32,1)==RES_PARERR&&sdk_raw_sd_stub::writes==before);}
            if(scenario==28)CHECK(!f.fat.relinquish()&&sdk_raw_sd_stub::writes==before);
            if(scenario==10)CHECK(disk.write(0,buf.data(),66582,2)==RES_PARERR&&sdk_raw_sd_stub::writes==before);
            if(scenario==11)CHECK(disk.read(0,buf.data(),UINT32_MAX,2)==RES_PARERR);
            if(scenario==12){sdk_raw_sd_stub::write_result=ESP_ERR_TIMEOUT;CHECK(disk.write(0,buf.data(),32,2)==RES_ERROR&&sdk_raw_sd_stub::writes==before+1);}
            if(scenario==13){sdk_raw_sd_stub::during_write=[](){++active_owner->evidence.edge_epoch;};CHECK(disk.write(0,buf.data(),32,2)==RES_ERROR&&sdk_raw_sd_stub::writes==before+1);}
            if(scenario==14){sdk_raw_sd_stub::status_result=ESP_ERR_TIMEOUT;CHECK(disk.ioctl(0,CTRL_SYNC,nullptr)==RES_ERROR);}
            if(scenario==15){f.owner.fat_allowed=false;CHECK(disk.read(0,buf.data(),32,1)==RES_ERROR&&buf[0]==0x5a);}
            if(scenario==16){sdk_sd_stub::wire_cid[0]=9;CHECK(disk.read(0,buf.data(),32,1)==RES_ERROR&&buf[0]==0x5a);}
            if(scenario==17){f.gate.radio_pending(true);CHECK(disk.write(0,buf.data(),32,1)==RES_ERROR&&sdk_raw_sd_stub::writes==before);}
            if(scenario==18){forced_stat=FR_DISK_ERR;CHECK(!f.fat.missing((std::string(path)+"/meshable-prefs-a.bin").c_str()));}
            if(scenario==19){for(unsigned i=0;i<256;++i){std::ofstream out(std::string(path)+"/x"+std::to_string(i));}CHECK(!f.fat.missing((std::string(path)+"/meshable-prefs-a.bin").c_str()));}
            CHECK(!f.fat.relinquish()&&!f.fat.close()&&!unmounts&&!sdk_sd_stub::removes);
        }else{
            if(scenario==20)unmount_result=FR_DISK_ERR;
            if(scenario==21)unregister_result=ESP_ERR_TIMEOUT;
            if(scenario==22)unregister_lost=true;
            if(scenario==23)sdk_sd_stub::remove_result=ESP_ERR_TIMEOUT;
            if(scenario==24)f.owner.finish_ok=false;
            if(scenario==25)f.owner.during_finish=&f.gate;
            CHECK(!f.fat.close());CHECK(unmounts==1&&vfs_unregisters==(scenario>=21?1u:0u)&&unregisters==(scenario>=22?1u:0u)&&sdk_sd_stub::removes==(scenario>=23?1u:0u));
        }
    }
    CHECK(f.fat.state()==S::fault&&f.owner.faults==1&&f.owner.inhibited&&f.gate.faulted()&&!f.gate.may_suspend()&&!f.fat.claim());
    std::array<BYTE,512> dst{};auto writes=sdk_raw_sd_stub::writes;CHECK(disk.read==nullptr||disk.read(0,dst.data(),0,1)==RES_NOTRDY);CHECK(sdk_raw_sd_stub::writes==writes);f.fat.recovery_required();CHECK(f.owner.faults==1&&!f.raw.release(7));
}
static void late_publication_fault(const char* path){
    sdk_sd_stub::next_card.csd.capacity=70000;sdk_sd_stub::next_card.fill_sector=sector;
    Fixture f;CHECK(f.raw.acquire(7)&&f.fat.mount_public(7,path));
    SessionAccess access(f.fat,f.fat.identity());VfsWorkspaceSlots slots(access,7,path);SdWorkspace disk(slots);
    Radio mt(Network::meshtastic),mc(Network::meshcore);MessagingService messages(mt,mc);Inbox inbox;Power power;pager_monitor::Monitor monitor(power,power);Workspace w;
    Shell shell(messages,inbox,monitor,&w);Controller c(shell);StorageWorker worker(nullptr,&disk,nullptr,nullptr,&access);
    CHECK(disk.load(w)==StorageRead::missing);c.workspace_loaded(StorageRead::missing);w.set_recording(true);
    CHECK(c.request_workspace_save()&&worker.capture(c)&&worker.dispatch(c)&&worker.phase()==StorageWorker::Phase::completed);
    CHECK(fs::exists(fs::path(path)/"meshable-workspace-a.bin"));++f.owner.evidence.edge_epoch;
    CHECK(!worker.publish(c)&&worker.retired()&&c.storage_retired()&&c.workspace_changes_pending());
    CHECK(f.owner.faults==1&&f.owner.inhibited&&!f.fat.close()&&!f.gate.may_suspend()&&!access.verify_idle());
    CHECK(!c.request_workspace_save()&&!c.settings().request_save()&&!c.request_archive_browse());
    CHECK(!sdk_fat_stub::unmounts&&!sdk_sd_stub::removes&&f.owner.faults==1);
}
// A CRC-valid malformed newest record must not be materialized by the
// prepared graph. The older exact peer remains readable, but saving stays
// inhibited; no physical repair or automatic initialization is implied.
static void semantic_recovery(const char* path){
    sdk_sd_stub::next_card.csd.capacity=70000;sdk_sd_stub::next_card.fill_sector=sector;
    Fixture f;CHECK(f.raw.acquire(7)&&f.fat.mount_public(7,path));
    SessionAccess access(f.fat,f.fat.identity());VfsWorkspaceSlots slots(access,7,path);SdWorkspace journal(slots);Workspace w,saved;
    CHECK(journal.load(saved)==StorageRead::missing);w.set_recording(true);CHECK(w.append_history(HistoryKind::received,Network::meshcore,"peer","first")&&journal.save(w));
    CHECK(w.append_history(HistoryKind::received,Network::meshcore,"peer","second")&&journal.save(w));
    WorkspaceRecord old{},bad{};CHECK(encode_workspace(w,2,bad));
    // Nonzero reserved padding in the last optional draft field, with valid CRC.
    bad[bad.size()-5]=1;workspace_put_word(bad,bad.size()-4,workspace_crc(bad));CHECK(!validate_record(bad));
    const auto newest=fs::path(path)/"meshable-workspace-b.bin",older=fs::path(path)/"meshable-workspace-a.bin";
    {std::ifstream in(older,std::ios::binary);CHECK(in.read(reinterpret_cast<char*>(old.data()),old.size()));}
    {std::ofstream out(newest,std::ios::binary|std::ios::trunc);CHECK(out.write(reinterpret_cast<const char*>(bad.data()),bad.size()));}
    CHECK(journal.load(saved)==StorageRead::recovered&&!saved.recording()&&saved.history_size()==1&&saved.history(0)->body.view()=="first");
    const auto writes=sdk_raw_sd_stub::writes;CHECK(!journal.save(w)&&sdk_raw_sd_stub::writes==writes&&f.owner.faults==0);
    WorkspaceRecord exact{};{std::ifstream in(newest,std::ios::binary);CHECK(in.read(reinterpret_cast<char*>(exact.data()),exact.size())&&exact==bad);}
    {std::ifstream in(older,std::ios::binary);CHECK(in.read(reinterpret_cast<char*>(exact.data()),exact.size())&&exact==old);}
    CHECK(f.fat.close()&&!f.owner.faults);
}
int main(){
    for(unsigned scenario=0;scenario<33;++scenario){char tmp[]="/tmp/mXXXXXX";CHECK(::mkdtemp(tmp));const pid_t pid=::fork();CHECK(pid>=0);if(pid==0){if(scenario<2)clean(tmp,scenario==1);else if(scenario==31)late_publication_fault(tmp);else if(scenario==32)semantic_recovery(tmp);else fault(tmp,scenario-2);std::exit(EXIT_SUCCESS);}int status=0;CHECK(::waitpid(pid,&status,0)==pid);fs::remove_all(tmp);if(!WIFEXITED(status)||WEXITSTATUS(status)){std::cerr<<"Scenario "<<scenario<<" failed\n";return EXIT_FAILURE;}}
    std::cout<<"33 prepared FAT owner scenarios: two successful direct/MBR workflows, 30 denied/fault cases and one CRC-valid semantic recovery; SDK doubles and independent POSIX journal/task path\n";
    return EXIT_SUCCESS;
}
