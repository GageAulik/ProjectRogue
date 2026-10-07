// GENERATED: node scripts/bundle.mjs; edit core sources, not this file.
// Dependency-free shared contract, runnable in Deno and Node 20+.
const MAX_BYTES = 4 * 1024 * 1024;
const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
const KINDS = new Set(['human', 'development', 'simulation']);
const forbidden = new Set(['__proto__', 'prototype', 'constructor']);
class InvalidReport extends Error {}
function need(ok, path) { if (!ok) throw new InvalidReport(path); }
function obj(v, path) { need(v !== null && typeof v === 'object' && !Array.isArray(v), path); }
function str(v, path, max = 128, empty = false) { need(typeof v === 'string' && v.length <= max && (empty || v.length > 0) && !/[\u0000-\u001f]/.test(v), path); }
function num(v, path, max = 1e15, min = 0) { need(typeof v === 'number' && Number.isFinite(v) && v >= min && v <= max, path); }
function integer(v, path, max = 1e9) { num(v, path, max); need(Number.isInteger(v), path); }
function arr(v, path, max) { need(Array.isArray(v) && v.length <= max, path); }
function id(v, path) { str(v, path, 128); }
function metric(v, path) { if (v !== undefined && v !== null) num(v, path); }
function bounded(v, path, depth = 0) {
  need(depth <= 8, path + ':depth');
  if (v === null || typeof v === 'boolean') return;
  if (typeof v === 'number') return num(v, path, 1e15, -1e15);
  if (typeof v === 'string') return str(v, path, 256, true);
  if (Array.isArray(v)) { arr(v, path, 128); v.forEach((x, i) => bounded(x, `${path}[${i}]`, depth + 1)); return; }
  obj(v, path); need(Object.keys(v).length <= 64, path + ':keys');
  for (const [k, x] of Object.entries(v)) { need(!forbidden.has(k), path + ':key'); str(k, path + ':key', 128); bounded(x, path + '.' + k, depth + 1); }
}
function sequence(items, path) {
  let previous = -1;
  for (const x of items) { integer(x.seq, path + '.seq'); need(x.seq > previous, path + ':sequence'); previous = x.seq; }
}
function snapshot(v, path) {
  obj(v, path);
  for (const [name, cap] of [['equipment',32],['talents',256],['powers',128]]) {
    arr(v[name], `${path}.${name}`, cap);
    for (const item of v[name]) {
      bounded(item, `${path}.${name}`); obj(item, `${path}.${name}`);
      if (name === 'equipment') { str(item.base_id, `${path}.base_id`,128,true); need(UUID.test(item.item_id),`${path}.item_id`); integer(item.slot, `${path}.slot`, 64); str(item.slot_id, `${path}.slot_id`); }
      else { id(item.id, `${path}.id`); integer(item.rank, `${path}.rank`, 100000); }
    }
  }
  obj(v.stats, path + '.stats'); need(Object.keys(v.stats).length <= 128, path + '.stats');
  for (const [key, value] of Object.entries(v.stats)) {
    need(!forbidden.has(key), path + '.stats:key'); str(key, path + '.stats:key');
    need(value === null || typeof value === 'boolean' || (typeof value === 'number' && Number.isFinite(value) && Math.abs(value) <= 1e15), path + '.stats.' + key);
  }
}
function validateReport(p) {
  obj(p, 'report');
  const allowed = new Set(['schema_version','report_id','build_version','source_commit','machine','run_kind','consent','run','initial_build','final_build','events','combat_windows','healing','boss_engagements','capture','loot']);
  need(Object.keys(p).every(k => allowed.has(k)), 'report:unknown_field');
  need(p.schema_version === 1, 'schema_version'); need(UUID.test(p.report_id), 'report_id');
  str(p.build_version, 'build_version', 64); need(p.source_commit === null || (typeof p.source_commit === 'string' && /^[a-fA-F0-9]{7,64}$/.test(p.source_commit)), 'source_commit');
  need(KINDS.has(p.run_kind), 'run_kind'); obj(p.consent, 'consent'); need(p.consent.enabled === true && p.consent.version === 1, 'consent');
  obj(p.machine, 'machine'); need(UUID.test(p.machine.installation_id), 'machine.installation_id');
  for (const k of ['os','cpu','gpu']) str(p.machine[k], 'machine.' + k, 256, true);
  if (p.machine.ram_mb !== null) integer(p.machine.ram_mb, 'machine.ram_mb', 16777216);
  if (p.machine.tester_label !== undefined) str(p.machine.tester_label, 'machine.tester_label', 64, true);
  const r = p.run; obj(r, 'run'); need(UUID.test(r.run_id), 'run.run_id');
  id(r.map_id, 'run.map_id'); id(r.character_id, 'run.character_id');
  need(['victory','defeat','retreated'].includes(r.outcome), 'run.outcome');
  num(r.duration_seconds, 'run.duration_seconds', 86400);
  need(typeof r.completed_utc === 'string' && /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:\.\d{1,6})?Z$/.test(r.completed_utc) && Number.isFinite(Date.parse(r.completed_utc)) && new Date(r.completed_utc).toISOString().slice(0,19)===r.completed_utc.slice(0,19), 'run.completed_utc');
  if (r.seed !== null) { num(r.seed, 'run.seed', 9007199254740991, -2147483648); need(Number.isInteger(r.seed), 'run.seed'); }
  for (const key of ['level','kills','character_level_before','character_level_after']) if (r[key] !== null) integer(r[key], 'run.' + key);
  for (const key of ['damage','damage_taken','healing']) { need(key in r, 'run.' + key); metric(r[key], 'run.' + key); }
  if(r.fatal_source_id!==undefined)str(r.fatal_source_id,'run.fatal_source_id',128,true);
  arr(r.difficulty, 'run.difficulty', 64); for (const d of r.difficulty) { obj(d, 'difficulty'); id(d.id, 'difficulty.id'); integer(d.rank, 'difficulty.rank', 100000); }
  snapshot(p.initial_build, 'initial_build'); snapshot(p.final_build, 'final_build');
  arr(p.events, 'events', 2048); sequence(p.events, 'events');
  for (const e of p.events) { obj(e, 'events'); num(e.time_seconds, 'events.time_seconds', r.duration_seconds + 1); id(e.kind, 'events.kind'); obj(e.data, 'events.data'); bounded(e.data, 'events.data'); }
  arr(p.combat_windows, 'combat_windows', 4096); sequence(p.combat_windows, 'combat_windows');
  for (const w of p.combat_windows) {
    obj(w, 'combat_windows'); id(w.source_id, 'combat_windows.source_id'); num(w.start_seconds, 'combat_windows.start_seconds', r.duration_seconds + 1); num(w.end_seconds, 'combat_windows.end_seconds', r.duration_seconds + 1); need(w.end_seconds >= w.start_seconds, 'combat_windows.order');
    num(w.damage, 'combat_windows.damage'); integer(w.hits, 'combat_windows.hits');
    for (const k of ['shield_damage','overkill','critical_hits','casts','active_seconds']) metric(w[k], 'combat_windows.' + k);
    for (const k of ['critical_hits','casts','build_revision']) if(w[k]!==undefined&&w[k]!==null)integer(w[k],'combat_windows.'+k);
    bounded(w, 'combat_windows');
  }
  arr(p.healing, 'healing', 256); for (const h of p.healing) { bounded(h, 'healing'); id(h.source_id, 'healing.source_id'); num(h.life, 'healing.life'); integer(h.applications, 'healing.applications'); }
  arr(p.boss_engagements, 'boss_engagements', 128); for (const b of p.boss_engagements) { bounded(b, 'boss_engagements'); id(b.enemy_id, 'boss.enemy_id'); integer(b.instance_id, 'boss.instance_id'); num(b.first_hit_seconds, 'boss.first_hit_seconds', r.duration_seconds + 1); for (const k of ['defeated_seconds','duration_seconds']) metric(b[k], 'boss.' + k); if (b.defeated_seconds != null) need(b.defeated_seconds >= b.first_hit_seconds && b.defeated_seconds <= r.duration_seconds + 1, 'boss.order'); }
  if (p.capture !== undefined) bounded(p.capture, 'capture');
  if (p.loot !== undefined) { arr(p.loot,'loot',256); for(const item of p.loot) bounded(item,'loot'); }
  return p;
}
function canonicalJson(value) {
  if (value === null || typeof value !== 'object') return JSON.stringify(value);
  if (Array.isArray(value)) return '[' + value.map(canonicalJson).join(',') + ']';
  return '{' + Object.keys(value).sort().map(k => JSON.stringify(k) + ':' + canonicalJson(value[k])).join(',') + '}';
}
async function digestReport(p, cryptoApi = globalThis.crypto) {
  const digest = await cryptoApi.subtle.digest('SHA-256', new TextEncoder().encode(canonicalJson(p)));
  return Array.from(new Uint8Array(digest), x => x.toString(16).padStart(2,'0')).join('');
}

