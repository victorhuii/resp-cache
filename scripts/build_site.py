"""Assemble a static page from checked-in browser artifacts. No network required."""
from pathlib import Path
import shutil,hashlib,json
r=Path(__file__).resolve().parents[1]
p=json.loads((r/'browser/proof.json').read_text())
for path,digest in p['sha256'].items():
    assert hashlib.sha256((r/path).read_bytes()).hexdigest()==digest, f'Stale artifact: {path}'
out=r/'site'
if out.exists(): shutil.rmtree(out)
out.mkdir()
for f in (r/'browser').iterdir():
    if f.suffix in {'.html','.css','.mjs','.wasm','.json','.txt'}: shutil.copy2(f,out/f.name)
shutil.copy2(r/'docs/assets/demo.png',out/'demo.png')
(out/'_headers').write_text("/*\n  X-Content-Type-Options: nosniff\n  Referrer-Policy: strict-origin-when-cross-origin\n  X-Frame-Options: DENY\n  Content-Security-Policy: default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; worker-src 'self'; style-src 'self'; img-src 'self'; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'\n/engine.wasm\n  Content-Type: application/wasm\n")
print('Static site built:',out)
