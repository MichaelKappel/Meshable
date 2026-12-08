#include "archive_shelf.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sys/resource.h>
#include <csignal>
using namespace meshable::simulator;
using namespace meshable::simulator::archive;
using namespace meshable::pager_app;
using namespace dualmesh;
namespace fs=std::filesystem;
#define CHECK(x) do {if(!(x)){std::cerr<<"CHECK failed: " #x " at "<<__LINE__<<'\n';std::abort();}}while(false)
static WorkspaceRecord load(const fs::path& path){WorkspaceRecord b{};std::ifstream f(path,std::ios::binary);CHECK(f.read(reinterpret_cast<char*>(b.data()),b.size())&&f.peek()==EOF);return b;}
static void write(const fs::path& path,const WorkspaceRecord& bytes){std::ofstream f(path,std::ios::binary|std::ios::trunc);CHECK(f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size()));}
static Workspace example(unsigned segment){Workspace w;w.set_recording(true);CHECK(w.put_contact(Network::meshtastic,"secret-contact","not exported"));CHECK(w.save_draft(Network::meshcore,"secret-destination","not exported"));
    for(unsigned i=0;i<history_capacity;++i){const auto n=i%2?Network::meshcore:Network::meshtastic;CHECK(w.append_history(i==1?HistoryKind::public_group:i==2?HistoryKind::public_pki:i==3?HistoryKind::queued:HistoryKind::received,n,i==1?group_fixture_label:i==2?pki_fixture_label:"Peer", "segment "+std::to_string(segment)+" message "+std::to_string(i)));}return w;}
