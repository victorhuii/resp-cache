from pathlib import Path
import subprocess,json,os
r=Path(__file__).resolve().parents[1]
name=r.name
# Repository directory names may change. Detect the native source instead.
name='unix-shell' if (r/'src/shell.c').exists() else 'tcp-http-server' if (r/'src/gzip.c').exists() else 'resp-cache'
emcc=os.environ.get('EMCC','emcc')
exports=['_lab_run','_lab_output','_malloc','_free']+(['_lab_reset','_lab_clear_output','_lab_pending','_lab_tick'] if name=='resp-cache' else [])
cmd=[emcc,'browser/bridge.c']+(['src/gzip.c'] if name=='tcp-http-server' else [])+['-O2','--no-entry','-sMODULARIZE=1','-sEXPORT_ES6=1','-sENVIRONMENT=web,worker,node','-sALLOW_MEMORY_GROWTH=1','-sMAXIMUM_MEMORY=33554432','-sEXPORTED_FUNCTIONS='+json.dumps(exports),' -sEXPORTED_RUNTIME_METHODS=["HEAPU8"]'.strip(),'-o','browser/engine.mjs']
p=subprocess.run(cmd,cwd=r,text=True,capture_output=True);print(p.stdout,p.stderr);p.check_returncode()
