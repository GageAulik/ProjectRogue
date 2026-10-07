import test from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';
import {fixture} from '../fixtures/make-fixture.mjs';
import {summarizeReport} from '../core/analytics.mjs';
import {ReferenceStore} from './reference-store.mjs';
test('reduced dashboard-paste collector preserves exact ingestion and summary behavior',async()=>{
  const code=await readFile(new URL('../dist/collector-index.ts',import.meta.url),'utf8');
  assert.equal(code.includes('function buildWorkbook'),false);
  const store=new ReferenceStore();let handler;
  const sandbox={Deno:{env:{get:k=>k==='SUPABASE_URL'?'https://fixture.supabase.co':'fixture-server-key'},serve:fn=>{handler=fn;}},Request,Response,TextEncoder,TextDecoder,AbortSignal,crypto:globalThis.crypto,setTimeout,clearTimeout,fetch:async(url,options)=>{
    if(url.endsWith('telemetry_reserve_request'))return Response.json(true);
    assert.ok(url.endsWith('telemetry_ingest'));
    const body=JSON.parse(options.body);return Response.json(await store.ingest(body.p,body.p_digest,body.p_summary));
  }};
  vm.createContext(sandbox);vm.runInContext(code,sandbox);
  const report=fixture();const request=p=>new Request('https://fixture.invalid',{method:'POST',headers:{'content-type':'application/json'},body:JSON.stringify(p)});
  assert.equal((await handler(request(report))).status,201);
  assert.equal((await handler(request(report))).status,200);
  const stored=[...store.runs.values()][0];
  assert.deepEqual(stored.summary,summarizeReport(report,stored.summary.received_at,null));
  report.run.damage=99;assert.equal((await handler(request(report))).status,409);
  assert.equal(stored.p.run.damage,720);
  const retreat=fixture(2);retreat.run.outcome='retreated';assert.equal((await handler(request(retreat))).status,201);assert.equal((await handler(request(retreat))).status,200);assert.equal([...store.runs.values()][1].summary.outcome,'retreated');
});
