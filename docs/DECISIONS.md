# Design choices

| Choice | Reason | Tradeoff |
| --- | --- | --- |
| One poll event loop | Serialize cache mutations without mutexes while multiplexing clients | Fixed client cap and linear readiness scan; not a throughput claim. |
| Input/output bounds and 16-command turn budget | Keep slow clients and pipelines from monopolizing memory or execution | Slow readers pause input and oversized work is rejected. |
| Monotonic deadlines with lazy and active sweeps | Avoid wall-clock jumps and reclaim keys without requiring GET | Expired entries can occupy budget until their sweep; no persistence or distributed clock. |
