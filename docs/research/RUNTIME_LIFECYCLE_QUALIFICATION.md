# Runtime lifecycle qualification

## Scope and decision

This audit supplements [OPERATION_RUNTIME.md](../contracts/OPERATION_RUNTIME.md)
and ADR-0004, ADR-0007, and ADR-0008. It separates operation
completion, adapter-lease release, hub finalization, and public-object lifetime.
The source is [`runtime.cpp`](../../src/bsky_cpp/runtime/runtime.cpp); the
regressions are in [`tests/runtime.cpp`](../../tests/runtime.cpp).

Managed mode retains its execution-loop lease until upstream shutdown.
External mode has no hidden loop/finalizer. Its caller must retain `Runtime`
until accepted native/blocking work finishes and explicit `shutdown()` succeeds.
Destroying an active external runtime requests stop but does not guarantee
resource reclamation. A startup-to-finalization core self-lease quarantines
resources if no already active consumer/shutdown invocation can finalize.
Without that owner, retention may last until process exit. Neither native
completion nor private-worker return may perform hub shutdown on its own
thread merely to break the self-lease.

The fallback is intentionally constrained: no use-after-free, private-worker
self-join abort, or completion-thread last-adapter destruction is permitted,
but full reclaimable external abandonment remains an open acceptance gate.
The normal application sequence is retain runtime, stop intake, allow the
transport to cooperate, and wait for successful shutdown before destruction.
After `ShutdownTimedOut`, keep the runtime and retry; a notifier is not a
replacement consumer or finalization owner.

## Ownership and destruction matrix

| Execution/lifetime case | Last safe owner | Cleanup/destruction path | Guarantee and limit |
| --- | --- | --- | --- |
| Managed, public runtime retained | Hub-loop core lease and public runtime | Deferred adapter release and upstream shutdown on managed hub thread | Completion wakes the existing scheduler; no unrelated work is required |
| Managed, public runtime destroyed during accepted work | Hub-loop core lease, operation state | Managed loop finalizes after work/callback obligations retire | Stop is cooperative; a transport that never completes may retain resources |
| External, runtime retained and consumer active | Public runtime plus consumer's local core lease | `process_once()` drains adapter leases on the consumer thread | Caller must continue driving the one consumer while accepting work |
| External, explicit shutdown after transport completion | Shutdown invocation's local core lease | Exclusive finalization reservation; adapter destruction on shutdown caller | `hub.shutdown()` never overlaps a consumer pass. Same-runtime reentry returns `QuiescencePending`; a competing caller can time out while finalization is in progress |
| External, idle public destruction | Destructor's local core lease | Stop obtains consumer lease and finalizes on destruction caller | No further external pass is required when no active obligations remain |
| External, public destruction during active consumer pass | Consumer's local core lease and core self-lease | Existing pass finalizes if registry is empty at handoff | If native/blocking work still remains after that pass, quarantine applies |
| External, public destruction during blocking `send()` with no finalization owner | Core self-lease | Worker returns without destroying/joining its own hub; resources stay quarantined | No self-join abort; no eventual reclamation guarantee |
| External, public destruction before native completion with no finalization owner | Core self-lease and deferred adapter lease | Completion places lease in bounded deferred storage; no completion-thread destruction | Resources stay quarantined, potentially until process exit |
| Either mode, shutdown times out | Existing loop/caller/core leases | Later successful shutdown after cooperation; external caller must retain runtime | Timeout is not quiescence and must not release still-active resources |

The shared executor/notifier leases follow the core lifetime, including
quarantine. This table describes the runtime-controlled adapter lease, not an
adapter's independent internal references. A concrete network adapter must
also enforce its own client/worker lifetime policy.

## Native lease accounting

Let `N = max_in_flight` and `L = async_transport_leases`. `L` counts native
reservations from registry insertion until either rejection-before-start
releases the reservation or deferred adapter destruction completes. It is not
the active registry size. Every transition below updates shared state under
the runtime mutex; adapter/capture destruction occurs outside that mutex.

