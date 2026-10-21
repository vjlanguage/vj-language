import { spawn } from 'node:child_process';
import { request } from 'node:http';
import { setTimeout as delay } from 'node:timers/promises';
import { fileURLToPath } from 'node:url';
const serverFile=fileURLToPath(new URL('./nodeComputeCancellationServer.mjs',import.meta.url));
const start=async()=>{const child=spawn(process.execPath,[serverFile],{env:{...process.env,HTTP_COMPUTE_PORT:'0'},stdio:['ignore','pipe','pipe']});let out='',err='';child.stdout.on('data',b=>out+=b);child.stderr.on('data',b=>err+=b);const end=Date.now()+5000;while(!/LISTENING (\d+)/.test(out)){if(Date.now()>end||child.exitCode!==null)throw Error(`startup failed ${out} ${err}`);await delay(2)};return {child,port:Number(out.match(/LISTENING (\d+)/)[1])}};
const get=(port,path)=>new Promise((resolve,reject)=>{const q=request({host:'127.0.0.1',port,path},r=>{let b='';r.setEncoding('utf8');r.on('data',c=>b+=c);r.on('end',()=>resolve({status:r.statusCode,body:b?JSON.parse(b):null}))});q.on('error',reject);q.end()});
const post=(port,body)=>new Promise(resolve=>{const q=request({host:'127.0.0.1',port,method:'POST',path:'/work',headers:{'content-type':'application/json'}},r=>{let b='';r.setEncoding('utf8');r.on('data',c=>b+=c);r.on('end',()=>resolve({status:r.statusCode,body:b?JSON.parse(b):null}))});q.on('error',()=>resolve({aborted:true}));q.end(JSON.stringify(body))});
const pending=(port,body)=>{const q=request({host:'127.0.0.1',port,method:'POST',path:'/work'});q.on('error',()=>{});q.end(String(body));return q};
const stop=async child=>{if(child.exitCode!==null)return;const closed=new Promise(resolve=>child.once('close',resolve));child.kill('SIGTERM');await closed};
const main=async()=>{const result={schema:'vj-computation-cancellation-contract/v1',runtime:'node',scenarios:{}};
 let s=await start(); result.scenarios.finite={responses:{ready:await get(s.port,'/health'),finite:await post(s.port,1000),invalid:await post(s.port,-1)},terminalKinds:['completed'],terminalOrder:['ready','finite','invalid']}; await stop(s.child);
 s=await start(); const c=pending(s.port,1000000000); await delay(40); c.destroy(); await delay(40); result.scenarios.cancel={responses:{afterReset:await get(s.port,'/health')},terminalKinds:['aborted','completed'],terminalOrder:['aborted','afterReset']}; await stop(s.child);
 s=await start(); const a=pending(s.port,1000000000); await delay(40); await stop(s.child); await delay(20); a.destroy(); await delay(40); result.scenarios.drainAbort={responses:{},terminalKinds:['aborted','shutdown'],terminalOrder:['aborted','shutdown']}; await stop(s.child);
 s=await start(); const d=post(s.port,10000000); await delay(40); const closed=stop(s.child); result.scenarios.drainComplete={responses:{drained:await d},terminalKinds:['completed','shutdown'],terminalOrder:['drained','shutdown']}; await closed; return result};
try{process.stdout.write(JSON.stringify(await main())+'\n')}catch(e){process.stderr.write(String(e.stack||e)+'\n');process.exitCode=1}
