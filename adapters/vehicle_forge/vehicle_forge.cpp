// Optional entry point for runners with a native Windows mods loader.
// The loader calls LoadLibraryW. No proxy exports or changes to the host.
#include "verified_inputs.hpp"
#include "vehicle_forge_pins.hpp"

#include <atomic>
#include <fstream>
#include "direct_layout.hpp"

namespace vehicle_forge {
namespace {
std::atomic<Status> outcome{Status::pending};
std::unique_ptr<Files> active;

bool present(const wchar_t* name) noexcept {
    return GetEnvironmentVariableW(name,nullptr,0) > 1;
}

fs::path location(HMODULE module) {
    std::wstring name(32768,0);
    auto n = static_cast<DWORD>(name.size());
    if (module) {
        n = GetModuleFileNameW(module,name.data(),n);
    } else {
        // A launcher may temporarily use an alternate display name for the
        // main module during mod discovery. Check the actual process image.
        expect(QueryFullProcessImageNameW(GetCurrentProcess(),0,name.data(),&n) != 0,Status::host);
    }
    expect(n && n < name.size(),Status::layout);
    name.resize(n);
    const fs::path path(name);
    expect(path.is_absolute() && path.has_filename(),Status::layout);
    return path;
}

bool other_runtime() noexcept {
    return GetModuleHandleW(L"vise_core.dll") || GetModuleHandleW(L"vise-vfs.asi") ||
           GetModuleHandleW(L"vise-menu.asi") || present(L"VISE_STARTUP_RESOURCES") ||
           present(L"VISE_FORGE_PROFILE_ROOT") || present(L"VISE_FORGE_SESSION_RESOURCES") ||
           present(L"VISE_FORGE_ENGINE_SHA256") || present(L"VISE_FORGE_CATALOGUE_SHA256");
}

class ProcessSettings {
    std::array<const wchar_t*,4> names_{};
    std::size_t count_ = 0;
public:
    void set(const wchar_t* key, const std::wstring& value) {
        expect(count_ < names_.size() && !present(key),Status::conflict);
        expect(SetEnvironmentVariableW(key,value.c_str()) != 0,Status::configuration);
        names_[count_++] = key;
    }
    void commit() noexcept { count_ = 0; }
    ~ProcessSettings() {
        while (count_) SetEnvironmentVariableW(names_[--count_],nullptr);
    }
};

// Both inputs are held read-only after SHA-256 verification. The game path
// is the one selected for this Studio session, never a path from a mod file.
DirectLayout native_title(Files& files) {
    std::wstring root(32768,0);
    const auto n=GetEnvironmentVariableW(L"LARP_GAME_DIR",root.data(),static_cast<DWORD>(root.size()));
    expect(n && n<root.size(),Status::configuration);
    root.resize(n);
    const fs::path game(root);
    expect(game.is_absolute() && game.root_name().native().size()==2 &&
           GetDriveTypeW(game.root_path().c_str())!=DRIVE_REMOTE,Status::configuration);
    const auto source=game/L"game_scarlett_master.exe";
    files.check(source,vf_pins::original,Status::host);
    const auto read=[](const fs::path& path) {
        Header bytes{};
        std::ifstream input(path,std::ios::binary);
        expect(static_cast<bool>(input.read(reinterpret_cast<char*>(bytes.data()),
                                           static_cast<std::streamsize>(bytes.size()))),Status::host);
        return bytes;
    };
    const auto layout=direct_layout(read(source),read(location(nullptr)));
    expect(static_cast<bool>(layout),Status::host);
    return layout;
}

void start(HMODULE self) {
    expect(!present(L"VISE_DISABLE_BOOTSTRAP"),Status::disabled);
    expect(!other_runtime(),Status::conflict);
    const auto mods = location(self).parent_path();
    const auto folder = mods / L"VehicleForge";
    const auto runtime = folder / L"runtime";
    const auto session = folder / L"session";
    const auto resources = session / L"resources.tsv";
    const auto engines = session / L"engines.bin";
    const auto core_path = runtime / L"vise_core.dll";
    auto files = std::make_unique<Files>();
    files->directory(folder);
    files->directory(session);
    const auto receipt = parse(files->small(session/L"ready.txt",Status::receipt));
    files->check(location(nullptr),receipt.host,Status::host);
    const auto layout = receipt.direct ? native_title(*files) : DirectLayout{};
    const auto size = files->check(resources,receipt.resources,Status::resources,256*5*100);
    expect((size == 0) == (receipt.catalogue == "-"),Status::resources);
    expect(missing(runtime/L"mods/vehicle_metadata.zmt") == (receipt.catalogue == "-"),Status::resources);
    expect(missing(session/L"vehicle_metadata.rpf") && missing(session/L"vehicle_metadata.zmt") &&
           missing(runtime/L"mods/vehicle_metadata.rpf"),Status::layout);
    if (receipt.engines == "-") {
        expect(missing(engines),Status::engines);
    } else {
#if defined(VISE_FORGE_ADAPTER_ENGINE)
        const auto bytes = files->check(engines,receipt.engines,Status::engines,16+256*1388);
        expect(bytes >= 16+1388 && (bytes-16)%1388 == 0,Status::engines);
#else
        throw Status::engines;
#endif
    }

    // Only the adapter's own private subtree is inventoried. In particular
    // we do not enumerate, rename or load anything beside VehicleForge.dll.
    expect(files->session_digest(folder) == receipt.inventory,Status::resources);
    files->check(core_path,vf_pins::core,Status::component);
    files->check(runtime/L"plugins/vise-vfs.asi",vf_pins::vfs,Status::component);
    files->check(runtime/L"plugins/vise-menu.asi",vf_pins::menu,Status::component);
    files->check(runtime/L"profiles/1.0.2.1.json",vf_pins::title,Status::component);
    files->check(runtime/L"profiles/natives.1.0.2.1.json",vf_pins::natives,Status::component);
    expect(files->small(runtime/L"vise-vfs.ini",Status::configuration) == vfs_configuration,
           Status::configuration);
    expect(!other_runtime(),Status::conflict);

    ProcessSettings settings;
    settings.set(L"VISE_FORGE_PROFILE_ROOT",mods.native());
    settings.set(L"VISE_FORGE_SESSION_RESOURCES",resources.native());
    if (receipt.engines != "-")
        settings.set(L"VISE_FORGE_ENGINE_SHA256",std::wstring(receipt.engines.begin(),receipt.engines.end()));
    settings.set(L"VISE_FORGE_CATALOGUE_SHA256",std::wstring(receipt.catalogue.begin(),receipt.catalogue.end()));

    struct Module {
        HMODULE value;
        ~Module() { if (value) FreeLibrary(value); }
    } core{LoadLibraryExW(core_path.c_str(),nullptr,
                          LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)};
    expect(core.value && location(core.value) == core_path,Status::core);
    if (receipt.direct) {
        using Direct = int(__cdecl*)(const wchar_t*,std::uint32_t,std::uint32_t,std::uint32_t);
        const auto fn = reinterpret_cast<Direct>(reinterpret_cast<std::uintptr_t>(
            GetProcAddress(core.value,"vise_core_bootstrap_direct")));
        expect(fn && fn(runtime.c_str(),layout.original,layout.generated,layout.stamp)==1,Status::core);
    } else {
        using Bootstrap = int(__cdecl*)(const wchar_t*);
        const auto fn = reinterpret_cast<Bootstrap>(reinterpret_cast<std::uintptr_t>(
            GetProcAddress(core.value,"vise_core_bootstrap")));
        expect(fn && fn(runtime.c_str()) == 1,Status::core);
    }

    // VISE owns its worker until process shutdown. Preserve read-only leases
    // on all verified inputs throughout title matching and plugin startup.
    core.value = nullptr;
    settings.commit();
    active = std::move(files);
}

DWORD WINAPI after_load(void* argument) noexcept {
    const auto self = static_cast<HMODULE>(argument);
    Status state = Status::accepted;
    try {
        start(self);
    } catch (Status status) {
        state = status;
    } catch (...) {
        state = Status::failure;
    }
    outcome.store(state);
    if (state != Status::accepted)
        OutputDebugStringW(L"Vehicle Forge: skipped native mod startup. Check VehicleForgeModStatus.\n");
    FreeLibraryAndExitThread(self,static_cast<DWORD>(state));
}
} // namespace
} // namespace vehicle_forge

// Presence of this export tells Studio to generate the VFSESSION2 receipt.
extern "C" __declspec(dllexport) std::uint32_t __cdecl VehicleForgeSession2() noexcept {
    return 2u;
}

// The catalogue lives inside the VFS root and participates in the inventory.
extern "C" __declspec(dllexport) std::uint32_t __cdecl VehicleForgeStreamCatalogue1() noexcept {
    return 1u;
}

extern "C" __declspec(dllexport) std::uint32_t __cdecl VehicleForgeDirectTitle1() noexcept {
    return 1u;
}

extern "C" __declspec(dllexport) std::uint32_t __cdecl VehicleForgeModStatus() noexcept {
    return static_cast<std::uint32_t>(vehicle_forge::outcome.load());
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        // No file work, waits or dependent library loads under loader lock.
        // Own a reference until the worker has returned from bootstrap.
        HMODULE retained{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                                reinterpret_cast<LPCWSTR>(module),&retained)) return FALSE;
        const auto thread = CreateThread(nullptr,0,vehicle_forge::after_load,retained,0,nullptr);
        if (!thread) {
            vehicle_forge::outcome.store(vehicle_forge::Status::failure);
            return FALSE;
        }
        CloseHandle(thread);
    }
    return TRUE;
}
