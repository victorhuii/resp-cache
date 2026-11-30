import assert from 'node:assert/strict';
import fs from 'node:fs';
import {spawn} from 'node:child_process';
const {chromium}=await import(process.env.PLAYWRIGHT_MODULE||'playwright');
const root=new URL('../',import.meta.url),config=JSON.parse(fs.readFileSync(new URL('browser/config.json',root)));
const base=process.env.BASE_URL||'http://127.0.0.1:8174/';let server;
if(!process.env.BASE_URL){server=spawn('python3',['-m','http.server','8174','--bind','127.0.0.1','--directory',new URL('site',root).pathname],{stdio:'ignore'});for(let i=0;i<50;i++){try{await fetch(base);break;}catch{await new Promise(r=>setTimeout(r,100));}}}
let browser;
try{
 browser=await chromium.launch({headless:true,...(process.env.CHROME_PATH?{executablePath:process.env.CHROME_PATH}:{} )});
 const page=await browser.newPage({viewport:{width:1280,height:960}}),errors=[];
 page.on('pageerror',e=>errors.push(e.message));
 await page.goto(base);await page.waitForFunction(()=>document.querySelector('#status').textContent==='Ready.');
 async function submit(input,ok=true){if(input!==undefined)await page.locator('#input').fill(input);await page.locator('#run').click();await page.waitForFunction(()=>!document.querySelector('#run').disabled);const status=await page.locator('#status').textContent();if(ok)assert.equal(status,'Complete.');else assert.notEqual(status,'Complete.');return page.locator('#output').textContent();}
 if(config.repo==='tcp-http-server'){
  const output=await submit();assert.match(output,/200 OK/);assert.match(output,/Independently decoded by browser gzip/);
  await page.locator('#fragment').selectOption('1');assert.equal(await submit(),output);
  assert.match(await submit('POST /echo HTTP/1.1\nHost: local\nContent-Length: 5\nConnection: close\n\nhello'),/hello$/);
  await submit('GET / HTTP/1.1\nHost: local\nContent-Length: 0\nContent-Length: 0\n\n');assert.match(await page.locator('#output').textContent(),/400/);
  await submit(config.example);
 }else if(config.repo==='resp-cache'){
  assert.match(await submit(),/OK/);assert.match(await submit('["GET","greeting"]'),/hello/);
  await submit('["SET","soon","gone","PX","35"]');await page.waitForTimeout(90);assert.match(await submit('["GET","soon"]'),/\$-1/);
  await submit('not json',false);assert.ok(await page.locator('#status').evaluate(e=>e.classList.contains('error')));
  await page.locator('#reset').click();await page.waitForFunction(()=>document.querySelector('#status').textContent==='Ready.');assert.match(await submit('["DBSIZE"]'),/:0/);
  await submit(config.example);await submit('["GET","greeting"]');
 }else{
  const output=await submit();assert.match(output,/Stage 2/);assert.match(output,/fd 1 write "output.txt"/);
  await submit('echo |',false);assert.ok(await page.locator('#status').evaluate(e=>e.classList.contains('error')));
  assert.match(await submit('echo ""'),/\["echo",""\]/);await submit(config.example);
 }
 assert.deepEqual(errors,[]);
 const assets=new URL('docs/assets/',root);fs.mkdirSync(assets,{recursive:true});
 await page.screenshot({path:new URL('browser-demo.png',assets).pathname,fullPage:true});
 await page.setViewportSize({width:390,height:844});assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await page.screenshot({path:new URL('browser-mobile.png',assets).pathname,fullPage:false});
 console.log(config.repo+': real Chromium UI checks passed; desktop/mobile screenshots captured.');
}finally{await browser?.close();server?.kill();}
