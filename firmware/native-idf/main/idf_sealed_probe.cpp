#include "idf_sealed_probe.hpp"
#include "idf_sealed_crypto.hpp"
#include <algorithm>
namespace meshable::native_crypto {
namespace {
class VectorEntropy final:public Entropy {
public:
    bool fill(std::uint8_t* out,std::size_t n)const noexcept override{
        if(used_||n!=44)return false;
        used_=true;std::fill_n(out,32,1);std::fill_n(out+32,12,3);return true;
    }
private:mutable bool used_{};
};
// Large public test scratch is static, not nested in the 8 KiB entry stack.
// Single serialized one-shot diagnostic; no filesystem, RNG or provisioning.
struct Probe {
    VectorEntropy entropy;MbedTls provider{&entropy};
    Cipher cipher{Key{1,2,3},VaultId{4,5,6},provider};
    pager_storage::Workspace workspace;pager_storage::WorkspaceRecord plain{},out{};SealedRecord wire{};
};
}
bool public_vector_probe()noexcept{
    static Probe p;
    // Public vector generated separately using Python HKDF/AES-GCM.
    constexpr std::array<std::uint8_t,16> first{{0x04,0x61,0x8f,0x32,0xc1,0x18,0x55,0xeb,0x86,0x61,0x1c,0x37,0x0f,0xc2,0xbe,0x51}};
    constexpr std::array<std::uint8_t,16> tag{{0x97,0xf2,0x47,0x2c,0x9c,0xe1,0xa9,0x56,0x88,0x5f,0x08,0x77,0x80,0xe0,0xad,0xcd}};
    constexpr Digest expected{{0xcd,0x5f,0xcc,0xb8,0x2e,0x65,0xac,0xf2,0xd1,0xf4,0xb1,0x2d,0xef,0x9f,0x63,0x1e,0xfb,0xc6,0x05,0x65,0x61,0x15,0xad,0x60,0x88,0x66,0x3f,0x95,0xfb,0x5d,0x8c,0x45}};
    Digest actual{};
    bool ok=pager_storage::encode_workspace(p.workspace,1,p.plain)&&p.cipher.seal(0,p.plain,p.wire)&&
        std::equal(first.begin(),first.end(),p.wire.begin()+header_size)&&std::equal(tag.begin(),tag.end(),p.wire.end()-tag_size)&&
        p.cipher.fingerprint(p.wire,actual)&&actual==expected&&
        p.cipher.open(0,p.wire,p.out)&&p.out==p.plain&&!p.cipher.seal(0,p.plain,p.wire)&&
        p.cipher.open(0,p.wire,p.out)&&p.out==p.plain;
    p.wire.back()^=1;
    ok=ok&&!p.cipher.open(0,p.wire,p.out)&&p.out==p.plain;
    p.cipher.retire();
    return ok&&!p.cipher.ready()&&!p.cipher.open(0,p.wire,p.out);
}
}
