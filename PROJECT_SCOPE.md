# Scope and acceptance

A toy Redis-style in-memory string cache with incremental RESP2 framing, a non-blocking poll loop and monotonic key expiration.

- Implement the core with POSIX C and the standard library; no framework/parser/compression dependency.
- Check real OS/network behavior, malformed inputs and resource boundaries.
- Run regular and address/undefined-behavior sanitizer builds.
- Document supported behavior and exclusions; independently runnable repo with CI and portfolio evidence.

RESP2 arrays of bulk strings only; commands: PING, ECHO, SET [PX milliseconds | EX seconds], GET, DEL, EXISTS, EXPIRE, PTTL, DBSIZE and QUIT. No RESP3, inline commands, transactions, persistence, replication, auth, TLS, collections or full Redis compatibility. Maximum 128 clients, 64 KiB input/output buffers per client, 16 arguments, 16 KiB bulk arguments, 1 KiB SET/GET keys, 4,096 entries and 8 MiB stored key/value bytes. No eviction policy; writes beyond the budget return OOM. Idle clients have no idle-time eviction. Active expiry visits 32 hash buckets per event-loop tick; lookups also expire matching buckets.
