import assert from 'node:assert/strict';
import fs from 'node:fs';
import {gunzipSync} from 'node:zlib';
import createModule from '../browser/engine.mjs';
const m=await createModule({wasmBinary:fs.readFileSync(new URL('../browser/engine.wasm',import.meta.url)),print:()=>{},printErr:()=>{}});
const kind=JSON.parse(fs.readFileSync(new URL('../browser/config.json',import.meta.url))).repo;
let checks=0;
function check(f){f();checks++;}
function run(s,fragment=0){const bytes=typeof s==='string'?new TextEncoder().encode(s):s;const p=m._malloc(bytes.length+1);m.HEAPU8.set(bytes,p);m._lab_clear_output?.();const n=m._lab_run(p,bytes.length,fragment);m._free(p);if(n<0)throw Error('Rejected input');return Buffer.from(m.HEAPU8.slice(m._lab_output(),m._lab_output()+n));}
function wire(...args){return '*'+args.length+'\r\n'+args.map(a=>'$'+Buffer.byteLength(a)+'\r\n'+a+'\r\n').join('');}
if(kind==='tcp-http-server'){
 const request='GET / HTTP/1.1\r\nHost: localhost\r\nAccept-Encoding: gzip\r\nConnection: close\r\n\r\n';
 const whole=run(request),small=run(request,1);check(()=>assert.deepEqual(whole,small));
 const end=whole.indexOf('\r\n\r\n')+4;check(()=>assert.match(whole.subarray(0,end).toString(),/Content-Encoding: gzip/));
 const decoded=gunzipSync(whole.subarray(end));check(()=>assert.ok(decoded.length>0));
 const body='repeated '.repeat(300),echo=run('POST /echo HTTP/1.1\r\nHost: x\r\nContent-Length: '+Buffer.byteLength(body)+'\r\nAccept-Encoding: gzip\r\nConnection: close\r\n\r\n'+body,7),offset=echo.indexOf('\r\n\r\n')+4;
 check(()=>assert.equal(gunzipSync(echo.subarray(offset)).toString(),body));
 check(()=>assert.ok(echo.length<body.length));
 const pipeline=run('GET / HTTP/1.1\r\nHost: x\r\n\r\nGET / HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n',1).toString();check(()=>assert.equal((pipeline.match(/HTTP\/1.1 200/g)||[]).length,2));
 check(()=>assert.match(run('GET / HTTP/1.1\r\nHost: x\r\nContent-Length: 0\r\nContent-Length: 0\r\n\r\n').toString(),/400/));
}else if(kind==='resp-cache'){
 m._lab_reset();check(()=>assert.equal(run(wire('PING')).toString(),'+PONG\r\n'));
 const binary='a\u0000bé';check(()=>assert.equal(run(wire('SET','key',binary)).toString(),'+OK\r\n'));
 check(()=>assert.equal(run(wire('GET','key')).toString(),'$'+Buffer.byteLength(binary)+'\r\n'+binary+'\r\n'));
 const partial=wire('ECHO','fragmented');check(()=>assert.equal(run(partial.slice(0,5)).length,0));check(()=>assert.equal(m._lab_pending(),5));
 check(()=>assert.equal(run(partial.slice(5)).toString(),'$10\r\nfragmented\r\n'));
 run(wire('SET','soon','gone','PX','35'));await new Promise(r=>setTimeout(r,75));m._lab_tick();check(()=>assert.equal(run(wire('GET','soon')).toString(),'$-1\r\n'));
 check(()=>assert.equal(run(wire('DEL','key')+wire('EXISTS','key')).toString(),':1\r\n:0\r\n'));
 m._lab_reset();check(()=>assert.equal(run(wire('DBSIZE')).toString(),':0\r\n'));
}else{
 const ast=JSON.parse(run('printf "hello world" | tr a-z A-Z > out.txt 2>> error.log'));
 check(()=>assert.deepEqual(ast.commands.map(c=>c.argv),[['printf','hello world'],['tr','a-z','A-Z']]));
 check(()=>assert.deepEqual(ast.commands[1].redirections,[{fd:1,mode:'write',path:'out.txt'},{fd:2,mode:'append',path:'error.log'}]));
 check(()=>assert.deepEqual(JSON.parse(run('echo "" \'a b\'')).commands[0].argv,['echo','','a b']));
 check(()=>assert.throws(()=>run('echo |')));check(()=>assert.throws(()=>run('echo hi &')));check(()=>assert.throws(()=>run('echo "unfinished')));
 check(()=>assert.deepEqual(JSON.parse(run('cat < input.txt > output.txt')).commands[0].redirections,[{fd:0,mode:'read',path:'input.txt'},{fd:1,mode:'write',path:'output.txt'}]));
}
console.log(`${kind}: ${checks} WebAssembly behavior checks passed (actual C core; Node runtime).`);
