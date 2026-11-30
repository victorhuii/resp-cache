# RESP Cache

A toy Redis-style in-memory string cache with incremental RESP2 framing, a non-blocking poll loop and monotonic key expiration.

[Architecture](docs/ARCHITECTURE.md) · [Design choices](docs/DECISIONS.md) · [Portfolio](docs/PORTFOLIO.md) · [Captured demo](docs/demo.txt)

![Captured real run, rendered as a generated transcript figure](docs/assets/demo.png)

## Build and run

Requires a C11 compiler, Make, POSIX sockets/process APIs, and Python 3 for checks. macOS and Linux are targeted. No third-party runtime packages.

```sh
make
./build/server 6379
make test
```

Servers bind **127.0.0.1**. Port `0` selects a free port and prints `LISTEN <port>`.

## Concepts

Readiness-based I/O, incremental protocol parsing, pipelining, fair work budgets, short writes, half-close handling, hash tables and expiration clocks.

## Supported scope and limits

RESP2 arrays of bulk strings only; commands: PING, ECHO, SET [PX milliseconds | EX seconds], GET, DEL, EXISTS, EXPIRE, PTTL, DBSIZE and QUIT. No RESP3, inline commands, transactions, persistence, replication, auth, TLS, collections or full Redis compatibility. Maximum 128 clients, 64 KiB input/output buffers per client, 16 arguments, 16 KiB bulk arguments, 1 KiB SET/GET keys, 4,096 entries and 8 MiB stored key/value bytes. No eviction policy; writes beyond the budget return OOM. Idle clients have no idle-time eviction. Active expiry visits 32 hash buckets per event-loop tick; lookups also expire matching buckets.

## Verification

5 integration tests pass using real sockets/processes. Independent decoding/client behavior and failure cases are described in [verification](docs/VERIFICATION.md). No benchmark or production deployment is claimed.

## References and attribution

Original implementation for this project; protocol and operating-system semantics follow these primary references:

- [RESP protocol](https://redis.io/docs/latest/develop/reference/protocol-spec/)
- [Redis expiration semantics](https://redis.io/docs/latest/commands/expire/)

MIT-licensed code. No upstream server, cache or shell implementation was copied. These native programs require OS sockets/processes and are not Cloudflare Pages applications.
