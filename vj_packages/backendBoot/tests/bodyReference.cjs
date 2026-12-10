const fs = require('node:fs')
const http = require('node:http')
const { createRequire } = require('node:module')
const path = require('node:path')
const load = createRequire(path.resolve(process.argv[2], 'package.json'))
const express = load('express')
const iconv = load('iconv-lite')
require('node:assert/strict').equal(load('express/package.json').version, '5.3.0');
const cases = JSON.parse(fs.readFileSync(process.argv[3], 'utf8'))
const app = express()
const echo = (req, res) => res.json(req.body === undefined ? 'unparsed' : Buffer.isBuffer(req.body) ? req.body.length : req.body)
app.use('/json-shape', express.json(), (req,res)=>res.json(JSON.stringify(req.body)))
app.use('/trace-reviver', (req,res,next)=>{
  const keys = []
  express.json({reviver(key,item){keys.push(key); return key === '' ? {value:item,keys} : item}})(req,res,next)
}, echo)
app.use('/json', express.json(), echo)
app.use('/text-surrogate-state', express.text(), (req,res) => res.json(
  req.body.charCodeAt(0) === 0xd800 ? 'preserved' : 'replacement'
))
app.use('/encoding-surrogate-state', express.raw({type:'*/*'}), (req,res) => res.json(
  iconv.decode(req.body, 'cesu8').charCodeAt(0) === 0xd800 ? 'preserved' : 'replacement'
))
app.use('/text', express.text(), echo)
app.use('/raw', express.raw(), echo)
app.use('/form', express.urlencoded({extended:false}), echo)
app.use('/small', express.json({limit:8}), echo)
app.use('/loose', express.json({strict:false}), echo)
app.use('/limited-form', express.urlencoded({extended:false,parameterLimit:2}), echo)
app.use('/verified', express.json({verify(){throw new Error('rejected')}}), echo)
app.use('/verify-bytes', express.json({verify(_req,_res,buf,encoding){if(buf[0] !== 123 || encoding !== 'utf-8') throw new Error('unexpected data')}}), echo)
app.use('/verify-status', express.raw({verify(_req,_res,_buf,encoding){
  if (encoding !== null) throw new Error('unexpected charset')
  throw Object.assign(new Error('rejected'), {status:422})
}}), echo)
app.use('/no-inflate', express.raw({inflate:false}), echo)
app.use('/extended', express.urlencoded({extended:true}), echo)
app.use('/shallow', express.urlencoded({extended:true,depth:1}), echo)
app.use('/latin-text', express.text({defaultCharset:'iso-8859-1'}), echo)
app.use('/latin-form', express.urlencoded({defaultCharset:'iso-8859-1', charsetSentinel:true, interpretNumericEntities:true}), echo)
app.use('/custom', express.json({type:['application/vnd.test+json','text/*']}), echo)
app.use('/predicate', express.json({type(req){return req.headers['x-parse'] === 'yes'}}), echo)
app.use('/revived', express.json({reviver(key,item){if(key === 'remove' || key === '1') return undefined; if(key === 'fail') throw new Error('rejected by reviver'); return key === 'value' ? 'revised' : item}}), echo)
app.use('/removed', express.json({reviver(key,item){return key === '' ? undefined : item}}), express.json(), echo)
app.use((err,req,res,next)=>res.status(err.status||500).json(err.status||500))
const server=app.listen(0,'127.0.0.1',async()=>{
 try {
  const results=[]
  for(const item of cases){
    results.push(await new Promise((resolve,reject)=>{
    const body=Buffer.from(item.body,'base64')
    const req=http.request({host:'127.0.0.1',port:server.address().port,path:item.path,method:item.method||'POST',headers:{...item.headers,'content-length':body.length}},res=>{
     const chunks=[];res.on('data',part=>chunks.push(part));res.on('end',()=>{const data=Buffer.concat(chunks);resolve({name:item.name,status:res.statusCode,rawHeaders:res.rawHeaders,bodyBytes:data.toString('base64'),body:JSON.parse(data.toString('utf8'))})})
    });req.on('error',reject);req.end(body)
   }))
  }
  fs.writeFileSync(process.argv[4],JSON.stringify({express:load('express/package.json').version,cases:results},null,2)+'\n')
 }catch(error){console.error(error);process.exitCode=1}finally{server.close()}
})
