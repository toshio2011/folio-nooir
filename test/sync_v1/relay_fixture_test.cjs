const assert = require('node:assert/strict');
const {execFileSync, spawn} = require('node:child_process');
const {createInterface} = require('node:readline');
const {generateKeyPairSync, sign} = require('node:crypto');
const fs = require('node:fs');
const https = require('node:https');
const os = require('node:os');
const path = require('node:path');
const {relayFixture, canonical, hash, media} = require('./relay_fixture.cjs');

async function main() {
  const scratch = fs.mkdtempSync(path.join(os.tmpdir(), 'nooir-v1-relay-'));
  let server;
  try {
    const keyFile = path.join(scratch, 'key.pem'), certFile = path.join(scratch, 'cert.pem');
    execFileSync('openssl', ['req', '-x509', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:P-256',
      '-nodes', '-days', '1', '-subj', '/CN=127.0.0.1', '-addext', 'subjectAltName=IP:127.0.0.1,DNS:localhost',
      '-keyout', keyFile, '-out', certFile], {stdio: 'ignore'});
    const ca = fs.readFileSync(certFile);
    const {privateKey, publicKey} = generateKeyPairSync('ec', {namedCurve: 'prime256v1'});
    server = https.createServer({key: fs.readFileSync(keyFile), cert: ca});
    await new Promise((resolve, reject) => server.listen(0, '127.0.0.1', resolve).once('error', reject));
    const origin = 'https://127.0.0.1:' + server.address().port;
    const device = {deviceId: 'dev-x4', family: 'folio-nooir', boardRevision: 'dev', model: 'x4',
      buildId: 'fixture', firmwareVersion: '1.6.8-dev'};
    let now = Date.now();
    const file = Buffer.from('fixture-book');
    const files = new Map([['book-test', file]]);
    server.on('request', relayFixture({origin, device, publicKey, files, uploadIds: new Set(["upload-one"]), now: () => now}));
    const send = (route, body, authorization, contentType = 'application/json', method, digest) => new Promise((resolve, reject) => {
      const headers = body === undefined ? {} : {'Content-Type': contentType, 'Content-Length': Buffer.byteLength(body)};
      if (authorization) headers.authorization = authorization;
      if (digest) headers["X-Nooir-Sha256"] = digest;
      const req = https.request(origin + route, {ca, headers, method: method ?? (body === undefined ? 'GET' : 'POST')}, res => {
        const chunks = [];
        res.on('data', chunk => chunks.push(chunk));
        res.on('end', () => {
          const bytes = Buffer.concat(chunks);
          resolve({status: res.statusCode, headers: res.headers,
            data: res.headers['content-type'] === 'application/octet-stream' ? bytes : JSON.parse(bytes)});
        });
        res.on('error', reject);
      });
      req.on('error', reject);
      req.end(body);
    });
    const challengeRoute = '/api/v1/pair/challenges', pairRoute = '/api/v1/pair/sessions';
    const changeRoute = '/api/v1/sync/changes';
    const {data: challenge} = await send(challengeRoute, '{}');
    const keyId = hash(publicKey.export({type: 'spki', format: 'der'}));
    const message = canonical({challengeId: challenge.challengeId, identity: device, keyId, nonce: challenge.nonce,
      origin, schema: 'nooir-pairing-proof/1'});
    const pairing = JSON.stringify({challengeId: challenge.challengeId, deviceId: device.deviceId, identity: device,
      keyId, origin, signature: sign('sha256', Buffer.from(message), privateKey).toString('base64url')});
    const session = await send(pairRoute, pairing);
    assert.equal(session.status, 201);
    assert.equal((await send(pairRoute, pairing)).status, 401);
    const auth = session.headers.authorization;
    const change = (operation, entity, mutation, revision, payload) => ({
      operationId: operation.toString(16).padStart(32, '0'), entity, mutation, entityId: 'book:one',
      baseRevision: revision, payloadSha256: hash(canonical(payload)), payload,
    });
    const batch = {schema: 'nooir.sync.changes.v1', sinceCursor: '0', deviceId: device.deviceId,
      requestId: '1'.repeat(32), changes: [
        change(1, 'progress', 'upsert', '0', {page: 42}), change(2, 'annotation', 'upsert', '0', {text: 'local'}),
        change(3, 'folder', 'tombstone', '0', {folderId: 'finished'}), change(4, 'reading_session', 'append', '0', {seconds: 30})
      ]};
    const bytes = JSON.stringify(batch);
    assert.equal((await send(changeRoute, bytes, undefined, media)).status, 401);
    const reply = await send(changeRoute, bytes, auth, media);
    assert.equal(reply.status, 200);
    assert.equal(reply.data.requestSha256, hash(bytes));
    assert.deepEqual(reply.data.results.map(row => row.status), ['applied', 'applied', 'applied', 'applied']);
    assert.deepEqual((await send(changeRoute, bytes, auth, media)).data, reply.data);
    assert.equal((await send(changeRoute, bytes + '\n', auth, media)).status, 409);
    const next = {...batch, requestId: '2'.repeat(32), sinceCursor: '4',
      changes: [change(5, 'progress', 'upsert', '0', {page: 3}), batch.changes[1]]};
    const mixed = await send(changeRoute, JSON.stringify(next), auth, media);
    assert.deepEqual(mixed.data.results.map(row => row.status), ['conflict', 'replayed']);
    assert.equal(mixed.data.results[0].current.payload.page, 42);
    const snapshot = await send('/api/v1/sync/snapshot?cursor=2&limit=1', undefined, auth);
    assert.equal(snapshot.data.cursor, '3');
    assert.equal(snapshot.data.hasMore, true);
    assert.equal(snapshot.data.changes[0].mutation, 'tombstone');
    assert.equal((await send('/api/v1/files?id=book-test')).status, 401);
    const download = await send('/api/v1/files?id=book-test', undefined, auth);
    assert.equal(download.status, 200);
    assert.equal(hash(download.data), hash(file));
    const uploaded = Buffer.from('upload-book');
    const receipt = await send('/api/v1/files?id=upload-one', uploaded, auth, 'application/octet-stream', 'PUT', hash(uploaded));
    assert.equal(receipt.status, 200);
    assert.equal(receipt.data.sha256, hash(uploaded));
    const readback = await send('/api/v1/files?id=upload-one', undefined, auth);
    assert.deepEqual(readback.data, uploaded);
    const changed = Buffer.from('other');
    assert.equal((await send('/api/v1/files?id=upload-one', changed, auth, 'application/octet-stream',
      'PUT', hash(changed))).status, 409);
    now = session.data.authorization.expiresAt;
    assert.equal((await send(changeRoute, bytes, auth, media)).status, 401);
    if (process.argv[2]) {
      // Reset the fixture state. Route to the ephemeral socket with a stable
      // localhost Host header, and let TLS verify the DNS SAN for that name.
      const bridgeOrigin = 'https://localhost';
      server.removeAllListeners('request');
      server.on('request', relayFixture({origin: bridgeOrigin, device, publicKey, now: () => now}));
      const child = spawn(process.argv[2], [keyId, String(now)], {stdio: ['pipe', 'pipe', 'inherit']});
      const finished = new Promise((resolve, reject) => child.once('exit', resolve).once('error', reject));
      const lines = createInterface({input: child.stdout});
      const relay = command => new Promise((resolve, reject) => {
        const headers = {Host: 'localhost'};
        if (command.body !== undefined) {
          headers['Content-Type'] = command.contentType ?? 'application/json';
          headers['Content-Length'] = Buffer.byteLength(command.body);
        }
        if (command.authorization) headers.Authorization = command.authorization;
        const req = https.request({hostname: '127.0.0.1', port: server.address().port, servername: 'localhost',
          path: command.path, ca, headers, method: command.body === undefined ? 'GET' : 'POST'}, res => {
          const chunks = [];
          res.on('data', data => chunks.push(data));
          res.on('end', () => resolve({status: res.statusCode, authorization: res.headers.authorization ?? '',
            body: Buffer.concat(chunks).toString('utf8')}));
        });
        req.on('error', reject);
        req.end(command.body);
      });
      try {
        for await (const line of lines) {
          const command = JSON.parse(line);
          const answer = command.type === 'sign'
            ? {signature: sign('sha256', Buffer.from(command.proof), privateKey).toString('base64url')}
            : await relay(command);
          child.stdin.write(JSON.stringify(answer) + '\n');
        }
        assert.equal(await finished, 0, 'C++ device client must pair, publish and apply through the relay');
      } finally {
        child.stdin.end();
        if (child.exitCode === null) child.kill();
      }
    }
    console.log('Verified HTTPS pairing, replay, conflicts, scopes and snapshot paging');
  } finally {
    if (server?.listening) await new Promise(resolve => server.close(resolve));
    fs.rmSync(scratch, {recursive: true, force: true});
  }
}
main().catch(error => { console.error(error); process.exitCode = 1; });
