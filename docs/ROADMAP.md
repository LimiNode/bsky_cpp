# Roadmap

Progress is dependency-gated. A later milestone cannot silently bypass an
invariant or contract from an earlier one.

## D0 — Architecture Foundation (complete)

- **Scope:** documentation, contracts, governance, terminology, and ADR.
- **Prerequisites:** repository baseline and current AT Protocol references.
- **Deliverables:** architecture, invariants, all contract documents, guides,
  status, scenarios, and roadmap.
- **Acceptance:** links resolve, terms are consistent, every contract states
  inputs/outputs/errors/lifetime/concurrency, and no implementation is implied.
- **Testing:** `git diff --check`, documentation link and terminology checks.
- **Deferred:** all production code, dependencies, generated schemas, and
  network integrations.

## M0 — Engineering Scaffold

- **Prerequisites:** D0 contracts approved.
- **Deliverables:** CMake targets, C++17 library layout, test harness, CI,
  `Result`/error/cancellation primitives, and documentation checks.
- **Acceptance:** clean configure/build/test with no optional backend required;
  negative and cancellation paths are tested.
- **Testing:** compiler matrix, sanitizers, unit tests, and diff/link checks.
- **Deferred:** real XRPC calls and generated Lexicons.

### M0a — Project scaffold (complete)

- **Scope:** C++17 CMake library target, public include layout, install/export,
  smoke test, CTest, documentation link check, and cross-platform CI.
- **Acceptance:** a consumer uses `find_package(bsky_cpp CONFIG REQUIRED)` and
  links `bsky_cpp::bsky_cpp` without optional dependencies.
- **Deferred:** Result/Error/cancellation semantics and all network behavior.

### M0b — Core primitives (complete)

- **Prerequisites:** M0a.
- **Deliverables:** `Result<T>`, `Result<void>`, typed `Error`, diagnostic
  metadata redaction, cancellation source/token, and focused tests.
- **Acceptance:** C++17 success/error paths, move-only results, concurrent and
  repeated cancellation, owner destruction, and applicable race tests pass.
- **Deferred:** network futures, executors, and callback machinery until the
  async vocabulary is selected by ADR.

### M0c — Async API and execution contract (docs-only)

- **Prerequisites:** M0b primitives and ADR-0001.
- **Deliverables:** ADR-0002, callback-first operation contracts,
  `OperationHandle`/executor/lifetime policy, conceptual C++17 snippets, and
  the async conformance test plan.
- **Acceptance:** admission, terminal outcome, callback delivery, cancellation
  races, executor ownership, shutdown/quiescence, backpressure, and optional
  future-adapter boundaries are explicit and internally consistent.
- **Testing:** Markdown link checks, terminology review, and conformance cases
  ready for deterministic fake transport/executor implementation.
- **Deferred:** transport, XRPC, executor implementation, and callback
  machinery remain out of scope.

### M1a — Identifier primitives (implemented)

- **Prerequisites:** M0a/M0b primitives and the M0c contract.
- **Deliverables:** strict `Did`, `Handle`, `Nsid`, `RecordKey`, `AtUri`, `Cid`,
  and `StrongRef` value types with structural validation, canonical forms, and
  public consumer coverage.
- **Acceptance:** malformed identifiers are rejected with typed errors; CID
  validation decodes multibase/varint/multihash structure; AT Protocol CID and
  StrongRef restrictions are explicit in
  [`IDENTIFIERS.md`](contracts/IDENTIFIERS.md).
- **Testing:** pinned upstream syntax fixtures cover 335 valid/invalid DID,
  Handle, NSID, record-key, and AT URI cases; focused CID/StrongRef tests,
  install/export consumer use, Debug/Release builds, and sanitizer builds.
- **Deferred:** DID/handle resolution, transport, XRPC, persistence, and
  authenticated operations.

### M1b — Transport abstraction (implemented)

- **Prerequisites:** M1a and the M1 transport-neutral boundary.
- **Deliverables:** owned typed transport request/response values, a synchronous
  transport interface, header/body validation, cancellation observation, and a
  deterministic fake transport.
- **Acceptance:** no concrete HTTP dependency in the core; malformed URLs and
  headers are rejected; request/response bodies own their bytes; cancelled
  requests do not dispatch; installed consumers retain the public API.
