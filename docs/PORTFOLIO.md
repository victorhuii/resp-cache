# RESP Cache

A toy Redis-style in-memory string cache with incremental RESP2 framing, a non-blocking poll loop and monotonic key expiration.

## Website copy

Readiness-based I/O, incremental protocol parsing, pipelining, fair work budgets, short writes, half-close handling, hash tables and expiration clocks. The project exposes operating-system and wire-format behavior directly rather than delegating it to a framework.

## Implementation contributions

- One poll event loop: Serialize cache mutations without mutexes while multiplexing clients
- Input/output bounds and 16-command turn budget: Keep slow clients and pipelines from monopolizing memory or execution
- Monotonic deadlines with lazy and active sweeps: Avoid wall-clock jumps and reclaim keys without requiring GET

## Resume evidence

- Built a standalone C infrastructure tool with 5 real-OS integration checks, bounded inputs and explicit failure handling.
- Implemented and tested per-client incremental resp buffers and lazy and active monotonic expiry with documented limits.

[Captured run](demo.txt) · [Verification](VERIFICATION.md) · [Generated result figure](assets/verification.svg). This figure summarizes test evidence; it is not a browser screenshot or performance benchmark.

## Live browser lab

[Try it](https://resp-cache.pages.dev) · [Proof](PROOF.md) · [Browser screenshot](assets/browser-demo.png)

Runs the actual C RESP parser, command dispatcher, key table and monotonic expiration logic. State is private to one tab, with active expiration ticks. It does not start the native poll/TCP listener or provide shared persistent storage.

The WebAssembly bridge includes the native source directly to keep parser and algorithm behavior shared. Plain HTML/CSS and one worker avoid framework overhead; separate native and browser checks make the runtime boundary reviewable.
