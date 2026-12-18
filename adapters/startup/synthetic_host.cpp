// Synthetic host and callback. No title or game code is loaded.
#include "dispatcher.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace {
using Dispatcher = vise::startup::Dispatcher;
using Result = Dispatcher::Result;

enum class Phase { initializing, before_jobs, running };

struct Host {
    DWORD owner = GetCurrentThreadId();
    Phase phase = Phase::initializing;
    int calls = 0;
    int accepted = 0;
};

Host host;
int failures = 0;

const char* result_name(Result result) {
    switch (result) {
    case Result::wrong_thread: return "wrong_thread";
    case Result::duplicate:    return "duplicate";
    case Result::unavailable:  return "unavailable";
    case Result::declined:     return "declined";
    case Result::notified:     return "notified";
    }
    return "unknown";
}

// Compare the dispatcher's report with what the host actually received.
// The worker is joined before reading its result or inspecting host state.
void expect(const char* scenario, Dispatcher& dispatcher, HMODULE core,
            Result expected, bool on_worker = false) {
    const Host before = host;
    Result result = Result::unavailable;
    auto notify = [&] { result = dispatcher.before_changeset_jobs(core); };
    if (on_worker) {
        std::thread worker(notify);
        worker.join();
    } else {
        notify();
    }

    const bool called = expected == Result::notified || expected == Result::declined;
    const bool accepted = expected == Result::notified;
    if (result != expected || host.owner != before.owner || host.phase != before.phase ||
        host.calls != before.calls + called || host.accepted != before.accepted + accepted) {
        std::fprintf(stderr, "FAIL %s: result=%s expected=%s calls=%d accepted=%d\n",
                     scenario, result_name(result), result_name(expected),
                     host.calls - before.calls, host.accepted - before.accepted);
        ++failures;
    }
}
} // namespace

extern "C" __declspec(dllexport) int VISE_CALL vise_core_notify_phase2_v1() {
    ++host.calls;
    if (GetCurrentThreadId() != host.owner || host.phase != Phase::before_jobs) return 0;
    ++host.accepted;
    return 1;
}

int main() {
    const auto core = GetModuleHandleW(nullptr);
    const auto no_export = GetModuleHandleW(L"kernel32.dll");
    if (!core || !no_export || GetProcAddress(no_export, "vise_core_notify_phase2_v1")) {
        std::fputs("FAIL invalid synthetic module fixtures\n", stderr);
        return EXIT_FAILURE;
    }

    // The first owner notification must work without any earlier attempt.
    Dispatcher normal;
    host.phase = Phase::before_jobs;
    expect("normal startup", normal, core, Result::notified);

    // A missed window must never become a delayed notification.
    Dispatcher early, late;
    host.phase = Phase::initializing;
    expect("early", early, core, Result::declined);
    host.phase = Phase::running;
    expect("late", late, core, Result::declined);
    host.phase = Phase::before_jobs;
    expect("retry after early decline", early, core, Result::duplicate);
    expect("retry after late decline", late, core, Result::duplicate);

    Dispatcher missing, absent;
    expect("missing core", missing, nullptr, Result::unavailable);
    expect("retry after missing core", missing, core, Result::duplicate);
    expect("missing export", absent, no_export, Result::unavailable);
    expect("retry after missing export", absent, core, Result::duplicate);

    // A rejected worker call must leave the owner's one opportunity intact.
    Dispatcher current;
    host.phase = Phase::before_jobs;
    expect("worker", current, core, Result::wrong_thread, true);
    expect("owner after worker", current, core, Result::notified);
    expect("duplicate in window", current, core, Result::duplicate);
    host.phase = Phase::running;
    expect("duplicate after jobs", current, core, Result::duplicate);

    // Keep the first owner alive so Windows cannot reuse its thread ID.
    // Only the new owner accesses the fixture until join returns.
    std::thread next_owner([core] {
        host.owner = GetCurrentThreadId();
        Dispatcher next;
        host.phase = Phase::before_jobs;
        expect("new session owner", next, core, Result::notified);
        expect("duplicate on new owner", next, core, Result::duplicate);
    });
    next_owner.join();

    if (failures || host.calls != 5 || host.accepted != 3) {
        std::fprintf(stderr, "FAIL synthetic dispatcher: %d callbacks, %d accepted\n",
                     host.calls, host.accepted);
        return EXIT_FAILURE;
    }
    std::printf("PASS synthetic dispatcher: %d callbacks, %d accepted\n", host.calls, host.accepted);
    return EXIT_SUCCESS;
}