- **Testing:** Debug/Release CTest, cancellation and header validation tests,
  install/export consumer, and sanitizer CI.
- **Deferred:** async operation admission/execution (M1c), XRPC encoding and
  protocol mapping (M1d), identity resolution, and network adapters.

### M1c — Operation runtime (partial, merged subset)

- **Prerequisites:** M1b, ADR-0002, and ADR-0004. The pinned event-hub
  snapshot includes the reviewed deadline-and-wake-up correction, so managed
  timed awaiters are covered for this runtime composition.
- **Review status:** The implemented subset, including the bounded blocking
  transport bridge, is merged and independently reviewed. The broader M1c
  gate remains partial by design. The optional future adapter is unimplemented;
  the transport-neutral native async seam is implemented as M1d1. PR #21
  corrects lifecycle/accounting paths, but reclaimable external abandonment
  without a consumer/finalization owner remains open.
- **Scope:** event-hub-cpp-backed managed and external execution composition,
  bounded operation admission, exactly-one terminal outcome, cancellation and
  completion races, typed `Result<T>` callback delivery, callback
  registration/quiescence, move-only callbacks and payloads, executor
  rejection, shutdown, lifetime leases, exception containment, and
  deterministic fake executor/transport tests.
- **Acceptance:** foundation still builds without optional dependencies;
  production runtime target has an explicit event-hub dependency; a
  transport-neutral high-level Client is separate from concrete network
  adapters; no parallel general-purpose scheduler or EventBus is implemented;
  all ADR-0002 guarantees relevant to the implemented subset are covered by
  deterministic tests. The opt-in `bsky_cpp::runtime` target implements the
  non-blocking void and callback-first typed-result subset documented in
  [OPERATION_RUNTIME.md](contracts/OPERATION_RUNTIME.md), including shared
  `IExecutor` callback dispatch with move-only tasks and observed suppression
  when an accepted task is dropped. It also implements optional cooperative
  operation deadlines through the existing event-hub `TaskManager`; deadlines
  use `steady_clock`, participate in the first-winner terminal race, and never
  forcibly interrupt running work. `Runtime::submit_blocking()` adds an opt-in
  bounded synchronous transport bridge using one ModuleHub-owned private
  worker; it does not create a second scheduler or per-request thread. Future
  adapters remain unimplemented. The transport-neutral native async M1d1 seam
  is implemented and tested, but the broader acceptance gate is still open.
  External callers must retain the runtime through successful shutdown;
  premature destruction can quarantine active worker/adapter resources rather
  than reclaim them. See the
  [lifecycle qualification](research/RUNTIME_LIFECYCLE_QUALIFICATION.md).
- **Deferred:** native kurlyk forwarding, HTTP/XRPC mapping, retries,
  rate-limit partitions, header conversion, Lexicon datetime integration,
  WebSocket, replay, persistence, and OAuth.

### M1d — Native transport/XRPC integration (partial)

- **Prerequisites:** M1c and a reviewed kurlyk adapter boundary. M1d0 defines
  the boundary; M1d1 implements the transport-neutral async completion seam.
- **Scope:** native completion forwarding, status/XRPC error mapping, operation
  retry/idempotency policy, rate-limit partitions/token release, response header
  conversion, transport cancellation, XRPC encoding/decoding, and timestamp
  validation with Lexicon string preservation.
- **Acceptance:** installed consumer and dependency export checks pass with
  pinned, non-duplicated dependencies and explicit transitive `find_dependency()`
  requirements.

The implementation is intentionally split into small reviewable slices:

- **M1d0 — integration contract (documented):** inspect the pinned kurlyk API and freeze
  completion, cancellation, ownership, error, dependency, and test boundaries.
- **M1d1 — native async seam (implemented subset):** `AsyncTransport`, its
  deterministic fake, and `Runtime::submit_async()` forward native completion
  into the existing runtime. This is not a network adapter or an end-to-end
  Bluesky request. It does not call the blocking bridge, add a second
  scheduler, or create per-request threads. The concrete kurlyk adapter and
  real HTTPS operation remain unimplemented.
