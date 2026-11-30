# Evidence

[Live app](https://resp-cache.pages.dev) · [Native CI](https://github.com/victorhuii/resp-cache/actions/workflows/checks.yml) · [Browser CI](https://github.com/victorhuii/resp-cache/actions/workflows/browser.yml)

## What was checked

- **5 native integration tests** on macOS, with actual OS sockets/processes as relevant. Existing native CI also covers Linux/macOS and Linux sanitizers. See [test source](../tests) and [captured output](../browser/test-output.txt).
- **9 WebAssembly behavior assertions** in Node, using the compiled C core. They test protocol/parser behavior independently of the UI. HTTP gzip is decoded using Node's separate zlib implementation.
- **Real Chrome UI checks**: working default and custom inputs, visible error responses, browser gzip decoding for HTTP, cache expiration for RESP, shell syntax rejection, and a 390-pixel layout without horizontal overflow. The reproducible [browser script](../scripts/test_ui.mjs) captures the two screenshots below.
- [Source and artifact SHA-256 identities](../browser/proof.json). Site builds fail if covered C sources, the bridge, compiler script, core test script, captured log or compiled artifacts have changed. Hashes identify exact files; they are not a signature or independent security audit.

## Browser scope

Runs the actual C RESP parser, command dispatcher, key table and monotonic expiration logic. State is private to one tab, with active expiration ticks. It does not start the native poll/TCP listener or provide shared persistent storage.

C is compiled with Emscripten 7.0.1, executed in a dedicated browser worker with 32 MiB maximum memory. Input and protocol limits remain explicit. No public arbitrary-command service is involved. CI checks are correctness evidence for this documented subset; they do not establish full protocol conformance, production security or benchmark performance.

## Actual browser screenshots

![Desktop Chrome browser lab](assets/browser-demo.png)

[Mobile screenshot](assets/browser-mobile.png) · [Actual native transcript](demo.txt) · [Native transcript figure](assets/demo.png)
