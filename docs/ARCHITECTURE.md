# Architecture

```mermaid
flowchart TD
  n0["Non-blocking TCP listener"]
  n1["poll readiness loop"]
  n2["Per-client incremental RESP buffers"]
  n3["Binary-safe hash table"]
  n4["Lazy and active monotonic expiry"]
  n5["Bounded queued partial writes"]
  n0 --> n1
  n1 --> n2
  n2 --> n3
  n3 --> n4
  n4 --> n5
```

Readiness-based I/O, incremental protocol parsing, pipelining, fair work budgets, short writes, half-close handling, hash tables and expiration clocks.

The implementation lives in `src/`; integration checks are in `tests/`. The HTTP gzip bitstream is separated into `src/gzip.c`; the cache and shell keep their small state machines in one source module each. See the README for bounds and unsupported behavior.

## Live browser lab

[Try it](https://resp-cache.pages.dev) · [Proof](PROOF.md) · [Browser screenshot](assets/browser-demo.png)

Runs the actual C RESP parser, command dispatcher, key table and monotonic expiration logic. State is private to one tab, with active expiration ticks. It does not start the native poll/TCP listener or provide shared persistent storage.

The WebAssembly bridge includes the native source directly to keep parser and algorithm behavior shared. Plain HTML/CSS and one worker avoid framework overhead; separate native and browser checks make the runtime boundary reviewable.
