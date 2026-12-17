// Development fixture only. Mount on loopback with a per-run TLS certificate.
// Pairing follows Website PR #4; changes use Folio's exact v1 wire contract.
const {createHash, randomBytes, verify} = require('node:crypto');
const media = 'application/vnd.nooir.sync.v1+json';
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const equal = (value, fields) => value && !Array.isArray(value) &&
  typeof value === 'object' && Object.keys(value).sort().join() === fields;
const token = (value, re) => typeof value === 'string' && re.test(value);
const id = /^[0-9a-f]{32}$/;
const ascii = /^[A-Za-z0-9._:-]{1,64}$/;
const decimal = /^(0|[1-9][0-9]{0,19})$/;
const uint64 = value => token(value, decimal) && BigInt(value) < (1n << 64n);

function canonical(value) {
  if (value === null || typeof value === 'string' || typeof value === 'boolean') return JSON.stringify(value);
  if (typeof value === 'number' && Number.isSafeInteger(value)) return JSON.stringify(value);
  if (Array.isArray(value)) return '[' + value.map(canonical).join(',') + ']';
  if (typeof value !== 'object') throw Error('Noncanonical payload');
  return '{' + Object.keys(value).sort().map(key => JSON.stringify(key) + ':' + canonical(value[key])).join(',') + '}';
}

// JSON.parse checks grammar. Scan its tokens to reject duplicate member names
// before accepting the lossy JavaScript object representation.
function strictJson(bytes) {
  const text = new TextDecoder('utf-8', {fatal: true}).decode(bytes);
  const result = JSON.parse(text);
  const lexemes = text.match(/"(?:[^"\\]|\\.)*"|[{}\[\]:,]|[^\s{}\[\]:,"]+/gs) ?? [];
  const stack = [];
  for (let i = 0; i < lexemes.length; ++i) {
    const item = lexemes[i];
    if (item === '{') stack.push(new Set());
    else if (item === '[') stack.push(null);
    else if (item === '}' || item === ']') stack.pop();
    else if (item[0] === '"' && lexemes[i + 1] === ':') {
      const key = JSON.parse(item);
      const names = stack.at(-1);
      if (!names || names.has(key)) throw Error('Duplicate JSON member');
      names.add(key);
    }
    if (stack.length > 24) throw Error('Excessive nesting');
  }
  return result;
}

