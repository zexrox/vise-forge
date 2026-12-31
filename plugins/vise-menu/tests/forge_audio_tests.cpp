// No game, running plugin, audio device or installed package needed.
#include "forge_audio_mixer.hpp"

#include <bit>
#include <cstdio>
#include <limits>

using namespace vise_menu::sound;
namespace {
using namespace std::chrono_literals;
using Data = std::vector<unsigned char>;
constexpr vf_engine::Preset sample{
    850,950,7200,220,1400,1.8,.21,130,1,.6,80,15,.75,170,380,{
        #include "vf_engine_defaults.inc"
    }};
constexpr vise::NativeHandle first{3,42}, second{3,47};
constexpr std::string_view model = "proof_one";

template<typename T> void write(Data& bytes, std::size_t offset, const T& value) {
    std::memcpy(bytes.data()+offset,&value,sizeof(value));
}
void checksum(Data& bytes) {
    write(bytes,bytes.size()-4,crc32(Bytes(bytes).subspan(header_size,record_size-4)));
}
Data record(std::string_view id, const vf_engine::Preset& preset) {
    Data bytes(header_size+record_size,0);
    std::memcpy(bytes.data(),"VFES01\r\n",8);
    write(bytes,8,1u);
    write(bytes,12,static_cast<std::uint32_t>(record_size));
    write(bytes,16,vise_menu::natives::model_hash64(id));
    std::memcpy(bytes.data()+24,id.data(),id.size());
    write(bytes,24+id_size,preset);
    checksum(bytes);
    return bytes;
}
template<class F> void reject(F test) {
    try { test(); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("invalid session accepted");
}

Recipes session_test() {
    const auto key = vise_menu::natives::model_hash64(model);
    const std::vector<forge_index::Package> pairs{{std::string(model),"Proof",key}};
    const auto data = record(model,sample);
    const auto digest = sha256(data);
    auto recipes = parse(data,digest,pairs);
    require(recipes.size()==1 && recipes.at(key).id==model,"lost model");
    reject([&]{ parse(data,digest,{}); });
    reject([&]{ parse(data,digest,{pairs[0],pairs[0]}); });
    reject([&]{ parse(data,std::wstring(64,L'0'),pairs); });
    reject([&]{ parse(Bytes(data).first(data.size()-1),digest,pairs); });
    auto bad = data;
    bad.back() ^= 1;
    reject([&]{ parse(bad,sha256(bad),pairs); });
    bad[24+id_size-1] = 'x';
    checksum(bad);
    reject([&]{ parse(bad,sha256(bad),pairs); });
    auto p = sample;
    p.physics[0] = 4.5;
    reject([&]{ vf_engine::Voice v(p); });
    p = sample;
    p.physics[3] = 0;
    reject([&]{ vf_engine::Voice v(p); });
    p = sample;
    p.physics.back() = std::numeric_limits<double>::quiet_NaN();
    bad = record(model,p);
    reject([&]{ parse(bad,sha256(bad),pairs); });
    return recipes;
}

// Emulate only the verified calls. A pointer on the script stack is valid
// for the duration of a pedal sample, never after this function returns.
struct Game {
    unsigned ms = 100;
    std::uint64_t unavailable = 0;
    bool dead = false;
    bool alive = true, replaced = false, missing = false, unexpected = false;
    vise::NativeHandle current = first;
    static vise_status_t VISE_CALL query(void*,vise_str_view_t name,std::int32_t* yes) {
        *yes = vise::view(name)=="natives";
        return VISE_OK;
    }
    static vise_status_t VISE_CALL call(void* p,std::uint64_t key,vise_native_ctx_v1* ctx) {
        using namespace vise_menu::natives::hash;
        auto& world = *static_cast<Game*>(p);
        auto& a = ctx->returns[0];
        auto& b = ctx->returns[1];
        const bool one = ctx->args[1] == first.hi;
        if (one && ctx->args[0]==first.lo && world.unavailable==key) {
            ctx->return_count=0;
            return VISE_OK;
        }
        ctx->return_count = 1;
        switch(key) {
            case vise::natives::MISC::GET_GAME_TIMER: a = world.ms; break;
            case PLAYER_PED_ID: ctx->return_count=2; a=42; b=0; break;
            case GET_VEHICLE_PED_IS_USING:
                ctx->return_count=2; a=world.current.lo; b=world.current.hi; break;
            case DOES_ENTITY_EXIST: a=world.alive || !one; break;
            case IS_ENTITY_DEAD: a=one && world.dead; break;
            case GET_ENTITY_MODEL:
                a=one && world.replaced ? 789u : vise_menu::natives::model_hash64(model);
                break;
            case GET_GAMEPLAY_CAM_COORD:
                ctx->return_count=2; a=0; b=std::bit_cast<unsigned>(1.f); break;
            case GET_ENTITY_COORDS:
                ctx->return_count=2; a=std::bit_cast<unsigned>(one ? 1.f : 5.f); b=0; break;
            case GET_GAMEPLAY_CAM_ROT:
                ctx->return_count=2; a=0; b=0; break;
            case GET_ENTITY_HEADING: a=0; break;
            case GET_ENTITY_SPEED: a=std::bit_cast<unsigned>(14.f); break;
            case vise::natives::VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING: a=1; break;
            case GET_VEHICLE_ENVEFF_SCALE:
                if (world.missing) ctx->return_count=0;
                a=std::bit_cast<unsigned>(one ? 1250.f : 3200.f);
                break;
            case TRY_GET_VEHICLE_CONTROL_INPUT_VALUE:
                *reinterpret_cast<float*>(ctx->args[3]) =
                    ctx->args[2] == vise_menu::kVehicleInputThrottle ? .7f : 0.f;
                a=1;
                break;
            default:
                world.unexpected=true;
                return VISE_ERR_NOT_SUPPORTED;
        }
        return VISE_OK;
    }
};

double energy(const vf_engine::Block& b) {
    double sum=0;
    for (float x : b) {
        require(std::isfinite(x) && std::abs(x)<1,"invalid audio level");
        sum+=x*x;
    }
    return sum;
}

void ownership_test(const Recipes& recipes) {
    Game game;
    vise_host_api_v1 api{};
    api.size=sizeof(api);
    api.abi_major=VISE_ABI_MAJOR;
    api.abi_minor=VISE_ABI_MINOR;
    api.ctx=&game;
    api.query_capability=&Game::query;
    api.invoke_native=&Game::call;
    Telemetry tracker(&api);
    auto now=Clock::now();
    auto scene=tracker.sample(recipes,first,now);
    require(scene.count==1 && scene.sources[0].state.interior &&
            scene.sources[0].state.throttle==.7f && scene.sources[0].state.rpm==1250,
            "current and spawned must resolve once");
    game.ms+=33;
    scene=tracker.sample(recipes,second,now+33ms);
    require(scene.count==2 && !scene.sources[1].state.interior &&
            scene.sources[1].state.right==-5 && scene.sources[1].state.rpm==3200,
            "distinct instances of one model must both be heard");
    Mixer mixer(recipes);
    vf_engine::Block block{};
    double power=0;
    for(int i=0;i<24;++i) {
        require(mixer.render(scene,block),"missing active voice");
        power+=energy(block);
    }
    require(power>0,"empty stream");
    game.ms+=33;
    game.current=second;
    scene=tracker.sample(recipes,second,now+66ms);
    require(scene.count==2 && scene.sources[0].owner.handle==second &&
            !scene.sources[1].occupied && !scene.sources[1].state.interior,
            "driver switch left an old cabin");
    game.ms+=33;
    game.replaced=true;
    scene=tracker.sample(recipes,second,now+99ms);
    require(scene.count==1 && scene.sources[0].owner.handle==second,"reused handle retained");
    game.current=first;
    game.ms+=33;
    game.missing=true;
    scene=tracker.sample(recipes,second,now+132ms);
    require(!scene.count && !mixer.render(scene,block) && !energy(block),"missing telemetry reused");
    game.missing=false;
    game.replaced=false;
    game.ms+=33;
    scene=tracker.sample(recipes,first,now+165ms);
    require(scene.count==2,"re-entry failed");
    game.ms+=33;
    game.alive=false;
    game.current={};
    scene=tracker.sample(recipes,first,now+198ms);
    require(scene.count==1 && scene.sources[0].owner.handle==second,"deleted car playing");
    require(!tracker.sample(recipes,first,now+398ms).count,"stale game time accepted");
    require(!game.unexpected,"unexpected native");
}

// A failed native read is not confirmation of a deletion. Keep a previously
// verified owner briefly, without feeding stale pose or sound to the mixer.
void transient_read_test(const Recipes& recipes) {
    using namespace vise_menu::natives::hash;
    const auto model_key = vise_menu::natives::model_hash64(model);
    for (const std::uint64_t gap : {DOES_ENTITY_EXIST, GET_ENTITY_MODEL, IS_ENTITY_DEAD}) {
        for (int variation=0; variation<9; ++variation) {
            Game game;
            game.current={};
            vise_host_api_v1 api{};
            api.size=sizeof(api);
            api.abi_major=VISE_ABI_MAJOR;
            api.abi_minor=VISE_ABI_MINOR;
            api.ctx=&game;
            api.query_capability=&Game::query;
            api.invoke_native=&Game::call;
            Telemetry tracker(&api);
            auto now=Clock::now();
            auto next=[&](unsigned dt=33) {
                game.ms+=dt;
                now+=std::chrono::milliseconds(dt);
                return tracker.sample(recipes,first,now);
            };
            const Owner known{first,model_key};
            if (variation!=8) require(next().contains(known),"missing verified outside car");
            game.unavailable=gap;
            const int misses=variation==1?3:variation==2?4:1;
            for (int i=0;i<misses;++i)
                require(!next().count,"unverified identity still audible");
            game.unavailable=0;
            if (variation==3) game.replaced=true;
            if (variation==4) game.alive=false;
            if (variation==5) game.current=second;
            if (variation==6) game.dead=true;
            const auto recovered=next(variation==7?165:33);
            const bool expected=variation==0 || variation==1 || variation==5;
            require(recovered.contains(known)==expected,"incorrect identity recovery");
            if (variation==5)
                require(recovered.count==2 && recovered.contains({second,model_key}),
                        "changing seats lost a verified outside car");
            game.replaced=false;
            game.alive=true;
            game.dead=false;
            require(next().contains(known)==expected,"retired identity reacquired");
            require(!game.unexpected,"unexpected native");
        }
    }
}

void dynamics_test() {
    vf_engine::Voice v(sample);
    vf_engine::Reading r{};
    vf_engine::Block block{};
    r.forward=-6;
    r.height=1;
    r.throttle=0;
    require(!v.render(r,block) && !energy(block),"stopped engine");
    r.running=true;
    r.rpm=950;
    auto run=[&](int count) {
        double power=0;
        for(int i=0;i<count;++i) {
            r.time_ms+=10;
            v.render(r,block);
            power+=energy(block);
        }
        return power;
    };
    require(run(220)>0 && v.output_rpm()>=800 && v.output_rpm()<950,"idle not acquired");
    r.rpm=6200; r.speed_mps=22; r.throttle=1;
    require(run(45)>0 && v.output_rpm()>5800 && v.throttle()>.9,"throttle ignored");
    r.rpm=4100;
    require(run(40)>0 && v.output_rpm()<4600,"upshift ignored");
    r.throttle=0; r.brake=1;
    require(run(25)>0 && v.throttle()<.03,"overrun ignored");
    r.running=false; r.brake=0; r.rpm=0; r.speed_mps=0;
    require(run(45)>0 && !run(30),"shutdown not silent");
    r.rpm=std::numeric_limits<float>::quiet_NaN();
    require(!v.render(r,block) && !energy(block),"invalid telemetry reached DSP");
}
} // namespace

int main() {
    try {
        const auto recipes = session_test();
        ownership_test(recipes);
        transient_read_test(recipes);
        dynamics_test();
        std::puts("verified session, telemetry, two vehicles, switching, removal and engine cycle");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr,"%s\n",e.what());
        return 1;
    }
}
