import { MAX_BYTES, InvalidReport, validateReport, digestReport } from './contract.mjs';
import { summarizeReport } from './analytics.mjs';
const reply = (code, body, extra = {}) => new Response(JSON.stringify(body), {status: code, headers: {'content-type':'application/json','cache-control':'no-store', ...extra}});
async function readBounded(request) {
  const declared = request.headers.get('content-length');
  if (declared !== null && (!/^\d+$/.test(declared) || Number(declared) > MAX_BYTES)) throw new RangeError('body_too_large');
  if (!request.body) throw new InvalidReport('empty_body');
  const reader = request.body.getReader(); const chunks = []; let size = 0, timedOut=false;
  const timeout = setTimeout(() => { timedOut=true; reader.cancel('read_timeout').catch(() => {}); }, 10000);
  try {
    for (;;) { const {done,value} = await reader.read(); if (done) break; size += value.byteLength; if (size > MAX_BYTES) { await reader.cancel(); throw new RangeError('body_too_large'); } chunks.push(value); }
    if(timedOut)throw new Error('read_timeout');
    const bytes = new Uint8Array(size); let pos = 0; for (const chunk of chunks) { bytes.set(chunk,pos); pos += chunk.length; }
    let content;try{content=new TextDecoder('utf-8', {fatal:true}).decode(bytes);}catch{throw new InvalidReport('utf8');}
    return JSON.parse(content);
  } finally { clearTimeout(timeout); reader.releaseLock(); }
}
export function createCollector({ reserveRequest, ingest, cryptoApi = globalThis.crypto, now=()=>new Date().toISOString() }) {
  return async request => {
    if (request.method !== 'POST') return reply(405, {error:'method_not_allowed'}, {allow:'POST'});
    if (!/^application\/json(?:\s*;|$)/i.test(request.headers.get('content-type') || '')) return reply(415,{error:'json_required'});
    try {
      if (!await reserveRequest()) return reply(429,{error:'request_quota'}, {'retry-after':'60'});
      const report = validateReport(await readBounded(request));
      const result = await ingest(report, await digestReport(report, cryptoApi), summarizeReport(report,now(),null));
      if (result.status === 'quota') return reply(429,{error:'ingestion_quota'}, {'retry-after':'3600'});
      if (result.status === 'conflict') return reply(409,{error:'run_conflict',run_id:report.run.run_id,report_id:report.report_id});
      if (!['accepted','duplicate'].includes(result.status)) throw new Error('invalid_ingest_response');
      return reply(result.status === 'accepted' ? 201 : 200, {status:result.status,run_id:report.run.run_id,report_id:report.report_id});
    } catch (error) {
      if (error instanceof RangeError) return reply(413,{error:'body_too_large'});
      if (error instanceof InvalidReport || error instanceof SyntaxError) return reply(422,{error:'invalid_report',field:error instanceof InvalidReport ? error.message : 'json'});
      return reply(503,{error:'temporarily_unavailable'}, {'retry-after':'60'});
    }
  };
}