function relayFixture({origin, device, publicKey, files = new Map(), uploadIds = new Set(), now = Date.now}) {
  const url = new URL(origin);
  if (url.protocol !== 'https:' || !['localhost', '127.0.0.1'].includes(url.hostname)) {
    throw Error('The development fixture requires loopback HTTPS');
  }
  const keyId = hash(publicKey.export({type: 'spki', format: 'der'}));
  const challenges = new Map(), grants = new Map(), receipts = new Map(), operations = new Map();
  const records = new Map(), events = [];
  let cursor = 0n;
  const capability = [{name: 'sync.push', version: 1}, {name: 'sync.pull', version: 1}, {name: 'files.read', version: 1}, {name: 'files.write', version: 1}];
  const opaque = size => randomBytes(size).toString('base64url');

  return async (req, res) => {
    const send = (status, value, type = 'application/json') => {
      res.writeHead(status, {'Content-Type': type, 'Cache-Control': 'no-store'});
      res.end(JSON.stringify(value));
    };
    try {
      if (!req.socket.encrypted || req.headers.host !== url.host || (req.headers.origin && req.headers.origin !== origin))
        return send(403, {error: 'origin-denied'});
      const route = new URL(req.url, origin);
      let bytes = Buffer.alloc(0), body;
      if (req.method === 'POST') {
        const type = route.pathname === '/api/v1/sync/changes' ? media : 'application/json';
        if (req.headers['content-type'] !== type) return send(415, {error: 'media-type'});
        const chunks = [];
        let size = 0;
        for await (const chunk of req) {
          size += chunk.length;
          if (size > 64 * 1024) return send(413, {error: 'body-limit'});
          chunks.push(chunk);
        }
        bytes = Buffer.concat(chunks);
        body = strictJson(bytes);
      }
      if (req.method === 'POST' && route.pathname === '/api/v1/pair/challenges') {
        if (!equal(body, '')) return send(400, {error: 'challenge-request'});
        for (const [key, item] of challenges) if (item.expiresAt <= now()) challenges.delete(key);
        if (challenges.size >= 8) return send(429, {error: 'challenge-limit'});
        const challenge = {challengeId: opaque(24), nonce: opaque(32), expiresAt: now() + 60000};
        challenges.set(challenge.challengeId, challenge);
        return send(200, challenge);
      }
      if (req.method === 'POST' && route.pathname === '/api/v1/pair/sessions') {
        if (!equal(body, 'challengeId,deviceId,identity,keyId,origin,signature')) return send(400, {error: 'session-request'});
        const challenge = challenges.get(body.challengeId);
        challenges.delete(body.challengeId);
        if (!challenge || challenge.expiresAt <= now() || body.deviceId !== device.deviceId || body.keyId !== keyId ||
            body.origin !== origin || canonical(body.identity) !== canonical(device) ||
            !token(body.signature, /^[A-Za-z0-9_-]{8,108}$/)) return send(401, {error: 'proof-denied'});
        const proof = canonical({schema: 'nooir-pairing-proof/1', challengeId: body.challengeId, nonce: challenge.nonce,
          origin, identity: device, keyId});
        if (!verify('sha256', Buffer.from(proof), publicKey, Buffer.from(body.signature, 'base64url')))
          return send(401, {error: 'proof-denied'});
        for (const [key, expiry] of grants) if (expiry <= now()) grants.delete(key);
        if (grants.size >= 8) return send(429, {error: 'session-limit'});
        const bearer = opaque(32), expiresAt = now() + 300000;
        grants.set(bearer, expiresAt);
        res.setHeader('Authorization', 'Bearer ' + bearer);
        return send(201, {schema: 'nooir-device-session/1', apiVersion: '1', origin, identity: device,
          proof: {challengeId: body.challengeId, keyId, signature: body.signature},
          authorization: {sessionId: opaque(24), expiresAt, capabilities: capability}});
      }
      const bearer = /^Bearer ([A-Za-z0-9_-]{32,128})$/.exec(req.headers.authorization ?? '')?.[1];
      if (!(grants.get(bearer) > now())) return send(401, {error: 'session-required'});
      if (req.method === 'PUT' && route.pathname === '/api/v1/files') {
        const fileId = route.searchParams.get('id');
        if (!uploadIds.has(fileId)) return send(403, {error: 'offer-required'});
        const expected = req.headers['x-nooir-sha256'];
        const length = Number(req.headers['content-length']);
        if (req.headers['content-type'] !== 'application/octet-stream' || !token(expected, /^[0-9a-f]{64}$/) ||
            !Number.isInteger(length) || length < 1 || length > 128 * 1024)
          return send(400, {error: 'file-envelope'});
        const chunks = [];
        let size = 0;
        for await (const chunk of req) {
          size += chunk.length;
          if (size > length) return send(413, {error: 'file-limit'});
          chunks.push(chunk);
        }
        const file = Buffer.concat(chunks);
        if (size !== length || hash(file) !== expected) return send(400, {error: 'file-digest'});
        if (files.has(fileId) && hash(files.get(fileId)) !== expected) return send(409, {error: 'file-id-reused'});
        files.set(fileId, file);
        return send(200, {schema: 'nooir.files.ack.v1', id: fileId, bytes: String(length), sha256: expected}, media);
      }
      if (req.method === 'GET' && route.pathname === '/api/v1/files') {
        const fileId = route.searchParams.get('id');
        const file = token(fileId, /^[A-Za-z0-9_-]{1,64}$/) ? files.get(fileId) : null;
        if (!file) return send(404, {error: 'file-missing'});
        res.writeHead(200, {'Content-Type': 'application/octet-stream', 'Content-Length': file.length,
          'Cache-Control': 'no-store'});
        res.end(file);
        return;
      }
      if (req.method === 'GET' && route.pathname === '/api/v1/sync/snapshot') {
        const fromCursor = route.searchParams.get('cursor'), limit = Number(route.searchParams.get('limit'));
        if (!uint64(fromCursor) || BigInt(fromCursor) > cursor || !Number.isInteger(limit) || limit < 1 || limit > 16)
          return send(400, {error: 'page'});
        const pending = events.filter(event => BigInt(event.sequence) > BigInt(fromCursor));
        const changes = pending.slice(0, limit);
        return send(200, {schema: 'nooir.sync.snapshot.v1', fromCursor, cursor: changes.at(-1)?.sequence ?? fromCursor,
          hasMore: pending.length > limit, changes}, media);
      }
      if (req.method !== 'POST' || route.pathname !== '/api/v1/sync/changes') return send(404, {error: 'missing'});
      if (!equal(body, 'changes,deviceId,requestId,schema,sinceCursor') || body.schema !== 'nooir.sync.changes.v1' ||
          body.deviceId !== device.deviceId || !token(body.requestId, id) || !uint64(body.sinceCursor) ||
          BigInt(body.sinceCursor) > cursor || !Array.isArray(body.changes) || body.changes.length < 1 ||
          body.changes.length > 16) return send(400, {error: 'batch'});
      const requestSha256 = hash(bytes), receipt = receipts.get(body.requestId);
      if (receipt) return receipt.requestSha256 === requestSha256 ? send(200, receipt, media) : send(409, {error: 'request-reuse'});
      const seen = new Set();
      for (const change of body.changes) {
        if (!equal(change, 'baseRevision,entity,entityId,mutation,operationId,payload,payloadSha256') ||
            !token(change.operationId, id) || seen.has(change.operationId) || !token(change.entityId, ascii) ||
            !uint64(change.baseRevision) || !['progress', 'annotation', 'folder', 'reading_session'].includes(change.entity) ||
            !(change.entity === 'reading_session' ? change.mutation === 'append' : ['upsert', 'tombstone'].includes(change.mutation)) ||
            !change.payload || typeof change.payload !== 'object' || Array.isArray(change.payload))
          return send(400, {error: 'operation'});
        seen.add(change.operationId);
        const payload = canonical(change.payload);
        if (Buffer.byteLength(payload) > 8192 || hash(payload) !== change.payloadSha256)
          return send(400, {error: 'payload-digest'});
        if (operations.has(change.operationId) && operations.get(change.operationId).digest !== hash(canonical(change)))
          return send(409, {error: 'operation-reuse'});
      }
      if (receipts.size >= 64 || operations.size + body.changes.length > 256)
        return send(507, {error: 'fixture-capacity'});
      const results = body.changes.map(change => {
        const prior = operations.get(change.operationId);
        if (prior) return prior.result.status === 'applied' ? {...prior.result, status: 'replayed'} : prior.result;
        const identity = change.entity + ':' + change.entityId, current = records.get(identity);
        const entityRevision = current?.entityRevision ?? '0';
        let result;
        if (current && change.entity === 'reading_session' && current.payloadSha256 === change.payloadSha256) {
          result = {operationId: change.operationId, status: 'replayed', entityRevision};
        } else if (entityRevision !== change.baseRevision) {
          result = {operationId: change.operationId, status: 'conflict', entityRevision, code: 'stale_base'};
          if (current) result.current = current;
        } else {
          const revision = (++cursor).toString();
          const event = {sequence: revision, entity: change.entity, mutation: change.mutation, entityId: change.entityId,
            entityRevision: revision, payload: change.payload, payloadSha256: change.payloadSha256};
          records.set(identity, event);
          events.push(event);
          result = {operationId: change.operationId, status: 'applied', entityRevision: revision};
        }
        operations.set(change.operationId, {digest: hash(canonical(change)), result});
        return result;
      });
      const ack = {schema: 'nooir.sync.ack.v1', requestId: body.requestId, requestSha256, cursor: cursor.toString(), results};
      receipts.set(body.requestId, ack);
      return send(200, ack, media);
    } catch (_) { return send(400, {error: 'malformed'}); }
  };
}

module.exports = {relayFixture, canonical, hash, media};
