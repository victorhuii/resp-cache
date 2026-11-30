# Design choices

| Choice | Reason | Tradeoff |
| --- | --- | --- |
| One poll event loop | Serialize cache mutations without mutexes while multiplexing clients | Fixed client cap and linear readiness scan; not a throughput claim. |
| Input/output bounds and 16-command turn budget | Keep slow clients and pipelines from monopolizing memory or execution | Slow readers pause input and oversized work is rejected. |
| Monotonic deadlines with lazy and active sweeps | Avoid wall-clock jumps and reclaim keys without requiring GET | Expired entries can occupy budget until their sweep; no persistence or distributed clock. |

## Live browser lab

[Try it](https://resp-cache.pages.dev) · [Proof](PROOF.md) · [Browser screenshot](assets/browser-demo.png)

Runs the actual C RESP parser, command dispatcher, key table and monotonic expiration logic. State is private to one tab, with active expiration ticks. It does not start the native poll/TCP listener or provide shared persistent storage.

The WebAssembly bridge includes the native source directly to keep parser and algorithm behavior shared. Plain HTML/CSS and one worker avoid framework overhead; separate native and browser checks make the runtime boundary reviewable.
