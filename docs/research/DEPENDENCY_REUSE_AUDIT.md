# Dependency reuse audit

Only **event-hub-cpp** is integrated, and only in the opt-in Runtime. Foundation
has no dependency on these libraries. The [runtime contract](../contracts/OPERATION_RUNTIME.md)
and [implementation status](../IMPLEMENTATION_STATUS.md) describe what ships.
This is source review, not a claim that upstream test suites were run. Each
source link below uses the revision in this table; recheck it on an upgrade.

| Upstream | Audited revision | Scope |
| --- | --- | --- |
| event-hub-cpp | [`e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3`](https://github.com/LimiNode/event-hub-cpp/tree/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3) | Runtime gitlink |
| kurlyk v1.2.0 | [`509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d`](https://github.com/LimiNode/kurlyk/tree/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d) | Future HTTP adapter (peeled tag) |
| time-shield-cpp | [`d5f1203f24341e4146af35d5bb36e762056d181f`](https://github.com/LimiNode/time-shield-cpp/tree/d5f1203f24341e4146af35d5bb36e762056d181f) | Calendar and timestamp precision |
| log-it-cpp | [`1416f5284bc60f3cab2ab806cae55eb7e885ccd1`](https://github.com/LimiNode/log-it-cpp/tree/1416f5284bc60f3cab2ab806cae55eb7e885ccd1) | Optional diagnostics |
| imtg | [`b4111a6aaf7d3ce4b73b5b416e2a23a7d3ae5d47`](https://github.com/LimiNode/imtg/tree/b4111a6aaf7d3ce4b73b5b416e2a23a7d3ae5d47) | Transport and packaging precedent |
| adelia-cpp | [`30a27a22e4163e505ee7b6cae04667b7dd6d3186`](https://github.com/LimiNode/adelia-cpp/tree/30a27a22e4163e505ee7b6cae04667b7dd6d3186) | Value types and review practice |
| tts-front-cpp | [`af3bbc480901b7ac1ace943c0a5b1ba654235ddc`](https://github.com/LimiNode/tts-front-cpp/tree/af3bbc480901b7ac1ace943c0a5b1ba654235ddc) | UTF-8 validation |
| mdbx-containers | [`860947563cb2d908ea596561bc8844d4448423e2`](https://github.com/LimiNode/mdbx-containers/tree/860947563cb2d908ea596561bc8844d4448423e2) | Optional persistence |
| hmac-cpp | [`d3d9c065b9f05349725897340c6e1acf0b4dcf6a`](https://github.com/LimiNode/hmac-cpp/tree/d3d9c065b9f05349725897340c6e1acf0b4dcf6a) | Keyed message authentication |

`REUSE` means use an upstream facility directly; `ADAPT` means translate at
a boundary or reuse a design, not an entire SDK. `KEEP_LOCAL` preserves an SDK
contract. `UPSTREAM_FIX` needs a change before adoption; `DEFER` has no current
consumer. These decisions do not authorize new dependencies.

## Implemented: event-hub-cpp and the SDK boundary

| Decision | Source and API | Scope and remaining checks |
| --- | --- | --- |
| REUSE | [ModuleHub](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/module_hub.hpp) `run`, `process_once`, `set_notifier`, `request_stop`; [Module](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/module.hpp) `private_thread` | One managed hub thread or one application-driven external consumer. The SDK leases the notifier (upstream borrows it); the bounded blocking lane uses a module worker, not a second event loop. |
| REUSE | [TaskManager](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/task_manager.hpp) `post`, `post_at`, `cancel`; [ModuleHub::next_deadline](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/module_hub.hpp#L243-L261); [EventBus](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/event_bus.hpp) `next_awaiter_deadline` | A single monotonic scheduler. The pinned hub already includes bus awaiters; retain earlier-deadline wake-up and cancellation tests on upgrades. Real-clock integration checks complement forced transitions: no injectable scheduler clock here. |
| KEEP_LOCAL | [TaskManager](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/task_manager.hpp#L610-L673) `process`, exception handling; [Module::shutdown](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/module.hpp#L130-L180) | Processing quotas and priority queues do not bound admissions or prove callback quiescence. The SDK owns capacity, rejection, first-winner terminalization, exception containment, suppression and shutdown. No promise of fairness or reclamation after abandoning an active External runtime. |
| ADAPT | [Task](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/task.hpp), [TaskManager::post](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/task_manager.hpp#L125-L153) | The default path submits the guarded closure directly. Injected executors still receive `ExecutorTask`. Retain the drop guard: acceptance is not execution. |
| DEFER | [EventEndpoint](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/event_endpoint.hpp) subscriptions, [EventAwaiter](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/event_awaiter.hpp) and [CalendarScheduler](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/calendar_scheduler.hpp) | Not a public stream or calendar API. Event delivery needs its own bounds and close protocol. Calendar jobs can use the existing task manager if ever needed. |

**Callable compatibility.** Upstream `Task` type-erases work returning void,
with zero arguments or a `TaskContext&`. It cannot replace typed work or
result-bearing callbacks. Even changing only the `ExecutorTask` alias would
change the virtual `IExecutor::post` parameter, downstream overrides, ABI and
conversion rules. [ADR-0005](../adr/0005-executor-abstraction.md) keeps the
public type; neither another wrapper nor a new executor contract is needed.

**Cancellation — KEEP_LOCAL.** The copyable
[event-hub source](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/include/event_hub/cancellation.hpp) has a relaxed shared flag,
`void cancel()` and `reset()` (old tokens keep the previous state). The
[SDK source](../../src/bsky_cpp/core/cancellation.hpp) is non-copyable and
[reports the first request](../../src/bsky_cpp/core/cancellation.cpp) via
compare/exchange with acquire/release ordering. There is no reset. Cancelling
a timer task does not settle an operation. Keep one SDK source for work and
native transports; map that intent to backend cancellation without introducing
a second terminal authority.

**Package — REUSE.** The [build](../../CMakeLists.txt) consumes
`event_hub::event_hub` ([export](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/CMakeLists.txt#L31-L35);
[compatibility alias](https://github.com/LimiNode/event-hub-cpp/blob/e3580057a0273e7004cd4fd91ad9ae7d74d4c5b3/cmake/event-hub-cppConfig.cmake.in):
`event-hub-cpp::event-hub-cpp`). Prefer an existing target or installed
package, then the pinned flat submodule. The [installed config](../../cmake/bsky_cppConfig.cmake.in)
discovers Threads and event-hub-cpp only for the runtime component.

## Proposed: native HTTPS GET via Kurlyk v1.2.0

No HTTP backend is part of this change. A future adapter must implement the
[existing seam](../../src/bsky_cpp/runtime/async_transport.hpp), not introduce
its own operation runtime. These are source observations and acceptance gates:

| Decision | Source and API | Adapter requirements |
| --- | --- | --- |
| REUSE | [CMake](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/CMakeLists.txt), [package config](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/cmake/kurlykConfig.cmake.in) | Only the adapter needs `kurlyk::kurlyk` (upstream CMake 3.21, client component: CURL, OpenSSL, Threads, Asio or Boost.Asio, Simple-WebSocket-Server). No HTTP server component. Test installed consumption and absence from the foundation and Runtime dependency graphs. |
| ADAPT | [startup](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/startup/runtime.hpp), [NetworkWorker](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/core/NetworkWorker.hpp#L179-L215) | The worker is process-wide. Coordinate a shared startup/shutdown lease across clients. A callback can request stop, not wait for drain. Test two users and last-owner release off the worker; never stop a host-owned instance. |
| ADAPT | [HttpClient::submit_request](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/HttpClient.hpp#L619), [SubmitResult](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/types/SubmitResult.hpp), [HttpRequestManager](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/HttpRequestManager.hpp#L54-L118) | Manager admission tracks pending/group requests under lock and notifies after unlock. The optional client cap is not global; direct manager producers can bypass it. Reject synchronously without callback; after acceptance forward one final completion, even if cancellation already won in Runtime. |
| ADAPT | [HttpRequestManager::try_cancel_request_by_id](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/HttpRequestManager.hpp#L274-L283), [HttpClient::cancel_requests](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/HttpClient.hpp#L39-L81) | Use non-waiting request cancellation; group cancellation only for a dedicated group. A snapshot can miss an already-finished request. A successful enqueue is not proof of completion. Destruction calls cancellation, which can wait off-worker; keep client teardown off callback/loop paths and outside SDK locks. |
| ADAPT | [HttpResponse](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/data/HttpResponse.hpp), [HttpRequestHandler](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/HttpRequestManager/HttpRequestHandler.hpp#L80-L130) | `ready` means final, not successful. Distinguish real HTTP errors (including HTTP error codes) from cancellation, timeout (synthetic 499), and curl failure without status (possibly 451). Check error category and cancellation context, not status alone. Test real 451/499 and repeated completion. |
| REUSE | [HttpRequest limits](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/data/HttpRequest.hpp#L39-L67), [receive path and TLS options](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/HttpRequestManager/HttpRequestHandler.hpp#L289-L375) | Bound body and receive memory separately. Verify CA/trust and peer/host checks, including Windows; disable redirects and verbose header logs. Check seconds-based timeout conversion; the SDK steady deadline still owns the terminal race. |
| REUSE | [HttpRateLimiter](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/HttpRequestManager/HttpRateLimiter.hpp), [retry fixture](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/tests/integration/http_retry_streaming_main.cpp#L115-L148) | Use upstream partition/token accounting, not another limiter. The handler counts total attempts; a receive error or streamed chunk inhibits retry. Start with one attempt. SDK policy decides retry safety, partition identity and any future uncertain write outcome. |
| ADAPT | [CaseInsensitiveMultimap](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/utils/CaseInsensitiveMultimap.hpp) | Preserve repeated fields (test separate `Set-Cookie` values), not global wire order. Raw order would need an upstream capture facility. |
| KEEP_LOCAL | [URL helpers](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/utils/url_utils.hpp), [percent decoding](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/utils/percent_encoding.hpp) | Not interchangeable with strict SDK validation: authority parsing has different IPv6/port coverage and form decoding treats `+` as space without strict rejection of malformed `%HH`. Keep HTTP and AT URI grammars separate even when sharing ASCII predicates. |
| DEFER | [WebSocketClient](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/websocket/WebSocketClient.hpp#L361-L410), [OAuthPkceClient](https://github.com/LimiNode/kurlyk/blob/509a5fc25139d98e19ccfc8024dfaa8e6cfdcf3d/include/kurlyk/http/auth/OAuthPkceClient.hpp) | Reconnect and send-queue knobs do not supply replay, gap handling or stream backpressure. Generic PKCE is not the AT Protocol OAuth profile. |

**Open integration question:** the existing token is cooperative. A future
adapter needs a reviewed, race-safe route from cancellation before/during/after
request-ID publication to non-blocking cancellation. Test completion during
`start`, cancellation vs final delivery, delayed cleanup and shutdown. Do not
poll a future on the hub or add a per-request waiter. XRPC and authentication
are separate, later decisions.

## Reference implementations, not new dependencies

### imtg and LogIt++

- **ADAPT** — imtg's [KurlykHttpTransport.cpp](https://github.com/LimiNode/imtg/blob/b4111a6aaf7d3ce4b73b5b416e2a23a7d3ae5d47/src/imtg/telegram_transport/KurlykHttpTransport.cpp)
  checks errors and the HTTP status range, moves response bytes and retains
  repeated fields. Reuse its limits, TLS, no-redirect and diagnostics checklist
  ([implementation boundary](https://github.com/LimiNode/imtg/blob/b4111a6aaf7d3ce4b73b5b416e2a23a7d3ae5d47/docs/adr/0014-kurlyk-http-implementation-boundary.md)).
  **KEEP_LOCAL** — do not port its blocking wait, polling or Telegram error
  model. HTTP errors with bodies must remain available for protocol decoding.
- **ADAPT** — study imtg's [Kurlyk](https://github.com/LimiNode/imtg/blob/b4111a6aaf7d3ce4b73b5b416e2a23a7d3ae5d47/cmake/ImtgKurlykDependency.cmake)
  and [LogIt++](https://github.com/LimiNode/imtg/blob/b4111a6aaf7d3ce4b73b5b416e2a23a7d3ae5d47/cmake/ImtgLogitDependency.cmake) providers and installed
  consumer checks. Prefer existing compatible targets, then packages, with
  pinned flat source fallbacks only when approved. Do not copy imtg's
  [logging dependency policy](https://github.com/LimiNode/imtg/blob/b4111a6aaf7d3ce4b73b5b416e2a23a7d3ae5d47/docs/adr/0012-optional-logit-diagnostics.md)
  into foundation.
- **REUSE** — for future diagnostics, use LogIt++ [Logger](https://github.com/LimiNode/log-it-cpp/blob/1416f5284bc60f3cab2ab806cae55eb7e885ccd1/include/logit_cpp/logit/Logger.hpp) (`get_instance`, `add_logger`,
  `log`, `shutdown`), [queue policy](https://github.com/LimiNode/log-it-cpp/blob/1416f5284bc60f3cab2ab806cae55eb7e885ccd1/include/logit_cpp/logit/detail/QueuePolicy.hpp) and
  [MemoryLogger](https://github.com/LimiNode/log-it-cpp/blob/1416f5284bc60f3cab2ab806cae55eb7e885ccd1/include/logit_cpp/logit/loggers/MemoryLogger.hpp) for optional,
  bounded logging and redaction tests. Leave configuration to the application
  and keep vendor types private. No SDK-owned process logger,
  global shutdown, or logging inside operation locks. **KEEP_LOCAL** —
  `Error` is structured, allowlisted diagnostic data. Never forward raw
  requests, bodies, authorization fields or bearer tokens to a sink.

### Time Shield

- **UPSTREAM_FIX** — [parse_fraction_to_ms](https://github.com/LimiNode/time-shield-cpp/blob/d5f1203f24341e4146af35d5bb36e762056d181f/include/time_shield/text/time_parser.hpp#L556-L584)
  rejects a fourth digit although [parse_iso8601](https://github.com/LimiNode/time-shield-cpp/blob/d5f1203f24341e4146af35d5bb36e762056d181f/include/time_shield/text/time_parser.hpp#L997-L1011)
  documents 1–9. Require 1/3/6/9-digit successes, 10-digit rejection and an
  explicit rounding/truncation rule before relying on it.
- **ADAPT** — [DateTime::try_parse_iso8601](https://github.com/LimiNode/time-shield-cpp/blob/d5f1203f24341e4146af35d5bb36e762056d181f/include/time_shield/datetime/DateTime.hpp#L156-L204)
  is millisecond-based. A future Lexicon wrapper must retain the original text
  even if it uses an instant for comparison. **DEFER** —
  [ZonedClock](https://github.com/LimiNode/time-shield-cpp/blob/d5f1203f24341e4146af35d5bb36e762056d181f/include/time_shield/timezone/ZonedClock.hpp) belongs to calendar/presentation
  features, not canonical record content.
- **KEEP_LOCAL** — do not introduce a second scheduler via
  [TimerScheduler](https://github.com/LimiNode/time-shield-cpp/blob/d5f1203f24341e4146af35d5bb36e762056d181f/include/time_shield/timers/TimerScheduler.hpp); both already use
  `steady_clock`. **DEFER** — [NTP service](https://github.com/LimiNode/time-shield-cpp/blob/d5f1203f24341e4146af35d5bb36e762056d181f/include/time_shield/ntp/ntp_time_service.hpp).
  If calendar integration is approved, share one `time_shield::time_shield`
  target and explicitly disable `TIME_SHIELD_ENABLE_NTP_CLIENT` (defaults
  on in the [audited build](https://github.com/LimiNode/time-shield-cpp/blob/d5f1203f24341e4146af35d5bb36e762056d181f/CMakeLists.txt)).

### Value types, UTF-8, persistence and message authentication

- **KEEP_LOCAL** — ADELIA [ResultStorage](https://github.com/LimiNode/adelia-cpp/blob/30a27a22e4163e505ee7b6cae04667b7dd6d3186/src/adelia/core/result.hpp)
  uses optional storage, its own failure model and assignment policy. The
  [SDK result](../../src/bsky_cpp/core/result.hpp) uses a value/error variant
  with deleted assignment for `Result<T>`. **ADAPT** — use the
  [API checklist](https://github.com/LimiNode/adelia-cpp/blob/30a27a22e4163e505ee7b6cae04667b7dd6d3186/docs/PUBLIC_API_REVIEW_CHECKLIST.md),
  [exception policy](https://github.com/LimiNode/adelia-cpp/blob/30a27a22e4163e505ee7b6cae04667b7dd6d3186/docs/RESULT_AND_EXCEPTION_POLICY.md) and
  [performance guide](https://github.com/LimiNode/adelia-cpp/blob/30a27a22e4163e505ee7b6cae04667b7dd6d3186/docs/guides/cpp-performance.md) for ownership,
  exception and measured allocation reviews, not as a binary dependency.
- **KEEP_LOCAL** — tts-front-cpp
  [is_valid_utf8 / decode_utf8](https://github.com/LimiNode/tts-front-cpp/blob/af3bbc480901b7ac1ace943c0a5b1ba654235ddc/src/tts_front/core/utf8.cpp#L17-L48)
  builds a vector of code points. The SDK's
  [identifier validator](../../src/bsky_cpp/atproto/identifiers.cpp)
  scans bytes without allocating a code-point table (percent decoding is a
  separate step). Do not link a speech frontend for this. Compare overlong
  forms, truncated sequences, surrogates and the U+10FFFF boundary before
  adopting a shared, independent validator. Validation does not count
  graphemes or convert protocol byte offsets.
- **DEFER** — mdbx-containers [Transaction](https://github.com/LimiNode/mdbx-containers/blob/860947563cb2d908ea596561bc8844d4448423e2/include/mdbx_containers/common/Transaction.hpp) and
  [commit / rollback](https://github.com/LimiNode/mdbx-containers/blob/860947563cb2d908ea596561bc8844d4448423e2/include/mdbx_containers/common/Transaction.ipp#L244-L310) can support local
  checkpoints behind an optional store. Local transactions cannot make
  remote writes atomic. Define recovery, encryption and key ownership first.
- **DEFER** — hmac-cpp [get_hmac](https://github.com/LimiNode/hmac-cpp/blob/d3d9c065b9f05349725897340c6e1acf0b4dcf6a/include/hmac_cpp/hmac.hpp)
  ([implementation](https://github.com/LimiNode/hmac-cpp/blob/d3d9c065b9f05349725897340c6e1acf0b4dcf6a/src/hmac.cpp)) is for an explicitly specified
  keyed MAC. It is not a CID parser or a DPoP signing implementation.
