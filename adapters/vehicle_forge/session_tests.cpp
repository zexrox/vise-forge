// Standalone Windows test. Uses only this test's newly created temporary tree.
#include "verified_inputs.hpp"
#include "direct_layout.hpp"

#include <cstdio>
#include <fstream>
#include <stdexcept>

namespace {
using namespace vehicle_forge;

// Independent vectors from Python hashlib over the sorted ASCII inventory records.
constexpr auto empty_hash = "5e1813f686b999ec6dad1db0d949417d193f97c17080735313850926bfd54dcc";
constexpr auto full_hash = "ca695991ec2a39d01358352a6545c629cc9159013eb9675900f9611c4923a34c";
constexpr auto menu = "demo_car\ta08c47f194b094ce\tExample\n";

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
template<typename Operation>
void rejects(Status expected, Operation operation) {
    try {
        operation();
    } catch (Status status) {
        if (status == expected) return;
        throw;
    }
    throw std::runtime_error("invalid session accepted");
}

struct Temporary {
    const fs::path parent = fs::canonical(fs::temp_directory_path());
    const fs::path root = parent / ("vf-session-" + std::to_string(GetCurrentProcessId()) +
                                     "-" + std::to_string(GetTickCount64()));
    Temporary() { require(fs::create_directory(root),"temporary root already present"); }
    ~Temporary() {
        std::error_code ec;
        if (root.parent_path() == parent && fs::canonical(root,ec) == root && !ec)
            fs::remove_all(root,ec);
    }
};

void put(const fs::path& path, const std::string& data) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path,std::ios::binary);
    out << data;
    out.close();
    require(out.good(),"could not write synthetic test file");
}

void check_protocol() {
    const std::string key(64,'a');
    const auto fields = key + "\n" + key + "\n-\n-\n";
    const auto receipt = "VFSESSION2\n" + fields + empty_hash + "\n";
    require(parse(receipt).inventory == empty_hash,"empty receipt");
    require(!parse(receipt).direct,"classic must not request a direct layout");
    require(parse("VFSESSION3-DIRECT\n"+fields+empty_hash+"\n").direct,"direct receipt");
    rejects(Status::receipt,[&] { parse("VFSESSION3\n"+fields+empty_hash+"\n"); });
    Header before{},after{};
    require(!direct_layout(before,after),"bad headers");
    const auto put32=[](Header& b,std::size_t k,std::uint32_t n) { std::memcpy(b.data()+k,&n,4); };
    put32(before,0,0x5a4d);put32(before,60,64);put32(before,64,0x4550);
    put32(before,68,0x18664);put32(before,72,1);put32(before,84,240);
    put32(before,88,0x20b);put32(before,144,8192);
    std::memcpy(&before[328],".text",5);put32(before,336,4096);put32(before,340,4096);
    after=before;put32(after,68,0x48664);put32(after,144,20480);
    for (std::size_t i=0;i<3;i++) {
        const auto off=368+40*i;
        std::memcpy(&after[off],i==0?".nvi":i==1?".nvpd":".nvsr",i==0?4u:5u);
        put32(after,off+8,4096);put32(after,off+12,8192+4096*static_cast<std::uint32_t>(i));
    }
    require(direct_layout(before,after).generated==20480,"appended sections");
    auto bad=after;put32(bad,72,2);require(!direct_layout(before,bad),"different timestamp");
    bad=after;put32(bad,340,8192);require(!direct_layout(before,bad),"changed layout");
    bad=after;put32(bad,380,4096);require(!direct_layout(before,bad),"overlap");
    bad=after;put32(bad,60,0xffffffff);require(!direct_layout(before,bad),"invalid PE offset");
    require(parse("VFSESSION2\n" + key + "\n" + key + "\n" + key + "\n" + key + "\n" +
                  full_hash + "\n").inventory == full_hash,"complete receipt");
    rejects(Status::receipt,[&] { parse("VFSESSION1\n" + fields); });
    rejects(Status::receipt,[&] { parse("VFSESSION2\n" + fields); });
    rejects(Status::receipt,[&] { parse("VFSESSION2\n" + fields + std::string(64,'A') + "\n"); });
    rejects(Status::receipt,[&] { parse(receipt.substr(0,receipt.size()-1)); });
    rejects(Status::receipt,[&] { parse(receipt + "\n"); });
    rejects(Status::receipt,[&] { parse("\xef\xbb\xbf" + receipt); });
}