| State/transition | Registry obligation | Counted native lease | Owner/release rule |
| --- | --- | --- | --- |
| Registered, adapter not started | Present | One | `OperationState`; admission requires `L < N` and increments once |
| Deadline already expired or deadline task rejected before `start()` | Present until callback/work retirement | Released directly | Submit path moves adapter lease out and decrements; adapter was never started |
| Adapter rejects admission | Retained until reconciliation and callback destruction are complete | Released directly | Rejection cannot hand an adapter lease to the completion path, even after an inline completion |
| Adapter accepted, no completion yet | Present, including logical cancellation/timeout | One | State retains adapter until its promised completion |
| Native completion before adapter admission is reconciled | Present | One | State keeps the lease through the return from `start()` |
| Accepted native completion hands off lease | May remain until callback retirement | One | State-to-deferred-slot handoff does not decrement |
| Deferred slot removed for destruction | Independent of registry | One until destruction returns | Consumer/hub/finalizer destroys outside mutex, then decrements |
| Deferred destruction complete | None attributable to this lease | Zero | Capacity is reusable even if completed handles remain |

There are exactly `N` preallocated deferred slots. A lease being handed off is
counted but occupies no slot yet; all occupied slots and concurrent pending
handoffs are also counted. Since `L <= N`, that handoff must find a free slot.
Duplicate completion claims are rejected before another handoff. A full slot
array at this point therefore means an internal accounting invariant has
failed. The implementation fails closed with `std::terminate()` rather than
silently running an affinity-sensitive destructor on a completion thread.
This is an invariant failure policy, not a normal overload policy; normal
overload returns synchronous `Backpressure` before registration.

The second of admission acceptance or completion transfers the lease and marks
native work done under the runtime mutex. Finalization cannot observe registry
retirement before the transfer. Managed execution also drains deferred slots
after `hub.run()` returns and before reporting loop exit, so a final stop does
not depend on one more ordinary processing pass.

Each deferred-drain pass advances once through the slot array, so its scan is
O(N), not a restarted O(N²) scan. A concurrent insertion behind the scan cursor
is left for a subsequent coalesced wake/pass or finalization. Destructors run
outside the state mutex and may affect elapsed drain time. This change does
not remove the separately documented O(N²) allocation-free stop traversal.

## Stop and cleanup observations

When stop is pending on a running hub, removing the last registry entry must
signal the hub, not just the runtime condition variable. This includes a
synchronous native rejection (no admitted handle) and both pre-start deadline
outcomes (admitted handles). `retire()` decides under the state mutex; its
caller requests hub stop after unlocking. The Managed tests hold the producer
inside adapter admission or callback posting, request stop, then release it.
They check the upstream stop flag **before** the first `shutdown()`, which
could otherwise supply a missing signal. No extra task wakes that loop.

The separate Managed capacity tests first observe adapter destruction with
no new work, then post a fence directly to the hub. Destruction alone does
not prove the lease decrement has run. The fence executes after the drain
without reserving an operation slot, even at `max_in_flight == 1`.

## Qualification ledger

`FIXED` below means the code and focused regression exist in this change; it
does not imply that a new exact-head CI run has completed. Publish the exact
commit and workflow runs when qualifying this correction. Earlier CI on
`707063fe26876dd5652a940c9651fdfc43d33319` does not qualify the stop fixes.

