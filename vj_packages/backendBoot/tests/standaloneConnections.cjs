const express = require(process.argv[2])
const app = express()
let last
app.get('/health', (req,res) => res.send('ok'))
app.get('/slow', async (req,res) => {
  console.log('OBS active')
  await new Promise(resolve => setTimeout(resolve, 500))
  res.send('ok')
})
app.get('/idle', (req,res) => { server.closeIdleConnections(); res.send('ok') })
app.get('/all', () => server.closeAllConnections())
app.get('/stop', (req,res) => { res.send('ok'); server.close(() => console.log('OBS closed')) })
const server = app.listen(0, '127.0.0.1', () => console.log('READY', server.address().port))
server.timeout = 1800
server.keepAliveTimeout = 4000
server.keepAliveTimeoutBuffer = 200
server.headersTimeout = 8000
server.requestTimeout = 12000
console.log('OBS settings', server.timeout, server.keepAliveTimeout, server.keepAliveTimeoutBuffer, server.headersTimeout, server.requestTimeout)
server.on('connection', socket => { last = socket; console.log('OBS connection') })
server.once('request', (req,res) => {
  if (res.req !== req) throw Error('wrong response')
  console.log('OBS request', req.method, req.url)
})
server.on('timeout', socket => {
  if (socket !== last) throw Error('wrong socket')
  console.log('OBS timeout')
  socket.destroy()
})