void check_inventory() {
    const Temporary tmp;
    const auto root = tmp.root / L"VehicleForge";
    const auto index = root / L"addons.tsv";
    const auto mods = root / L"runtime/mods";
    const auto common = mods / L"common/sdk_addons";
    const auto stream = mods / L"stream/addon";
    const auto check = [&](std::string_view expected = full_hash) {
        Files files;
        expect(files.session_digest(root) == expected,Status::resources);
    };
    fs::create_directories(mods);
    rejects(Status::resources,[&] { check(empty_hash); });
    put(index,"");
    check(empty_hash);
    put(mods / L"vehicle_metadata.zmt","catalogue");
    rejects(Status::resources,[&] { check(empty_hash); });
    fs::remove(mods / L"vehicle_metadata.zmt");
    put(mods / L"other.rpf","foreign");
    rejects(Status::layout,[&] { check(empty_hash); });
    fs::remove(mods / L"other.rpf");
    put(index,menu);
    put(mods / L"patches/vehicle-forge/vehicles.vpatch.json","{}");
    put(mods / L"audio/config/game.dat581.rel","audio");
    constexpr std::array names{"demo_car.zft","demo_car_hi.zft","demo_car_mid.zft",
                               "demo_car_handlinginfo.zmt","demo_car_vehicleinfostr.zmt"};
    for (auto name : names) {
        put(common / name,name);
        put(stream / name,name);
    }
    put(common / L"vehiclehandling","handling");
    put(common / L"vehiclehandling.zmt","handling");
    check();
    const auto cached = mods / L".vise_cache/cache.meta";
    put(cached,"first run");
    {
        Files files;
        require(files.session_digest(root) == full_hash,"generated cache must be excluded");
        put(cached,"second run");
        for (const auto& file : {index,common / names[1],stream / names[1]}) {
            const auto h = CreateFileW(file.c_str(),GENERIC_WRITE,FILE_SHARE_READ | FILE_SHARE_WRITE,
                                       nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            const auto error = GetLastError();
            if (h != INVALID_HANDLE_VALUE) {
                CloseHandle(h);
                throw std::runtime_error("static input lost its lease");
            }
            require(error == ERROR_SHARING_VIOLATION,"unexpected write error");
        }
    }
    const auto hi = stream / names[1];
    fs::remove(hi);
    rejects(Status::resources,[&] { check(); });
    put(hi,"demo_car_lo.zft"); // Same byte count, different body.
    rejects(Status::resources,[&] { check(); });
    put(hi,names[1]);
    put(stream / L"extra.zmt","unlisted");
    rejects(Status::resources,[&] { check(); });
    fs::remove(stream / L"extra.zmt");
    put(index,"demo_car\ta08c47f194b094ce\tAnother\n");
    rejects(Status::resources,[&] { check(); });
    put(index,menu);
    check();

    DWORD flags{};
    require(GetVolumeInformationW(root.root_path().c_str(),nullptr,0,nullptr,nullptr,&flags,nullptr,0) != 0,
            "could not query the test volume");
    if (!(flags & FILE_SUPPORTS_HARD_LINKS)) {
        std::puts("Test volume has no hard links. Copy cases passed.");
        return;
    }
    for (auto name : names) {
        fs::remove(stream / name);
        fs::create_hard_link(common / name,stream / name);
    }
    fs::remove(common / L"vehiclehandling");
    fs::create_hard_link(common / L"vehiclehandling.zmt",common / L"vehiclehandling");
    check();
    const auto outside = tmp.root / L"outside";
    fs::create_hard_link(hi,outside);
    rejects(Status::layout,[&] { check(); });
    fs::remove(outside);
    fs::remove(hi);
    fs::create_hard_link(common / names[1],outside);
    put(hi,names[1]); // Both paths contain the right bytes, one link escapes the pair.
    rejects(Status::layout,[&] { check(); });
    fs::remove(outside);
    check();
    fs::create_hard_link(index,outside);
    rejects(Status::layout,[&] { check(); });
    std::puts("Copy, internal alias and external link cases passed.");
}
} // namespace

int main() {
    try {
        check_protocol();
        check_inventory();
        std::puts("Vehicle Forge VFSESSION2 checks passed.");
        return 0;
    } catch (vehicle_forge::Status status) {
        std::fprintf(stderr,"Unexpected status %u\n",static_cast<unsigned>(status));
    } catch (const std::exception& e) {
        std::fprintf(stderr,"%s\n",e.what());
    }
    return 1;
}