// Numeric cells stay numeric. Null means unavailable, never measured zero.
const TAB_TITLES = ['Overview','Weapons & Powers','Upgrades & Evolutions','Gear & Talents','Run Explorer','Patch Comparison','Data Health'];
const mean = values => { const a = values.filter(Number.isFinite); return a.length ? a.reduce((a,b)=>a+b,0)/a.length : null; };
const sum = values => values.reduce((a,b)=>a+(Number.isFinite(b)?b:0),0);
const ratio = (a,b) => Number.isFinite(a) && b > 0 ? a/b : null;
const median = values => { const a=values.filter(Number.isFinite).sort((a,b)=>a-b); return a.length ? (a[Math.floor((a.length-1)/2)]+a[Math.ceil((a.length-1)/2)])/2 : null; };
const group = (a, fn) => { const m=new Map(); for(const x of a) { const k=fn(x); if(!m.has(k))m.set(k,[]); m.get(k).push(x); } return [...m.entries()]; };
const unique = values => [...new Set(values)];
const difficultyKey = rows => [...rows].sort((a,b)=>a.id.localeCompare(b.id)).map(x=>`${x.id}:${x.rank}`).join('|') || 'none';
const displayId = id => id === 'StyxWolf' ? 'Keiana' : id;
const cohort = r => [r.build_version,r.map_id,r.character_id,r.difficulty,r.run_kind];
const cohortKey = r => JSON.stringify(cohort(r));
const selectionKinds = new Set(['upgrade_selected','evolution_selected']);
const victoryRate = rows => ratio(rows.filter(r=>r.outcome==='victory').length,rows.filter(r=>r.outcome==='victory'||r.outcome==='defeat').length);
const outcomeCounts = rows => [rows.filter(r=>r.outcome==='defeat').length,rows.filter(r=>r.outcome==='retreated').length,rows.filter(r=>r.outcome==='victory'||r.outcome==='defeat').length];
function summarizeReport(p, receivedAt, rawFileId) {
  const r=p.run;
  const sourceGroups=group(p.combat_windows,w=>w.source_id);
  const sources=sourceGroups.slice(0,256).map(([id,ws])=>({
    id, damage:sum(ws.map(w=>w.damage)), hits:sum(ws.map(w=>w.hits)),
    shield_damage:ws.every(w=>Number.isFinite(w.shield_damage))?sum(ws.map(w=>w.shield_damage)):null,
    critical_hits:ws.every(w=>Number.isFinite(w.critical_hits))?sum(ws.map(w=>w.critical_hits)):null,
    active_seconds:ws.every(w=>Number.isFinite(w.active_seconds))?sum(ws.map(w=>w.active_seconds)):null,
    casts:ws.every(w=>Number.isFinite(w.casts))?sum(ws.map(w=>w.casts)):null,
    observed_window_seconds:sum(ws.map(w=>w.end_seconds-w.start_seconds)),
    windows:ws.length,
  }));
  const selectedEvents=p.events.filter(e=>selectionKinds.has(e.kind));
  const selections=selectedEvents.slice(0,256).map(e=>{
    const d=e.data, id=d.id || d.upgrade_id || d.evolution_id || d.power_id || d.selected_id || 'unknown';
    const parent=d.parent_id || d.source_id || d.power_id || id;
    const candidates=[parent,'Power.'+parent,'Weapon.'+parent,'Summon.'+parent,'Effect.'+parent];
    const source=candidates.find(candidate=>p.combat_windows.some(w=>w.source_id===candidate))||parent;
    // Only complete, non-straddling windows in 30s either side; not a causal effect estimate.
    const before=p.combat_windows.filter(w=>w.source_id===source && w.start_seconds>=e.time_seconds-30 && w.end_seconds<=e.time_seconds);
    const after=p.combat_windows.filter(w=>w.source_id===source && w.start_seconds>=e.time_seconds && w.end_seconds<=e.time_seconds+30);
    const kind=e.kind==='upgrade_selected'&&d.old_rank===0&&d.id===d.parent_id&&d.source==='power_scroll'?'power_acquired':e.kind;
    return {kind,id,source,time_seconds:e.time_seconds,old_rank:d.old_rank??null,new_rank:d.new_rank??null,
      before_damage:before.length?sum(before.map(w=>w.damage)):null,before_seconds:before.length?sum(before.map(w=>w.end_seconds-w.start_seconds)):null,
      after_damage:after.length?sum(after.map(w=>w.damage)):null,after_seconds:after.length?sum(after.map(w=>w.end_seconds-w.start_seconds)):null};
  });
  const capture={...(p.capture||{}),summary_sources_omitted:Math.max(0,sourceGroups.length-256),summary_selections_omitted:Math.max(0,selectedEvents.length-256)};
  return {
    schema_version:1, report_id:p.report_id, run_id:r.run_id, installation_id:p.machine.installation_id,
    build_version:p.build_version,source_commit:p.source_commit,run_kind:p.run_kind,received_at:receivedAt,completed_utc:r.completed_utc,
    map_id:r.map_id,character_id:r.character_id,difficulty:difficultyKey(r.difficulty),outcome:r.outcome,
    duration_seconds:r.duration_seconds,level:r.level,kills:r.kills,damage:r.damage,damage_taken:r.damage_taken,healing:r.healing,
    character_level_before:r.character_level_before,character_level_after:r.character_level_after,
    machine:p.machine,raw_file_id:rawFileId,sources,selections,
    equipment:p.final_build.equipment.map(x=>({id:x.named_id||x.base_id||x.item_id,slot:x.slot_id,rank:x.item_level,rarity:x.rarity})),
    talents:p.final_build.talents.map(x=>({id:x.id,rank:x.rank})),powers:p.final_build.powers,
    bosses:p.boss_engagements,healing_sources:p.healing,capture,
    unknown_damage:sum(sources.filter(s=>/unknown|unattributed/i.test(s.id)).map(s=>s.damage)),
    event_count:p.events.length,window_count:p.combat_windows.length,
  };
}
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
function createCollector({ reserveRequest, ingest, cryptoApi = globalThis.crypto, now=()=>new Date().toISOString() }) {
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

const url = Deno.env.get('SUPABASE_URL');
const key = Deno.env.get('SUPABASE_SERVICE_ROLE_KEY');
if (!url || !key) throw new Error('Collector server configuration missing');
async function rpc(name, body) {
  const response = await fetch(`${url}/rest/v1/rpc/${name}`, {
    method:'POST', headers:{'content-type':'application/json',apikey:key,authorization:`Bearer ${key}`},
    body:JSON.stringify(body), signal:AbortSignal.timeout(25000),
  });
  if (!response.ok) throw new Error('Database unavailable');
  return await response.json();
}
Deno.serve(createCollector({
  reserveRequest: () => rpc('telemetry_reserve_request', {}),
  ingest: (p, digest, summary) => rpc('telemetry_ingest', {p, p_digest:digest, p_summary:summary}),
}));
