# Deployment

[Live browser lab](https://resp-cache.pages.dev) · [Source](https://github.com/victorhuii/resp-cache)

Runs the actual C RESP parser, command dispatcher, key table and monotonic expiration logic. State is private to one tab, with active expiration ticks. It does not start the native poll/TCP listener or provide shared persistent storage.

The native program still runs locally with `make` and the README commands. Native sockets, threads and child-process behavior require a POSIX machine. The hosted page needs no backend, account, API key or paid service. It uses the original C core compiled to WebAssembly rather than a JavaScript reimplementation or recorded-response lookup.

## Build and publish

Checked-in browser artifacts keep ordinary builds inexpensive. Python 3 verifies source/artifact SHA-256 identities and assembles the site:

```sh
python3 scripts/build_site.py
python3 -m http.server 8000 --directory site
```

Open http://localhost:8000. `site/` is the Cloudflare Pages output directory. `wrangler.jsonc` records that directory. The deployment is a direct upload; pushing GitHub does not automatically publish a new site.

```sh
npx wrangler login
npx wrangler pages deploy --force site --project-name resp-cache --branch main
```

Use the actual HTTPS URL returned by Wrangler. No Cloudflare token belongs in source control. Security headers restrict scripts, workers and connections to this origin, permit WebAssembly compilation, deny framing, and disable MIME sniffing.

## Rebuild the C artifact after source changes

Install [official Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html), select **7.0.1**, activate its environment, then run:

```sh
python3 scripts/compile_browser.py
node scripts/test_browser.mjs
python3 scripts/record_proof.py
python3 scripts/build_site.py
```

`EMCC` can point to an explicit compiler path. The compile script records every flag; memory is capped at 32 MiB. The recording script refreshes `browser/proof.json` hashes and the captured log only after passing checks. Run the real browser checks and update screenshots when behavior or UI changes. Generated Emscripten runtime licensing is included in `browser/EMSCRIPTEN_LICENSE.txt`.

## Real browser checks

Node 22+ and Playwright are development-only tools:

```sh
npm install --no-save --package-lock=false playwright@1.65.1
npx playwright install chromium
node scripts/test_ui.mjs
```

The script starts a loopback static server and checks real C/WASM outputs, error states and the mobile layout. `BASE_URL` can target the deployed page. Desktop/mobile PNGs are actual Chromium screenshots, separate from the native transcript figure.
