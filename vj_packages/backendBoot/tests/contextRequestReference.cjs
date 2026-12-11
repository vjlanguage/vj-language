const express = require('express');

function probe(req, res) {
    res.set('ETag','W/"context"');
    const fresh=req.fresh, stale=req.stale;
    res.removeHeader('ETag');
    const query = Object.entries(req.query).flatMap(([name, value]) =>
        Array.isArray(value) ? value.map(part => [name, part]) : [[name, value]]);
    res.json({
        fresh, stale,
        poweredBy:res.get('X-Powered-By')??null,
        route: req.route ? {
            path:req.route.path,
            methods:Object.keys(req.route.methods).map(method=>method==='_all'?'*':method.toUpperCase()),
            stackMethods:req.route.stack.map(layer=>layer.method ? layer.method.toUpperCase() : '*')
        } : null,
        parameterRoute: res.locals.parameterRoute ?? null,
        owner: req.app.get('owner'),
        path: req.path,
        url: req.url,
        baseUrl: req.baseUrl,
        originalUrl: req.originalUrl,
        method: req.method,
        httpVersion: req.httpVersion,
        httpVersionMajor: req.httpVersionMajor,
        httpVersionMinor: req.httpVersionMinor,
        parameter: req.params.id ?? null,
        body: req.body ?? null,
        query: req.app.get('query parser') === 'extended' ? Object.entries(require('node:querystring').parse(req.originalUrl.split('?')[1] || '')).flatMap(([name,value])=>Array.isArray(value)?value.map(part=>[name,part]):[[name,value]]) : query,
        queryObject:req.query,
        host: req.host ?? null,
        hostname: req.hostname ?? null,
        protocol: req.protocol,
        secure: req.secure,
        ip: req.ip,
        ips: req.ips,
        subdomains: req.subdomains,
        xhr: req.xhr,
        isSingle: req.is('json') ?? null,
        accept: req.accepts(['html', 'json']) || null,
        acceptMultiple: req.accepts('html', 'json', 'text/plain') || null,
        acceptSingle: req.accepts('html') || null,
        acceptedTypes: req.accepts(),
        acceptCharsetMultiple: req.acceptsCharsets('utf-8', 'iso-8859-1') || null,
        acceptCharsetSingle: req.acceptsCharsets('utf-8') || null,
        acceptedCharsets: req.acceptsCharsets(),
        acceptEncodingMultiple: req.acceptsEncodings('gzip', 'br') || null,
        acceptEncodingSingle: req.acceptsEncodings('gzip') || null,
        acceptedEncodings: req.acceptsEncodings(),
        acceptLanguageMultiple: req.acceptsLanguages('en', 'fr') || null,
        acceptLanguageSingle: req.acceptsLanguages('en') || null,
        acceptedLanguages: req.acceptsLanguages(),
        rangeDefault: (() => {
            const ranges = req.range(100);
            return Array.isArray(ranges) ? [ranges.type, ranges.map(({start, end}) => [start, end])] : (ranges ?? null);
        })(),
        header: req.get('X-Probe') ?? null,
        rawHeaders: req.rawHeaders,
        headersDistinct: req.headersDistinct,
        trailers: req.trailers,
        trailersDistinct: req.trailersDistinct,
        rawTrailers: req.rawTrailers
    });
}

const app = express().disable('x-powered-by').set('owner', 'root');
app.use((req, res, next) => {
    if (req.headers['transfer-encoding'] === 'chunked') {
        req.resume();
        req.on('end', next);
    } else {
        next();
    }
});
app.get('/', probe);
app.get('/invalid-accept', (req, res) => res.send(req.accepts('html', 1) || 'unexpected'));
app.get('/invalid-accept-json-string', (req, res) =>
    res.send(req.accepts('html', { tag: 'String', payload: 'html' }) || 'unexpected'));
const trustTrue = express().set('owner', 'trustTrue').enable('trust proxy').set('subdomain offset', 1).disable('query parser');
const inherited = express().set('owner', 'inherited');
const disabled = express().set('owner', 'disabled').disable('trust proxy').disable('query parser');
trustTrue.get('/', probe);
inherited.get('/', probe);
disabled.get('/', probe);
trustTrue.use('/inherited', inherited).use('/disabled', disabled);
app.use('/all', trustTrue);
const extended=express().set('owner','extended').set('query parser','extended');extended.get('/',probe);app.use('/extended',extended);
const skipped=express().set('owner','skipped');skipped.route('/:id').get((req,res,next)=>next('route')).get((req,res)=>res.sendStatus(598));skipped.use(probe);app.use('/route-meta',skipped);
const hops = express().set('owner', 'hops').set('trust proxy', 2).set('subdomain offset', -1);
hops.get('/', probe);
app.use('/hops', hops);
const named = express().set('owner', 'named')
    .set('trust proxy', 'loopback, linklocal, uniquelocal, 192.0.2.0/25, 2001:db8:abcd::/48, 198.51.100.0/255.255.255.0, 2001:db8:ee::1');
named.get('/', probe);
app.use('/named', named);
const custom = express().set('owner', 'custom')
    .set('trust proxy', (address, hop) => hop === 0 || address === '198.51.100.8')
    .set('query parser', raw => ({ raw }));
custom.param('id',(req,res,next)=>{res.locals.parameterRoute={path:req.route.path,methods:Object.keys(req.route.methods).map(method=>method.toUpperCase()),stackMethods:req.route.stack.map(layer=>layer.method?layer.method.toUpperCase():'*')};next()});
custom.use(express.json()).post('/:id', probe);
const customChild = express().set('owner', 'customChild');
customChild.get('/', probe);
custom.use('/child', customChild);
app.use('/custom', custom);
app.listen(Number(process.env.BOOT_REQUEST_PORT), '127.0.0.1');