- **M1d2 — basic XRPC:** add typed query/procedure encoding and response
  decoding with bounded buffers and protocol fixtures.
- **M1d3 — policy and security:** add transport/HTTP/XRPC error mapping,
  retry and idempotency rules, rate-limit accounting, endpoint/redirect/auth
  policy, and secret-redaction tests.
- **M1 closeout:** add DID/Handle resolution, endpoint discovery, and the
  first public read scenario with wire fixtures and installed-consumer checks.

The current release gate is explicit: M1d0 is documented, the M1d1
transport-neutral seam is implemented, and kurlyk, HTTP/XRPC mapping, and real
`app.bsky.actor.getProfile` are not implemented. The first public alpha remains
blocked until runtime lifecycle qualification and that read-only network
scenario are accepted; the prepared release manifest alone does not satisfy it.

### M4 advanced infrastructure gates

WebSocket reconnect, Jetstream replay/checkpoints/gaps, persistent recovery,
AT Protocol OAuth, streaming backpressure, and network-specific reconciliation
remain M4 gates. They must not block the deterministic M1c operation runtime.

## M1 — AT Protocol Foundation

- **Prerequisites:** M0c; current XRPC/Lexicon specifications pinned for
  tests.
- **Deliverables:** transport adapter, XRPC query/procedure API, DID/Handle
  resolution, AT URI/CID/StrongRef values, discovery and public read APIs.
- **Acceptance:** typed protocol errors, safe endpoint selection, timeout and
  cancellation behavior, and conformance fixtures.
- **Testing:** wire fixtures, malformed input, redirect/SSRF policy, and retry
  safety tests.
- **Deferred:** authenticated writes, UI, and AI orchestration.

## M2 — Authenticated Client

- **Prerequisites:** M1 and a reviewed credential-store seam.
- **Deliverables:** App Password sessions, posts/replies/quotes, thread
  builder, media upload, rich text, likes/follows/blocks, and profiles.
- **Acceptance:** StrongRef-correct replies, partial thread results, secret
  redaction, MIME/size validation, explicit operation ownership, and
  process-lifetime reconciliation for uncertain/partial publication.
- **Testing:** Lexicon fixtures, operation-specific idempotency/retry tests,
  Unicode facet tests, and in-process recovery tests. D0/M2 do not promise
  restart-safe recovery without durable journal/outbox support.
- **Deferred:** OAuth, durable stream processing, and DM.

## M3 — Social Client

- **Prerequisites:** M2 and current app/chat schemas.
- **Deliverables:** notifications, direct messages, multiple accounts,
  advanced media, and remaining social operations.
- **Acceptance:** public notifications/replies are distinct from private chat;
  routing and authorization are explicit.
- **Testing:** account isolation, pagination, permission failures, and load
  limits.
- **Deferred:** production-grade replay and optional integrations.

## M4 — Advanced Infrastructure

- **Prerequisites:** M1–M3 contracts and security review.
- **Deliverables:** AT Protocol OAuth (PAR, PKCE, DPoP, scopes, refresh),
  Jetstream/stream source, optional persistence, durable operation journal and
  outbox recovery, optional application-level event subscriptions/streams and
  replay adapters, and advanced infrastructure around the M1c runtime. The
  mandatory event-hub-backed operation runtime is introduced in M1c, not first
  in M4.
- **Acceptance:** identity verification, replay/checkpoint semantics,
  cursor-expiry/gap outcomes, backpressure, restart-safe reconciliation when a
  durable backend is configured, graceful shutdown, and no mandatory optional
  dependency.
- **Testing:** fault injection, duplicate/reorder/reconnect scenarios, and
  token-rotation tests.
- **Deferred:** exactly-once claims and provider-specific guarantees.

## M5 — Production Hardening

- **Prerequisites:** all required feature milestones and operational owners.
- **Deliverables:** conformance suite, fault injection, recovery drills,
  concurrency/security audits, observability, and release criteria.
- **Acceptance:** documented SLOs, reproducible builds, threat-model closure,
  and reviewed migration/recovery procedures.
- **Testing:** continuous integration matrix, fuzzing, sanitizers, and soak tests.
- **Deferred:** features without a supported protocol contract.
