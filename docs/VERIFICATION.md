# Verification

`make test`: 5 integration tests passed. AddressSanitizer and UndefinedBehaviorSanitizer checks run the same real-OS suite. CI repeats regular builds on Linux/macOS and sanitizer checks on Linux.

Raw RESP clients verify binary data, 3-byte fragmentation, pipelines and half-closing the write side. TTL checks cover lazy deletion, background expiry and overwrite clearing the TTL. Eighty clients complete while another client does not read its responses.

These are functional checks, not exhaustive conformance, fault-injection, throughput or Internet-hardening evidence.
