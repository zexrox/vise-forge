#pragma once

#include <memory>
#include <vise.hpp>

namespace vise_menu::sound {
// No worker and no audio calls for an ordinary donor-only session.
class Runtime {
public:
    static std::unique_ptr<Runtime> create(const vise_host_api_v1* api);
    ~Runtime();
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
    const char* tick(bool active, vise::NativeHandle spawned) noexcept;
private:
    struct State;
    explicit Runtime(std::unique_ptr<State> state) noexcept;
    std::unique_ptr<State> state_;
};
} // namespace vise_menu::sound
