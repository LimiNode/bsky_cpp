# Runtime lifecycle qualification

## Scope and decision

This audit supplements [OPERATION_RUNTIME.md](../contracts/OPERATION_RUNTIME.md)
and ADR-0004, ADR-0007, and ADR-0008 for PR #21. It separates operation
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
| External, explicit shutdown after transport completion | Shutdown invocation's local core lease | Serialized consumer/lifecycle finalization; adapter destruction on shutdown caller | `hub.shutdown()` never overlaps a consumer pass |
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
| Adapter rejects admission | Removed after reconciliation | Released directly unless inline completion already handed it off | Submission reconciles rejection, cancellation, and inline completion under one mutex |
| Adapter accepted, no completion yet | Present, including logical cancellation/timeout | One | State retains adapter until its promised completion |
| Native completion claims lease | May remain until callback retirement | One | State-to-deferred-slot handoff does not decrement |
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

Completion claim, slot transfer, and marking native work done are atomic under
the runtime mutex. Finalization cannot observe registry retirement before the
transfer. Managed execution also drains deferred slots after `hub.run()` returns
and before reporting loop exit, so a final stop does not depend on one more
ordinary processing pass.

Each deferred-drain pass advances once through the slot array, so its scan is
O(N), not a restarted O(N²) scan. A concurrent insertion behind the scan cursor
is left for a subsequent coalesced wake/pass or finalization. Destructors run
outside the state mutex and may affect elapsed drain time. This change does
not remove the separately documented O(N²) allocation-free stop traversal.

## Qualification ledger

`FIXED` below means the code and focused regression exist in this change; it
does not imply that a new exact-head CI run has completed. Publish the exact
commit and workflow run when qualifying this correction. Earlier CI on
`18002e572023c722b6a27b06b70c9f9233f1235b` does not qualify a later diff.

| Finding | Classification | Evidence / remaining gate |
| --- | --- | --- |
| Deadline registration rejection leaked native lease capacity | FIXED | `operation_deadline_semantics()`: closed task manager, `max_in_flight == 1`, first handle is `Shutdown`, next native admission succeeds |
| External private-worker abandonment could abort on self-join | FIXED with constrained policy | `blocking_transport_bridge_semantics()`: destroy public runtime after worker-entry handshake, release worker, observe return without abort; core self-lease quarantines hub |
| External native abandonment could destroy adapter on completion thread | FIXED with constrained policy | `native_async_transport_semantics()`: destroy public runtime before delayed completion; adapter remains retained and is not destroyed on callback thread |
| Deferred drain restarted slot scan | FIXED | One forward scan in `release_deferred_async_transports()`; bounded burst regressions exercise release/capacity reuse |
| Impossible slot overflow silently destroyed adapter on completion thread | FIXED | Count/slot invariant above; fail-closed invariant path in `defer_async_transport_locked()` |
| Native retirement could precede deferred lease transfer during stop | FIXED | Atomic claim/handoff/retirement in `complete_async()`; Managed final drain; gated native-completion shutdown regression in both modes |
| Managed burst cleanup/capacity regression missing | FIXED | Two gated bursts of 128 completions from four threads; sole runtime adapter owners; recorded hub-thread destruction; full next-burst admission |
| Full reclaimable external abandonment without consumer/finalizer | STILL_OPEN | Current policy retains resources; requires separately reviewed ownership handoff before claiming this guarantee |
| Native kurlyk adapter, HTTP/XRPC mapping, real `getProfile` | STILL_OPEN | No implementation or end-to-end network qualification exists; alpha remains blocked |

Required checks for the corrective exact head are Debug and Release CTest,
managed/external native burst and capacity reuse, installed runtime consumer,
Doxygen, Markdown links, `git diff --check`, and supported Linux TSan and
ASan/UBSan CI jobs. Job counts must be taken from the named workflow run, not
combined with step or duplicate push/pull-request counts.

Abandonment tests retain only a weak core probe while the public runtime is
destroyed. They first establish quarantine, then use a private test-only
shutdown hook from the safe test thread and verify that the weak core expires.
This avoids masking the original last-owner defect with a strong test owner,
and avoids deliberately leaking quarantined cores into LeakSanitizer. The hook
is not an installed API or a production reclamation mechanism.

## Compatibility and follow-up

No public type, signature, dependency, worker count, or scheduler changes.
The external abandonment guarantee is narrowed explicitly: safety fallback
does not imply reclaimability. Applications relying on implicit cleanup of an
active external runtime must retain it and await successful shutdown instead.

Do not refactor the runtime state machine or add a background reaper in this
corrective. After lifecycle acceptance, split the oversized implementation and
semantic test suites along existing ownership boundaries in a separate PR.
