#pragma once

#include <cstddef>
#include <functional>
#include <memory>

namespace bsky_cpp::runtime {
class Runtime;
class OperationHandle;
namespace detail {
struct RuntimeCore;
enum class RuntimeFaultPoint {
    Terminalization,
    WorkError,
    DeliveryRejectionError,
    SubmitRejectionError,
    AsyncRegistration
};
// Private integration fixture. Close the executor only before startup or
// on an idle external consumer, never concurrently with hub processing.
struct RuntimeTestAccess {
    static void close_executor(Runtime& runtime);
    static void close_blocking_worker(Runtime& runtime);
    static bool post_hub_task(Runtime& runtime, std::function<void()> task);
    static bool hub_stop_requested(Runtime& runtime);
    static std::size_t registered_operations(Runtime& runtime);
    static void set_startup_hook(Runtime& runtime, std::function<void()> hook);
    static void set_post_initialize_hook(Runtime& runtime, std::function<void()> hook);
    static void set_admission_hook(Runtime& runtime, std::function<void()> hook);
    // Set only on an idle runtime. The hook runs after post_at() returns and
    // before the timeout id and start reservation are published.
    static void set_async_timeout_registration_hook(Runtime& runtime,
                                                     std::function<void(
                                                         std::shared_ptr<OperationState>)> hook);
    static void force_timeout_state(const std::shared_ptr<OperationState>& state) noexcept;
    static void set_external_pass_hook(Runtime& runtime, std::function<void()> hook);
    static void inject_fault(Runtime& runtime, RuntimeFaultPoint point);
    // Set only on an idle runtime before starting the completion thread.
    static void set_async_handoff_hook(Runtime& runtime, std::function<void()> hook);
    // Test-only deterministic transition seam. It invokes the production
    // timeout state transition without adding another scheduler.
    static void force_timeout(const OperationHandle& operation) noexcept;
    // Observe abandonment without supplying a hidden strong lifetime owner.
    // Tests may reclaim quarantined state afterwards from their safe thread.
    static std::weak_ptr<RuntimeCore> weak_core(Runtime& runtime);
    static bool shutdown_core(const std::weak_ptr<RuntimeCore>& core);
};
}
}