| Finding | Classification | Evidence / remaining gate |
| --- | --- | --- |
| Deadline could win after `post_at()` but before async `start()` reservation | FIXED | `async_deadline_registration_race()`: production timeout is forced in the uncommitted-registration window; adapter start count remains zero, `TimedOut` is delivered once, capacity is reused, and shutdown succeeds |
| Terminalization or rejection could report quiescence while another thread destroyed a callback capture | FIXED | `callback_destruction_quiescence()`: blocked capture destructor, normal and emergency completion, and rejection racing stop |
| Inline completion could retire the operation before native admission returned | FIXED | `shutdown_during_inline_async_completion()`: shutdown times out, the registry and adapter stay live, and the duplicate response cannot replace the first outcome |
| A competing External shutdown could wait on the finalizer beyond its timeout | FIXED | `concurrent_external_shutdown_deadline()`: monotonic elapsed time and `ShutdownTimedOut` while the owner is still inside the deferred adapter destructor |
| Deadline registration rejection leaked native lease capacity | FIXED | `operation_deadline_semantics()`: closed task manager, `max_in_flight == 1`, first handle is `Shutdown`, next native admission succeeds |
| External finalization could deadlock on adapter self-shutdown | FIXED | `external_adapter_self_shutdown()`: sole deferred owner, no consumer pass, nested `shutdown(0ms)` reports `QuiescencePending`, outer shutdown succeeds and adapter expires |
| Last native reservation could retire without stopping Managed execution | FIXED | `managed_stop_during_native_admission()` and `managed_stop_during_native_deadline()`: rejected start, expired deadline and rejected timer registration all signal the hub before the first successful shutdown |
| External private-worker abandonment could abort on self-join | FIXED with constrained policy | `blocking_transport_bridge_semantics()`: public runtime destroyed during `send()`; worker exits before the weak core probe is locked |
| External native abandonment could destroy adapter on completion thread | FIXED with constrained policy | `native_async_transport_semantics()`: destroy public runtime before delayed completion; adapter remains retained and is not destroyed on callback thread |
| Deferred drain restarted slot scan | FIXED | One forward scan in `release_deferred_async_transports()`; bounded burst regressions exercise release/capacity reuse |
| Impossible slot overflow silently destroyed adapter on completion thread | FIXED | Count/slot invariant above; fail-closed invariant path in `defer_async_transport_locked()` |
| Native retirement could precede deferred lease transfer during stop | FIXED | Atomic handoff/retirement once completion and admission are reconciled; Managed final drain; gated native-completion shutdown regression in both modes |
| Managed capacity check could race lease accounting | FIXED | `wait_for_hub_fence()` precedes reuse at capacity one and between two bursts of 128 completions from four threads; bursts also check hub-thread destruction |
| Full reclaimable external abandonment without consumer/finalizer | STILL_OPEN | Current policy retains resources; requires separately reviewed ownership handoff before claiming this guarantee |
| Native kurlyk adapter, HTTP/XRPC mapping, real `getProfile` | STILL_OPEN | No implementation or end-to-end network qualification exists; alpha remains blocked |

Required checks for the corrective exact head are Debug and Release CTest,
managed/external native burst and capacity reuse, installed runtime consumer,
Doxygen, Markdown links, `git diff --check`, and supported Linux TSan and
ASan/UBSan CI jobs. Job counts must be taken from the named workflow run, not
combined with step or duplicate push/pull-request counts.

Abandonment tests retain only a weak core probe while the public runtime is
destroyed. The blocking test uses `set_value_at_thread_exit()`: readiness
follows destruction of the worker task's local operation owner, not merely
return from `send()`. The native test joins the completion thread. Only then
does either test check quarantine, lock the probe for private test-only
shutdown on the test thread, and verify core expiry. This avoids masking a
last-owner defect or leaking the quarantine into LeakSanitizer. The hook is
not an installed API or a production reclamation mechanism.

## Compatibility and follow-up

No public type, signature, dependency, worker count, or scheduler changes.
The external abandonment guarantee is narrowed explicitly: safety fallback
does not imply reclaimability. Applications relying on implicit cleanup of an
active external runtime must retain it and await successful shutdown instead.

Do not refactor the runtime state machine or add a background reaper in this
corrective. After lifecycle acceptance, split the oversized implementation and
semantic test suites along existing ownership boundaries in a separate PR.
