import test from 'node:test';
import assert from 'node:assert/strict';
import {createServer} from 'node:http';
import {fixture} from '../fixtures/make-fixture.mjs';
import {validateReport,digestReport,MAX_BYTES} from '../core/contract.mjs';
import {createCollector} from '../core/collector.mjs';
import {ReferenceStore} from './reference-store.mjs';
const req=p=>new Request('https://collector.invalid',{method:'POST',headers:{'content-type':'application/json'},body:typeof p==='string'?p:JSON.stringify(p)});
function setup(){const store=new ReferenceStore();return {store,handler:createCollector({reserveRequest:async()=>true,ingest:(...a)=>store.ingest(...a),now:()=> '2026-10-06T12:01:00Z'})};}
test('HTTP end to end: accept, exact duplicate, conflict, normalized rows and stored summary',async()=>{
  const {store,handler}=setup();
  const server=createServer(async(incoming,outgoing)=>{const chunks=[];for await(const chunk of incoming)chunks.push(chunk);const response=await handler(new Request('http://localhost/',{method:incoming.method,headers:incoming.headers,body:Buffer.concat(chunks)}));outgoing.writeHead(response.status,Object.fromEntries(response.headers));outgoing.end(await response.text());});
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  try{
    const url='http://127.0.0.1:'+server.address().port,report=fixture();
    const send=p=>fetch(url,{method:'POST',headers:{'content-type':'application/json'},body:JSON.stringify(p)});
    let response=await send(report);assert.equal(response.status,201);assert.deepEqual(await response.json(),{status:'accepted',run_id:report.run.run_id,report_id:report.report_id});
    response=await send(report);assert.equal(response.status,200);assert.equal((await response.json()).status,'duplicate');
    const conflict=structuredClone(report);conflict.run.damage=999;response=await send(conflict);assert.equal(response.status,409);
    assert.equal(store.runs.size,1);assert.equal(store.events.length,3);assert.equal(store.windows.length,24);assert.equal([...store.runs.values()][0].p.run.damage,720);assert.equal([...store.runs.values()][0].summary.selections.length,2);assert.equal([...store.installations.values()][0].accepted_runs,1);
  }finally{await new Promise(resolve=>server.close(resolve));}
});
test('failed transaction has no ACK or partial rows and can recover',async()=>{const {store,handler}=setup();store.failChildInsert=true;assert.equal((await handler(req(fixture()))).status,503);assert.equal(store.runs.size,0);assert.equal(store.events.length,0);store.failChildInsert=false;assert.equal((await handler(req(fixture()))).status,201);});
test('installation + run composite identity; duplicate digest ignores object key order',async()=>{const {store,handler}=setup(),p=fixture();await handler(req(p));const reorder=Object.fromEntries(Object.entries(p).reverse());assert.equal(await digestReport(p),await digestReport(reorder));assert.equal((await handler(req(reorder))).status,200);p.machine.installation_id='11111111-1111-4111-8111-111111111111';assert.equal((await handler(req(p))).status,201);assert.equal(store.runs.size,2);});
test('reject unsupported completion, consent, invalid values and duplicate sequence',async()=>{for(const mutate of [p=>p.run.outcome='abandoned',p=>p.consent.enabled=false,p=>p.schema_version=2,p=>p.run.duration_seconds=-1,p=>p.report_id='UPPERCASE',p=>p.combat_windows[1].seq=0,p=>p.events[0].data=JSON.parse('{"__proto__":{}}'),p=>p.run.completed_utc='not-a-date']){const {handler}=setup(),p=fixture();mutate(p);assert.equal((await handler(req(p))).status,422);}const p=fixture();p.initial_build.stats.allowed=NaN;assert.throws(()=>validateReport(p));});
test('bounds apply without trusting Content-Length; rate quotas return retry hints',async()=>{const {handler}=setup();assert.equal((await handler(req('x'.repeat(MAX_BYTES+1)))).status,413);assert.equal((await handler(req('{'))).status,422);const limited=createCollector({reserveRequest:async()=>false,ingest:()=>{throw Error('not called');}});const result=await limited(req(fixture()));assert.equal(result.status,429);assert.equal(result.headers.get('retry-after'),'60');});
test('numeric nulls and negative affixes remain valid',()=>{const p=fixture();p.run.healing=null;p.initial_build.equipment[0].affixes[0].value=-10;assert.equal(validateReport(p),p);});
test('legacy empty base ID is valid when the stable item UUID exists',()=>{const p=fixture();p.initial_build.equipment[0].base_id='';p.run.fatal_source_id='';assert.equal(validateReport(p),p);p.initial_build.equipment[0].item_id='';assert.throws(()=>validateReport(p));});
test('retreated remains distinct and keeps exact retry and conflict semantics',async()=>{const {store,handler}=setup(),p=fixture();p.run.outcome='retreated';assert.equal((await handler(req(p))).status,201);assert.equal((await handler(req(p))).status,200);const stored=[...store.runs.values()][0];assert.equal(stored.p.run.outcome,'retreated');assert.equal(stored.summary.outcome,'retreated');p.run.outcome='defeat';assert.equal((await handler(req(p))).status,409);assert.equal(stored.p.run.outcome,'retreated');});
