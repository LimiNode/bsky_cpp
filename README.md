# bsky_cpp

**Modern C++17 Client SDK for Bluesky & AT Protocol.**

`bsky_cpp` is a general-purpose, asynchronous client library. It is not a UI
framework and it does not contain AI/LLM character logic. The M0 milestones
provide the C++17 scaffold, `Result`, typed `Error`, cooperative cancellation,
and the documented async contract. M1a adds strict value types for AT Protocol
identifiers; M1b adds the transport-neutral request/response seam and fake
transport; M1c adds an opt-in event-hub-backed operation runtime; M1d1 adds the
transport-neutral native async completion seam. The network
client and XRPC implementation remain deferred.

## Documentation

- [Architecture](docs/ARCHITECTURE.md) and [invariants](docs/INVARIANTS.md)
- [Glossary](docs/GLOSSARY.md)
- [Roadmap](docs/ROADMAP.md) and [implementation status](docs/IMPLEMENTATION_STATUS.md)
- [Changelog](CHANGELOG.md) and [alpha release preparation](docs/releases/v0.1.0-alpha.1.md)
- [API contracts](docs/contracts/CLIENT_API.md)
- [Identifier contract](docs/contracts/IDENTIFIERS.md)
- [Engineering guides](docs/guides/coding-style.md)
- [Codebase orientation](docs/guides/codebase-orientation.md)
- [ADR-0001](docs/adr/0001-client-architecture.md)
- [ADR-0002](docs/adr/0002-async-execution-contract.md)
- [ADR-0005](docs/adr/0005-executor-abstraction.md)
- [ADR-0006](docs/adr/0006-operation-deadlines.md)
- [ADR-0007](docs/adr/0007-blocking-transport-bridge.md)
- [ADR-0008](docs/adr/0008-native-transport-xrpc-boundary.md)
- [Reference scenarios](docs/reference-scenarios.md)

The canonical documentation language is English. M0c examples remain
conceptual; the implemented runtime is selected with `BSKY_BUILD_RUNTIME=ON`.

The merged partial M1c runtime currently runs non-blocking `Result<void>` work,
supports
callback-first typed `Result<T>` operations, and provides an opt-in bounded
blocking transport bridge. Move-only payloads whose `Result<T>` move is
`noexcept`, the shared `IExecutor` callback dispatch seam, cooperative
`steady_clock` deadlines, and blocking bridge ownership/lifecycle are documented
in
[OPERATION_RUNTIME.md](docs/contracts/OPERATION_RUNTIME.md).
External-mode users must retain `Runtime` through successful explicit shutdown.
Early destruction safely retains active resources and does not guarantee their
reclamation; see the [lifecycle matrix](docs/research/RUNTIME_LIFECYCLE_QUALIFICATION.md).

## Includes

For the complete foundation public surface:

```cpp
#include <bsky_cpp.hpp>
```

The opt-in runtime component is included separately when
`BSKY_BUILD_RUNTIME=ON`:

```cpp
#include <bsky_cpp.hpp>
#include <bsky_cpp/runtime/runtime.hpp>
#include <bsky_cpp/runtime/async_transport.hpp>
```

For a focused dependency, include the owning domain directly:

```cpp
#include <bsky_cpp/atproto/identifiers.hpp>
```

Public headers are installed from the explicit CMake allowlist. Private
domain-local `detail/` headers are not part of the SDK.

## Quickstart

The foundation has no optional dependency. The runtime component uses the
pinned `event-hub-cpp` submodule, so clone with submodules when the runtime is
needed:

POSIX-compatible shell (`sh`, Bash, or Zsh):

```sh
git clone --recurse-submodules https://github.com/LimiNode/bsky_cpp.git
cd bsky_cpp

# Foundation-only build and install.
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug -DBSKY_BUILD_TESTS=ON
cmake --build build/debug --parallel
ctest --test-dir build/debug --output-on-failure
cmake --install build/debug --prefix build/install/foundation
```

For the opt-in operation runtime:

```sh
cmake -S . -B build/runtime -DCMAKE_BUILD_TYPE=Debug \
  -DBSKY_BUILD_TESTS=ON -DBSKY_BUILD_RUNTIME=ON
cmake --build build/runtime --parallel
ctest --test-dir build/runtime --output-on-failure
cmake --install build/runtime --prefix build/install/runtime
```

Windows PowerShell (the same commands without POSIX `\` continuations):

```powershell
git clone --recurse-submodules https://github.com/LimiNode/bsky_cpp.git
Set-Location bsky_cpp
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug -DBSKY_BUILD_TESTS=ON
cmake --build build/debug --parallel
ctest --test-dir build/debug --output-on-failure
cmake --install build/debug --prefix build/install/foundation
```

To include the optional runtime in PowerShell, configure a separate tree with
`-DBSKY_BUILD_RUNTIME=ON`, then build, test, and install that tree in the same
way.

An installed foundation consumer uses the foundation target only:

```cmake
find_package(bsky_cpp CONFIG REQUIRED)
target_link_libraries(app PRIVATE bsky_cpp::bsky_cpp)
```

An installed runtime consumer opts in explicitly:

```cmake
find_package(bsky_cpp CONFIG REQUIRED COMPONENTS runtime)
target_link_libraries(app PRIVATE bsky_cpp::runtime)
```

The alpha preview does not contain a Bluesky network `Client`, XRPC codec,
authentication, social operations, or a `kurlyk` adapter. The native async seam
is transport-neutral and the runtime is opt-in; these are not claims of a
working network integration.

## Scope and status

D0 establishes boundaries, typed asynchronous contracts, identity and
authorization rules, delivery/lifetime semantics, persistence seams, and a
dependency-gated implementation plan. M0c fixes the async execution contract
before protocol implementation. See
[`IMPLEMENTATION_STATUS.md`](docs/IMPLEMENTATION_STATUS.md) for the evidence
behind every status.

## License

See [LICENSE](LICENSE).