int main(){
    char tmp[]="/tmp/meshable-archive-XXXXXX";CHECK(::mkdtemp(tmp));const fs::path root(tmp);
    struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}}cleanup{root};
    const auto state=root/"state",fault=root/"fault",other=root/"other",unsafe=root/"unsafe";CHECK(fs::create_directory(state)&&fs::create_directory(fault)&&fs::create_directory(unsafe));
    Workspace w=example(0);WorkspaceRecord record{};CHECK(encode(w,0,record));Workspace decoded{};CHECK(decode(record,0,decoded));CHECK(!decoded.recording()&&!decoded.contact_size()&&!decoded.draft()&&decoded.history_size()==history_capacity);CHECK(!decode(record,1,decoded));
    CHECK(!meshable::pager_storage::decode_workspace(record,decoded));CHECK(!encode(w,capacity,record));
    for(std::size_t i=0;i<record.size();++i){auto mutated=record;mutated[i]^=1;CHECK(!decode(mutated,0,decoded));CHECK(decoded.history_size()==history_capacity);}
    {
        MountedDirectory owner(state);meshable::pager_storage::SessionAccess access(owner,owner.identity());Shelf shelf(owner,access);Page page{};CHECK(shelf.find({},"",0,page)==Status::missing&&page.entries==0);CHECK(shelf.seal(Workspace{})==Status::empty);
        const auto revision=w.revision();CHECK(shelf.seal(w)==Status::ok&&w.revision()==revision&&w.history_size()==history_capacity);CHECK(load(state/MountedDirectory::archive_leaves[0])==record);CHECK(shelf.seal(w)==Status::duplicate);
        CHECK(shelf.find({},"SEGMENT 0",1,page)==Status::ok&&page.matches==16&&page.count==8&&page.rows[0].entry==8);CHECK(shelf.find(Network::meshtastic,"peer",0,page)==Status::ok&&page.matches==7);CHECK(shelf.find(Network::meshcore,"",0,page)==Status::ok&&page.matches==8&&page.rows[0].message.kind==HistoryKind::public_group);
        CHECK(shelf.find({},"",16,page)==Status::bad_query&&page.matches==8);CHECK(shelf.find({},std::string(33,'x'),0,page)==Status::bad_query);CHECK(shelf.find(static_cast<Network>(255),"",0,page)==Status::bad_query);
        CHECK(access.acquire(owner.identity().generation));CHECK(shelf.find({},"",0,page)==Status::unavailable);CHECK(access.release(owner.identity().generation));
        for(unsigned i=1;i<capacity;++i)CHECK(shelf.seal(example(i))==Status::ok);
        CHECK(shelf.seal(example(capacity))==Status::full);CHECK(shelf.seal(w)==Status::duplicate);CHECK(load(state/MountedDirectory::archive_leaves[0])==record);
        for(unsigned p=0;p<16;++p){CHECK(shelf.find({},"",p,page)==Status::ok&&page.entries==128&&page.matches==128&&page.count==8);for(unsigned i=0;i<page.count;++i){CHECK(page.rows[i].segment==(p*8+i)/16&&page.rows[i].entry==(p*8+i)%16);}}
        CHECK(shelf.find({},"absent",0,page)==Status::ok&&page.matches==0&&page.count==0);
        ArchiveBrowser frozen;CHECK(shelf.snapshot(frozen)==Status::ok&&frozen.entries()==128);
        // The view is explicitly a frozen capture, not a live disk index. No
        // rescan needed to navigate/refilter even if a subsequent capture fails.
        const auto last=state/MountedDirectory::archive_leaves[7];auto saved=load(last);fs::resize_file(last,1);
        CHECK(shelf.snapshot(frozen)==Status::invalid&&frozen.ready()&&frozen.entries()==128&&frozen.filter({},"SEGMENT 7")&&frozen.matches()==16);
        frozen.close();CHECK(shelf.snapshot(frozen)==Status::invalid&&!frozen.ready());
        CHECK(shelf.capture_closed(frozen)==ArchiveRead::invalid&&!frozen.ready()&&!frozen.entries());write(last,saved);
        CHECK(shelf.capture_closed(frozen)==ArchiveRead::verified&&frozen.entries()==128);
        CHECK(shelf.capture_closed(frozen)==ArchiveRead::unavailable&&frozen.entries()==128);frozen.close();
        CHECK(shelf.snapshot(frozen)==Status::ok&&frozen.matches()==128&&frozen.position()==1);
    }
    {
        MountedDirectory owner(state);meshable::pager_storage::SessionAccess access(owner,owner.identity());Shelf shelf(owner,access);Page page{};CHECK(shelf.find({},"",0,page)==Status::ok&&page.segments==8);
        const auto last=state/MountedDirectory::archive_leaves[7];auto saved=load(last);auto corrupt=saved;corrupt[3]=9;meshable::pager_storage::workspace_put_word(corrupt,corrupt.size()-4,meshable::pager_storage::workspace_crc(corrupt));write(last,corrupt);
        CHECK(shelf.find({},"",0,page)==Status::invalid&&page.segments==8);CHECK(shelf.seal(example(9))==Status::invalid);write(last,saved);
        fs::resize_file(last,1);CHECK(shelf.find({},"",0,page)==Status::invalid);write(last,saved);
        const auto first=state/MountedDirectory::archive_leaves[0];fs::remove(first);CHECK(shelf.find({},"",0,page)==Status::invalid);write(first,record);
        fs::rename(state,other);CHECK(fs::create_directory(state));CHECK(shelf.find({},"",0,page)==Status::unavailable&&fs::is_empty(state));CHECK(shelf.seal(w)==Status::unavailable);
    }
    {
        MountedDirectory owner(fault);meshable::pager_storage::SessionAccess access(owner,owner.identity());Shelf shelf(owner,access);CHECK(shelf.seal(w)==Status::ok);
        struct rlimit old{},limit{};CHECK(::getrlimit(RLIMIT_FSIZE,&old)==0);limit=old;limit.rlim_cur=64;auto handler=std::signal(SIGXFSZ,SIG_IGN);CHECK(::setrlimit(RLIMIT_FSIZE,&limit)==0);const auto result=shelf.seal(example(1));CHECK(::setrlimit(RLIMIT_FSIZE,&old)==0);std::signal(SIGXFSZ,handler);
        CHECK(result==Status::uncertain&&!owner.ready());CHECK(load(fault/MountedDirectory::archive_leaves[0])==record);CHECK(fs::file_size(fault/MountedDirectory::archive_leaves[1])==64);Page page{};CHECK(shelf.find({},"",0,page)==Status::unavailable);
    }
    {MountedDirectory owner(fault);meshable::pager_storage::SessionAccess access(owner,owner.identity());Shelf shelf(owner,access);Page page{};CHECK(shelf.find({},"",0,page)==Status::invalid);CHECK(shelf.seal(w)==Status::invalid);}
    {fs::create_symlink(fault/MountedDirectory::archive_leaves[0],unsafe/MountedDirectory::archive_leaves[0]);MountedDirectory owner(unsafe);meshable::pager_storage::SessionAccess access(owner,owner.identity());Shelf shelf(owner,access);Page page{};CHECK(shelf.find({},"",0,page)==Status::unavailable);}
    std::cout<<"Archive shelf: 5087 record-byte mutations, 128 paged entries, typed origins, history-only export, immutable quota, torn write and restart passed\n";
}
