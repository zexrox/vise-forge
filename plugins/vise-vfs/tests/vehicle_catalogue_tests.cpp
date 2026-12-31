#include "vehicle_catalogue.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace vise_vfs;

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
struct Fixture {
    const fs::path home = fs::temp_directory_path() /
        (L"vf-map-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    const fs::path session = home / L"session";
    const fs::path layer = home / L"runtime/mods";
    const fs::path name = L"vehicle_metadata.zmt";
    Fixture() {
        require(fs::create_directory(home), "new fixture root");
        fs::create_directory(session);
        fs::create_directories(layer);
    }
    ~Fixture() {
        std::error_code ec;
        for (const auto& path : {session/name,layer/name,layer/L"unexpected.rpf",
                                 layer/L"common/sdk_addons/vehiclehandling.zmt",layer/L"common/sdk_addons",
                                 layer/L"common",layer,layer.parent_path(),session,home}) fs::remove(path,ec);
    }
    static void zeros(const fs::path& file) {
        std::ofstream out(file,std::ios::binary);
        out.write(reinterpret_cast<const char*>(VehicleCatalogue::header.data()),16);
        out.seekp(VehicleCatalogue::length-1u);
        out.put('\0');
        out.close();
        require(out.good(),"zero-filled synthetic catalogue");
    }
};

void verify() {
    Fixture t;
    Fixture::zeros(t.session/t.name);
    Fixture::zeros(t.layer/t.name);
    const auto resources = t.session/L"resources.tsv";
    require(SetEnvironmentVariableW(L"VISE_FORGE_SESSION_RESOURCES",resources.c_str())!=0,
            "resources");
    const auto env = L"VISE_FORGE_CATALOGUE_SHA256";
    // Synthetic format marker followed by zeros. No title files.
    const auto checksum = L"0e9811e1d7b4312710b27e1c2fb3cd9ded56a746caec11618bdd8d4499900c94";
    VfsIndex index;
    index.set_enabled(true);
    index.scan(t.layer,64,false);
    constexpr auto target = VehicleCatalogue::target;
    auto readable = [&]{ return index.has_override(target,true,VfsIndex::Check::readable); };
    require(!readable(),"an arbitrary RPF must never be mounted by scanning");
    require(index.insert_override(target,(t.session/t.name).generic_string()),"index control");
    require(index.has_override(target,false) && !readable(),"outside the assigned root");
    index.scan(t.layer,64,false);
    require(SetEnvironmentVariableW(env,std::wstring(64,L'1').c_str())!=0,"set bad checksum");
    {
        VehicleCatalogue bad;
        require(!bad.initialize(index) && !readable(),"checksum rejection");
    }
    require(SetEnvironmentVariableW(env,checksum)!=0,"set checksum");
    {
        VehicleCatalogue catalogue;
        require(catalogue.initialize(index) && catalogue.active(),"initialize catalogue");
        require(!readable() && catalogue.stream_path(),"never redirect the archive");
        const std::string chosen(catalogue.stream_path());
        require(fs::equivalent(fs::path(std::u8string_view(
                    reinterpret_cast<const char8_t*>(chosen.data()),chosen.size())),t.layer/t.name),
                "only a private in-root file");
        static_assert(VehicleCatalogue::target_asset(11,0x5a9affd1,0x6c515f365f7bdf08ull));
        static_assert(!VehicleCatalogue::target_asset(11,0x5a9affd1,0x6c515f365f7bdf09ull));
        static_assert(!VehicleCatalogue::target_asset(12,0x5a9affd1,0x6c515f365f7bdf08ull));
        static_assert(VehicleCatalogue::resource(0x018e0000u,3));
        static_assert(!VehicleCatalogue::resource(0x018e0000u,4));
        static_assert(!VehicleCatalogue::resource(0x018e0010u,3));
        require(!std::ofstream(t.layer/t.name,std::ios::app),"hold read lease");
        index.scan(t.layer,64,false);
        require(!readable() && catalogue.bind(index) && !readable(),"bind after rescan");
        require(!index.has_override(VehicleCatalogue::handling,false),"no private handling invented");
        const auto table = t.layer/L"common/sdk_addons/vehiclehandling.zmt";
        fs::create_directories(table.parent_path());
        std::ofstream(table) << "table";
        index.scan(t.layer,64,false);
        require(!index.has_override(VehicleCatalogue::handling,false),"no global handling mapping");
        require(catalogue.bind(index),"map complete handling file");
        std::string one,two;
        require(index.resolve(VehicleCatalogue::compiled,one) &&
                index.resolve(VehicleCatalogue::handling,two) && one==two &&
                index.has_override(VehicleCatalogue::handling,true,VfsIndex::Check::readable),
                "two native paths, same verified table");
        index.scan(t.layer,64,false);
        require(index.insert_override(VehicleCatalogue::compiled,(t.layer/t.name).generic_string()) &&
                !catalogue.bind(index),"reject a displaced private table");
        VfsIndex other;
        other.set_enabled(true);
        other.scan(t.session,64,false);
        require(!catalogue.bind(other),"never reuse a claim with a different mount root");
    }
    index.scan(t.layer,64,false);
    {
        VehicleCatalogue catalogue;
        require(catalogue.initialize(index) && catalogue.active() && !readable(),
                "stock archive control");
        require(index.has_override(VehicleCatalogue::handling,false,VfsIndex::Check::readable),
                "independent table in stock archive control");
    }
    fs::remove(t.layer/t.name);
    index.scan(t.layer,64,false);
    VehicleCatalogue missing;
    require(!missing.initialize(index) && !readable(),"no fallback outside the root");
}
} // namespace

int main() try {
    verify();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
