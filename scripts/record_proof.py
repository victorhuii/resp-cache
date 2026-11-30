"""Capture actual checks and bind the public artifact to exact source files."""
from pathlib import Path
import subprocess,hashlib,json,datetime
r=Path(__file__).resolve().parents[1]
logs=[]
for command in [['make','test'],['node','scripts/test_browser.mjs']]:
 result=subprocess.run(command,cwd=r,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
 logs.append('$ '+' '.join(command)+'\n'+result.stdout)
 if result.returncode: print(result.stdout);raise SystemExit(result.returncode)
(r/'browser/test-output.txt').write_text('Native integration checks: local OS. WASM core checks: Node.\n\n'+'\n'.join(logs))
paths=list((r/'src').glob('*'))+list((r/'scripts').glob('*'))+[p for p in (r/'browser').iterdir() if p.name!='proof.json']
proof={'verified_at_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'toolchain':'Emscripten 7.0.1','evidence_scope':'Captured native tests on the local OS and C/WebAssembly behavior checks in Node. Real Chromium UI is checked separately by scripts/test_ui.mjs and CI. Native sockets/threads/subprocesses do not execute in the browser.','sha256':{str(p.relative_to(r)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths) if p.is_file()}}
(r/'browser/proof.json').write_text(json.dumps(proof,indent=2)+'\n')
print('Passing checks and source/artifact identities recorded.')
