"""Compare parser outcomes through real TCP against the pinned Express oracle."""
import argparse
import base64
import gzip
import http.client
import json
import os
from pathlib import Path
import signal
import socket
import subprocess
import tempfile
import time
import zlib


def stable_headers(headers):
    if not headers:
        return []
    if isinstance(headers[0], str):
        if len(headers) % 2:
            raise AssertionError(f'odd raw header field count: {headers!r}')
        pairs = zip(headers[::2], headers[1::2])
    else:
        pairs = headers
    return [(name, '<dynamic-date>' if name.lower() == 'date' else value)
            for name, value in pairs]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('runtime', type=Path, nargs='?')
    parser.add_argument('--reference-only', action='store_true')
    parser.add_argument('--reference', type=Path, required=True)
    parser.add_argument('--evidence', type=Path, required=True)
    parser.add_argument('--program', action='store_true')
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=True)
    cases = []
    def case(name, path, body, content_type='application/json', **headers):
        data = body.encode() if isinstance(body, str) else body
        cases.append(dict(name=name, path=path, body=base64.b64encode(data).decode(), headers={'content-type':content_type, **headers}))
    case('json-object', '/json', '{"hello":"世界"}')
    case('json-duplicate-object-names', '/json-shape',
         '{"z":1,"10":10,"z":2,"2":{"same":1,"same":2},"01":1,"4294967295":5,"4294967294":4,"0":0}')
    case('json-reviver-property-traversal', '/trace-reviver',
         '{"z":{"first":0},"20":20,"z":{"last":1},"3":3,"items":[{"b":1,"2":2,"1":1}]}')
    case('json-array', '/json', '[1,true,null]')
    case('json-empty', '/json', '')
    case('json-whitespace', '/json', '  ')
    case('json-invalid', '/json', '{')
    case('json-scalar-rejected', '/json', '42')
    case('json-null-rejected', '/json', 'null')
    case('json-scalar-loose', '/loose', '42')
    case('json-null-loose', '/loose', 'null')
    case('wrong-content-type', '/json', '{}', 'text/plain')
    case('json-charset', '/json', '{}', 'application/json; charset="UTF-8"')
    case('unsupported-charset', '/json', '{}', 'application/json; charset=iso-8859-1')
    case('byte-limit-ascii', '/small', '{"a":123}')
    case('byte-limit-unicode', '/small', '{"a":"中"}')
    case('text', '/text', 'hello 世界', 'text/plain')
    case('raw-binary', '/raw', bytes([0,255,128,10]), 'application/octet-stream')
    case('form-duplicates', '/form', 'x=1&x=2&empty=&space=a+b', 'application/x-www-form-urlencoded')
    case('form-unicode', '/form', 'name=%E4%B8%AD&x=%2B', 'application/x-www-form-urlencoded')
    case('form-flat-brackets', '/form', 'x[a]=b&x[]=c', 'application/x-www-form-urlencoded')
    case('form-parameter-limit', '/limited-form', 'a=1&b=2&c=3', 'application/x-www-form-urlencoded')
    case('verification-error', '/verified', '{}')
    case('second-request-isolated', '/json', '{"second":true}')
    form_type = 'application/x-www-form-urlencoded'
    binary_type = 'application/octet-stream'
    encoded_json = b'{"compressed":true}'
    case('gzip-json', '/json', gzip.compress(encoded_json, mtime=0), **{'content-encoding':'gzip'})
    case('deflate-json', '/json', zlib.compress(encoded_json), **{'content-encoding':'deflate'})
    brotli = subprocess.check_output([
        'node', '-e', "process.stdout.write(require('node:zlib').brotliCompressSync(Buffer.from(process.argv[1])))",
        encoded_json.decode()
    ])
    case('brotli-json', '/json', brotli, **{'content-encoding':'br'})
    zstd = subprocess.check_output([
        'node', '-e', "process.stdout.write(require('node:zlib').zstdCompressSync(Buffer.from(process.argv[1])))",
        encoded_json.decode()
    ])
    case('zstd-json', '/json', zstd, **{'content-encoding':'zstd'})
    large_json = json.dumps({
        'records': [
            {
                'id': index,
                'kind': f'kind-{index % 31:02}',
                'value': (index * 2654435761) % 1000003,
                'enabled': index % 3 == 0,
            }
            for index in range(1024)
        ]
    }, separators=(',', ':'))
    large_zstd = subprocess.check_output([
        'node', '-e', "process.stdout.write(require('node:zlib').zstdCompressSync(Buffer.from(process.argv[1])))",
        large_json
    ])
    case('zstd-large-json', '/json', large_zstd, **{'content-encoding':'zstd'})
    case('zstd-malformed', '/json', b'not a zstandard frame', **{'content-encoding':'zstd'})
    case('zstd-truncated', '/json', zstd[:-2], **{'content-encoding':'zstd'})
    case('zstd-after-inflate-limit', '/small', zstd, **{'content-encoding':'zstd'})
    exact_limit_zstd = subprocess.check_output([
        'node', '-e', "process.stdout.write(require('node:zlib').zstdCompressSync(Buffer.from(process.argv[1])))",
        '{"x":12}'
    ])
    case('zstd-exact-inflated-limit', '/small', exact_limit_zstd, **{'content-encoding':'zstd'})
    case('gzip-malformed', '/json', b'not compressed', **{'content-encoding':'gzip'})
    case('gzip-truncated', '/json', gzip.compress(encoded_json, mtime=0)[:-2], **{'content-encoding':'gzip'})
    case('gzip-after-inflate-limit', '/small', gzip.compress(encoded_json, mtime=0), **{'content-encoding':'gzip'})
    case('gzip-exact-inflated-limit', '/small', gzip.compress(b'{"x":12}', mtime=0), **{'content-encoding':'gzip'})
    case('gzip-raw', '/raw', gzip.compress(bytes([0, 255, 128]), mtime=0), binary_type, **{'content-encoding':'gzip'})
    case('gzip-disabled', '/no-inflate', gzip.compress(b'raw', mtime=0), binary_type, **{'content-encoding':'gzip'})
    case('identity-with-inflate-disabled', '/no-inflate', b'raw', binary_type, **{'content-encoding':'identity'})
    case('empty-encoding-is-identity', '/json', encoded_json, **{'content-encoding':''})
    case('unsupported-encoding', '/json', encoded_json, **{'content-encoding':'compress'})
    case('stacked-encodings', '/json', encoded_json, **{'content-encoding':'gzip, br'})
    case('verify-inflated-bytes', '/verify-bytes', gzip.compress(encoded_json, mtime=0), **{'content-encoding':'gzip'})
    case('verify-custom-status', '/verify-status', b'raw', binary_type)
    case('verify-before-json', '/verify-bytes', gzip.compress(b'[]', mtime=0), **{'content-encoding':'gzip'})
    case('json-utf8-bom', '/json', b'\xef\xbb\xbf{}')
    case('json-utf8-alias-rejected', '/json', '{}', 'application/json; charset=utf8')
    case('json-first-charset-wins', '/json', '{}', 'application/json; charset=utf-8; charset=latin1')
    case('json-quoted-parameter', '/json', '{}', 'application/json; note="ignored; charset=latin1"; charset=utf-8')
    case('json-utf16le', '/json', '{"x":"世界"}'.encode('utf-16-le'), 'application/json; charset=utf-16le')
    case('json-utf16be-bom', '/json', b'\xfe\xff' + '{"x":"世界"}'.encode('utf-16-be'), 'application/json; charset=utf-16be')
    case('text-malformed-utf8', '/text', b'hello \xf0\x9f!', 'text/plain')
    case('text-default-latin1', '/latin-text', b'caf\xe9', 'text/plain')
    case('text-charset-override', '/latin-text', '世界', 'text/plain; charset=UTF-8')
    case('text-windows1252', '/text', b'\x80', 'text/plain; charset=windows-1252')
    case('text-iso88592-alias', '/text', b'\xa1', 'text/plain; charset=iso88592')
    case('text-windows1251-alias', '/text', b'\xc0', 'text/plain; charset=windows1251')
    case('text-base64-charset', '/text', b'\x00\x80\xff', 'text/plain; charset=base64')
    case('text-hex-charset', '/text', b'\x00\x80\xff', 'text/plain; charset=hex')
    case('text-cesu8', '/text', b'\xed\xa0\xbd\xed\xb8\x80', 'text/plain; charset=cesu8')
    case('encoding-cesu8-surrogate-state', '/encoding-surrogate-state', b'\xed\xa0\x80', 'application/octet-stream')
    case('text-cesu8-surrogate-state', '/text-surrogate-state', b'\xed\xa0\x80', 'text/plain; charset=cesu8')
    case('text-cesu8-high-surrogate', '/text', b'\xed\xa0\x80', 'text/plain; charset=cesu8')
    case('text-cesu8-low-surrogate', '/text', b'\xed\xb0\x80', 'text/plain; charset=cesu8')
    case('text-cesu8-truncated', '/text', b'\xe2\x82', 'text/plain; charset=cesu8')
    case('text-utf7', '/text', b'+AOk-', 'text/plain; charset=utf7')
    case('text-utf7-high-surrogate', '/text', b'+2AA-', 'text/plain; charset=utf7')
    case('text-utf7-odd-byte', '/text', b'+AA-', 'text/plain; charset=utf7')
    case('text-utf7imap', '/text', b'&AOk-', 'text/plain; charset=utf7imap')
    case('text-utf7imap-high-surrogate', '/text', b'&2AA-', 'text/plain; charset=utf7imap')
    case('text-utf7imap-odd-byte', '/text', b'&AA-', 'text/plain; charset=utf7imap')
    case('text-utf16le-high-surrogate', '/text', b'\x00\xd8', 'text/plain; charset=utf16le')
    case('text-big5-hkscs', '/text', b'\x88\x6d', 'text/plain; charset=big5')
    case('text-cp720', '/text', b'\x82', 'text/plain; charset=cp720')
    case('text-cp808', '/text', b'\x86', 'text/plain; charset=cp808')
    case('text-mik', '/text', b'\x80', 'text/plain; charset=mik')
    case('text-cp869', '/text', b'\x86', 'text/plain; charset=cp869')
    case('text-ibm869', '/text', b'\x86', 'text/plain; charset=ibm869')
    case('text-tis620', '/text', b'\xa1', 'text/plain; charset=tis620')
    case('text-tcvn5712', '/text', b'\x80', 'text/plain; charset=tcvn5712')
    case('text-msansi', '/text', b'\x80', 'text/plain; charset=msansi')
    case('text-1252', '/text', b'\x80', 'text/plain; charset=1252')
    case('text-gbk', '/text', '中文'.encode('gbk'), 'text/plain; charset=gbk')
    case('text-shift-jis', '/text', '日本語'.encode('shift_jis'), 'text/plain; charset=shift_jis')
    case('text-shiftjis-alias', '/text', b'\x93\xfa', 'text/plain; charset=shiftjis')
    case('text-windows932-alias', '/text', b'\x93\xfa', 'text/plain; charset=windows932')
    case('text-windows1251', '/text', 'Привет'.encode('cp1251'), 'text/plain; charset=windows-1251')
    case('text-invalid-gbk', '/text', b'\x81', 'text/plain; charset=gbk')
    case('text-invalid-charset', '/text', b'raw', 'text/plain; charset=unrecognized')
    case('raw-ignores-charset', '/raw', b'raw', binary_type + '; charset=unrecognized')
    case('form-extended-nested', '/extended', 'user[name]=Lin&user[roles][]=a&user[roles][]=b&users[2][id]=z&users[0][id]=x', form_type)
    case('form-extended-objects', '/extended', 'a[][x]=1&a[][y]=2&b[2]=3&b[0]=1&b[1]=2', form_type)
    case('form-extended-index-cap', '/extended', 'x[100]=c&x[101]=d', form_type)
    case('form-extended-mixed-keys', '/extended', 'x[1]=a&x[key]=b&x[0]=c', form_type)
    case('form-extended-collision', '/extended', 'x=first&x[a]=second&y[a]=first&y=second', form_type)
    case('form-depth-rejected', '/shallow', 'a[b][c]=1', form_type)
    case('form-depth-within-limit', '/shallow', 'a[b]=1', form_type)
    case('form-default-depth', '/extended', 'a' + '[x]' * 33 + '=1', form_type)
    case('form-empty-segments-count', '/limited-form', 'a=1&&', form_type)
    case('form-prototype-names', '/extended', '__proto__[bad]=x&constructor=y&toString=z&x[__proto__]=b', form_type)
    case('form-latin1', '/form', 'name=caf%E9', form_type + '; charset=iso-8859-1')
    case('form-latin1-default-entities', '/latin-form', 'name=caf%E9&symbol=%26%23128222%3B', form_type)
    case('form-latin1-sentinel', '/latin-form', 'utf8=%26%2310003%3B&name=caf%E9', form_type + '; charset=utf-8')
    case('form-utf8-sentinel', '/latin-form', 'utf8=%E2%9C%93&name=%E4%B8%AD', form_type)
    case('form-unsupported-charset', '/form', 'x=y', form_type + '; charset=windows-1252')
    case('form-malformed-escape', '/form', 'x=%E2%ZZ+z&y=%E2%9C%93', form_type)
    case('type-list-vendor', '/custom', '{}', 'application/vnd.test+json')
    case('type-list-wildcard', '/custom', '{}', 'text/x-example')
    case('type-list-miss', '/custom', '{}')
    case('type-predicate-accepts', '/predicate', '{}', 'application/octet-stream', **{'x-parse':'yes'})
    case('type-predicate-rejects', '/predicate', '{}')
    case('json-reviver', '/revived', '{"nested":{"value":1,"remove":true},"items":[0,1,2]}')
    case('json-reviver-empty', '/revived', '')
    case('json-reviver-throws', '/revived', '{"fail":true}')
    case('json-reviver-deleted-root-with-second-parser', '/removed', '{}')
    inputs=args.evidence/'inputs.json';inputs.write_text(json.dumps(cases,indent=2)+'\n')
    oracle=args.evidence/'express.json'
    subprocess.run(['node',str(Path(__file__).with_name('bodyReference.cjs')),str(args.reference.resolve()),str(inputs.resolve()),str(oracle.resolve())],check=True)
    if args.reference_only:
        print(f'PASS {len(cases)} Express oracle TCP cases')
        return
    if args.runtime is None:
        parser.error('runtime is required without --reference-only')
    expected=json.loads(oracle.read_text())['cases']
    entry=Path(__file__).with_name('bodyService.vj').resolve()
    runtime=str(args.runtime.resolve())
    with tempfile.TemporaryDirectory(prefix='backend-body-') as directory:
        if args.program:
            output=args.evidence.resolve()/'bodyService.vjp'
            subprocess.run([runtime,'build',str(entry),'--no-env','-o',str(output)],check=True)
            entry=output
        with socket.socket() as lease:
            lease.bind(('127.0.0.1',0));port=lease.getsockname()[1]
        results=[]
        with (args.evidence/'server.log').open('w') as log:
            proc=subprocess.Popen([runtime,'run',str(entry),'--no-env'],stdout=log,stderr=log,env=dict(os.environ,VJ_ROUTE_TEST_PORT=str(port)))
            try:
                deadline=time.monotonic()+15
                while True:
                    try:
                        with socket.create_connection(('127.0.0.1',port),timeout=0.2):break
                    except OSError:
                        if proc.poll() is not None or time.monotonic()>deadline:raise AssertionError('Server startup failed; inspect server.log')
                        time.sleep(0.03)
                for item,want in zip(cases,expected):
                    conn=http.client.HTTPConnection('127.0.0.1',port,timeout=10)
                    try:
                        conn.request('POST',item['path'],base64.b64decode(item['body']),item['headers'])
                        reply=conn.getresponse();wire_body=reply.read()
                        got=dict(name=item['name'],status=reply.status,rawHeaders=list(reply.headers.raw_items()),
                                 bodyBytes=base64.b64encode(wire_body).decode(),body=json.loads(wire_body))
                        results.append(got)
                    finally:conn.close()
                proc.send_signal(signal.SIGTERM);assert proc.wait(timeout=5)==0
            finally:
                if proc.poll() is None:proc.kill();proc.wait()
                (args.evidence/'results.json').write_text(json.dumps(results,indent=2)+'\n')
    header_differences=[dict(name=want['name'],express=want['rawHeaders'],vj=got['rawHeaders'])
                        for got,want in zip(results,expected)
                        if stable_headers(got['rawHeaders']) != stable_headers(want['rawHeaders'])]
    body_differences=[dict(name=want['name'],express=dict(status=want['status'],bodyBytes=want['bodyBytes'],body=want['body']),
                           vj=dict(status=got['status'],bodyBytes=got['bodyBytes'],body=got['body']))
                      for got,want in zip(results,expected)
                      if (got['status'],got['bodyBytes'],got['body']) !=
                         (want['status'],want['bodyBytes'],want['body'])]
    (args.evidence/'raw-header-differences.json').write_text(json.dumps(header_differences,indent=2)+'\n')
    (args.evidence/'body-byte-differences.json').write_text(json.dumps(body_differences,indent=2)+'\n')
    assert not body_differences, body_differences[:3]
    assert not header_differences, header_differences[:3]
    print(f'PASS {len(results)} parser TCP cases with exact body bytes and raw headers; program={args.program}')

if __name__=='__main__':main()
