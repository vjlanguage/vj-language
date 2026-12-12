const app=require(process.argv[2])()
const server=app.listen(0,'127.0.0.1',()=>console.log('READY',server.address().port))
app.get('/probe',(req,res)=>{console.log('OBS handler');res.send('ok')})
server.on('connection',s=>{
 s.on('data',chunk=>{
   if (chunk.toString() === 'GET /partial') s.setTimeout(0)
   console.log('OBS data',','+chunk.join(','))
 })
 s.on('error',error=>console.log('OBS error',error.code,s.destroyed))
 console.log('OBS connected')
 s.on('end',()=>console.log('OBS end',s.bytesRead,s.bytesWritten,s.timeout))
 s.on('close',error=>{console.log('OBS close',error,s.bytesRead,s.bytesWritten,s.timeout);server.close()})
})
