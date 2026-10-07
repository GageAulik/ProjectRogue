// Development audit receiver. Bind loopback only; never forward requests anywhere.
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';

const args = Object.fromEntries(process.argv.slice(2).reduce((rows, value, index, all) => {
  if (index % 2 === 0) rows.push([value.replace(/^--/, ''), all[index + 1]]);
  return rows;
}, []));
const port = Number(args.port);
const mode = args.mode || 'accept';
if (!Number.isInteger(port) || port < 1024 || port > 65535 || !args.ledger || !['accept', 'retry-first', 'offline'].includes(mode)) {
  throw new Error('Usage: --port 18383 --ledger ABSOLUTE_VALIDATION_PATH --mode accept|retry-first|offline');
}
const projectRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const validationRoot = path.join(projectRoot, 'Saved', 'Validation');
const ledgerPath = path.resolve(args.ledger);
if (!ledgerPath.toLowerCase().startsWith((validationRoot + path.sep).toLowerCase())) throw new Error('Receipt ledger must stay inside Saved/Validation.');
const directory = path.dirname(ledgerPath);
fs.mkdirSync(path.join(directory, 'requests'), { recursive: true });
const ledger = fs.existsSync(ledgerPath) ? JSON.parse(fs.readFileSync(ledgerPath, 'utf8')) : { schema_version: 1, requests: [] };
if (!Array.isArray(ledger.requests)) throw new Error('Invalid existing receipt ledger.');
function save() {
  ledger.mode = mode;
  ledger.endpoint = `http://127.0.0.1:${port}/collect-run`;
  ledger.updated_utc = new Date().toISOString();
  fs.writeFileSync(ledgerPath + '.tmp', JSON.stringify(ledger, null, 2) + '\n');
  fs.renameSync(ledgerPath + '.tmp', ledgerPath);
}
save();
const uuid = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
const server = http.createServer((request, response) => {
  const send = (code, body) => {
    response.writeHead(code, { 'content-type': 'application/json', 'cache-control': 'no-store' });
    response.end(JSON.stringify(body));
  };
  if (request.method !== 'POST' || request.url !== '/collect-run') return send(405, { error: 'method_not_allowed' });
  const chunks = []; let bytes = 0;
  request.on('data', chunk => {
    bytes += chunk.length;
    if (bytes > 4 * 1024 * 1024) request.destroy();
    else chunks.push(chunk);
  });
  request.on('end', () => {
    try {
      const body = Buffer.concat(chunks);
      const packet = JSON.parse(body.toString('utf8'));
      const id = packet.report_id;
      const synthetic = packet.machine?.os === 'Local delivery audit'
        && packet.machine?.cpu === 'Synthetic test CPU' && packet.machine?.gpu === 'Synthetic test GPU'
        && packet.machine?.ram_mb === 1024 && !packet.machine?.tester_label;
      if (!uuid.test(id) || packet.run?.run_id !== id || packet.run_kind !== 'simulation'
        || packet.consent?.enabled !== true || !synthetic || !['defeat', 'victory', 'retreated'].includes(packet.run?.outcome)) {
        return send(422, { error: 'simulation_only_receiver' });
      }
      if (ledger.requests.length >= 96) return send(429, { error: 'audit_receipt_limit' });
      const earlier = ledger.requests.filter(row => row.report_id === id);
      const attempt = earlier.length + 1;
      const digest = crypto.createHash('sha256').update(body).digest('hex');
      const accepted = earlier.find(row => row.http_code === 201 || row.http_code === 200);
      let code = accepted ? (accepted.body_sha256 === digest ? 200 : 409) : 201;
      if (mode === 'offline' || (mode === 'retry-first' && attempt === 1)) code = 503;
      const now = Date.now();
      const bodyFile = path.join(directory, 'requests', `${id}-${attempt}.json`);
      fs.writeFileSync(bodyFile + '.tmp', body);
      fs.renameSync(bodyFile + '.tmp', bodyFile);
      ledger.requests.push({ report_id: id, outcome: packet.run.outcome, run_kind: packet.run_kind,
        synthetic_machine: synthetic, attempt, http_code: code, received_unix_ms: now,
        received_utc: new Date(now).toISOString(), body_sha256: digest, bytes: body.length });
      save(); // Receipt and raw body are durable before the ACK leaves the stub.
      console.log(JSON.stringify({ report_id: id, outcome: packet.run.outcome, attempt, http_code: code }));
      if (code === 503) return send(code, { status: 'error', retryable: true, error: 'audit_retry' });
      if (code === 409) return send(code, { error: 'run_conflict' });
      send(code, { status: code === 201 ? 'accepted' : 'duplicate', report_id: id, run_id: id });
    } catch (error) {
      send(422, { error: 'invalid_audit_request' });
    }
  });
});
server.listen(port, '127.0.0.1', () => console.log(JSON.stringify({ ready: true, endpoint: ledger.endpoint, ledger: ledgerPath, mode })));
