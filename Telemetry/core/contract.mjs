// Dependency-free shared contract, runnable in Deno and Node 20+.
export const MAX_BYTES = 4 * 1024 * 1024;
export const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
const KINDS = new Set(['human', 'development', 'simulation']);
const forbidden = new Set(['__proto__', 'prototype', 'constructor']);
export class InvalidReport extends Error {}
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
export function validateReport(p) {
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
export function canonicalJson(value) {
  if (value === null || typeof value !== 'object') return JSON.stringify(value);
  if (Array.isArray(value)) return '[' + value.map(canonicalJson).join(',') + ']';
  return '{' + Object.keys(value).sort().map(k => JSON.stringify(k) + ':' + canonicalJson(value[k])).join(',') + '}';
}
export async function digestReport(p, cryptoApi = globalThis.crypto) {
  const digest = await cryptoApi.subtle.digest('SHA-256', new TextEncoder().encode(canonicalJson(p)));
  return Array.from(new Uint8Array(digest), x => x.toString(16).padStart(2,'0')).join('');
}
