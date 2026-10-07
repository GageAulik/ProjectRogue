// GENERATED: node scripts/bundle.mjs; edit core sources, not this file.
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
function table(title,headers,rows,column_types=[]) { return {title,headers,rows,column_types}; }
function buildWorkbook(all, options={}) {
  const generatedAt=options.generatedAt||new Date().toISOString();
  const kind=options.runKind||'human', limit=Math.min(options.runLimit||500,1000);
  const lookbackDays=Math.min(options.lookbackDays||90,365);
  const cutoff=Date.parse(generatedAt)-lookbackDays*86400000;
  const eligible=all.filter(r=>r.run_kind===kind && Date.parse(r.received_at)>=cutoff && (!options.buildVersion||r.build_version===options.buildVersion) && (!options.mapId||r.map_id===options.mapId) && (!options.characterId||r.character_id===options.characterId));
  const runs=eligible.sort((a,b)=>b.received_at.localeCompare(a.received_at)||a.run_id.localeCompare(b.run_id)).slice(0,limit);
  const cohorts=group(runs,cohortKey);
  const prefix=['Build','Map ID','Character','Difficulty','Run kind'];
  const prefixRow=r=>[r.build_version,r.map_id,displayId(r.character_id),r.difficulty,r.run_kind];
  const overview=table('Overview',[...prefix,'Ended runs','Installations','Victories','Victory rate (victory/defeat only)','Median duration seconds','Median run level','Median damage / run second','Median damage taken','Median healing','Damage samples','Defeats','Retreated','Victory/defeat samples'],cohorts.map(([,rs])=>[...prefixRow(rs[0]),rs.length,unique(rs.map(r=>r.installation_id)).length,rs.filter(r=>r.outcome==='victory').length,victoryRate(rs),median(rs.map(r=>r.duration_seconds)),median(rs.map(r=>r.level)),median(rs.map(r=>ratio(r.damage,r.duration_seconds))),median(rs.map(r=>r.damage_taken)),median(rs.map(r=>r.healing)),rs.filter(r=>Number.isFinite(r.damage)).length,...outcomeCounts(rs)]));
  const sources=runs.flatMap(r=>r.sources.map(s=>({...s,r})));
  const weapons=table('Weapons & Powers',[...prefix,'Source ID','Ended runs with recorded source','Victories','Victory rate (victory/defeat only)','Total Life damage','Hits','Damage / run second','Damage share','Active DPS (measured only)','Active-time samples','Casts (measured only)','Cast samples','Unknown attribution damage','Defeats','Retreated','Victory/defeat samples'],group(sources,s=>JSON.stringify([cohortKey(s.r),s.id])).map(([,ss])=>{const rs=ss.map(s=>s.r),measured=ss.filter(s=>s.active_seconds>0);return [...prefixRow(rs[0]),ss[0].id,rs.length,rs.filter(r=>r.outcome==='victory').length,victoryRate(rs),sum(ss.map(s=>s.damage)),sum(ss.map(s=>s.hits)),ratio(sum(ss.map(s=>s.damage)),sum(rs.map(r=>r.duration_seconds))),ratio(sum(ss.map(s=>s.damage)),sum(rs.map(r=>r.damage))),measured.length?ratio(sum(measured.map(s=>s.damage)),sum(measured.map(s=>s.active_seconds))):null,measured.length,ss.some(s=>Number.isFinite(s.casts))?sum(ss.map(s=>s.casts)):null,ss.filter(s=>Number.isFinite(s.casts)).length,/unknown|unattributed/i.test(ss[0].id)?sum(ss.map(s=>s.damage)):0,...outcomeCounts(rs)];}));
  const selections=runs.flatMap(r=>r.selections.map(s=>({...s,r})));
  const upgrades=table('Upgrades & Evolutions',[...prefix,'Kind','Stable ID','Selections','Ended runs','Victory rate with selection (victory/defeat only)','Median selection seconds','Before window damage / second','After window damage / second','Paired samples','Interpretation','Defeats','Retreated','Victory/defeat samples'],group(selections,s=>JSON.stringify([cohortKey(s.r),s.kind,s.id])).map(([,ss])=>{const rs=unique(ss.map(s=>s.r)),pairs=ss.filter(s=>s.before_seconds>0&&s.after_seconds>0);return [...prefixRow(rs[0]),ss[0].kind,ss[0].id,ss.length,rs.length,victoryRate(rs),median(ss.map(s=>s.time_seconds)),mean(pairs.map(s=>ratio(s.before_damage,s.before_seconds))),mean(pairs.map(s=>ratio(s.after_damage,s.after_seconds))),pairs.length,'Observed 30s windows; overlapping effects and survival bias; not causal',...outcomeCounts(rs)];}));
  const gearRows=runs.flatMap(r=>[...r.equipment.map(x=>({...x,category:'Gear',r})),...r.talents.map(x=>({...x,category:'Talent',r}))]);
  const gear=table('Gear & Talents',[...prefix,'Category','Stable ID','Rank / item level','Rarity','Ended runs','Victory rate with choice (victory/defeat only)','Median duration seconds','Median run damage / second','Interpretation','Defeats','Retreated','Victory/defeat samples'],group(gearRows,x=>JSON.stringify([cohortKey(x.r),x.category,x.id,x.rank,x.rarity||''])).map(([,xs])=>{const rs=unique(xs.map(x=>x.r));return [...prefixRow(rs[0]),xs[0].category,xs[0].id,xs[0].rank,xs[0].rarity||'',rs.length,victoryRate(rs),median(rs.map(r=>r.duration_seconds)),median(rs.map(r=>ratio(r.damage,r.duration_seconds))),'Association; matched map/character/difficulty/build, remaining build confounding',...outcomeCounts(rs)];}));
  const explorer=table('Run Explorer',['Received UTC','Completed UTC','Run ID','Report ID','Installation ID','Tester label',...prefix,'Source commit','Outcome','Duration seconds','Run level','Kills','Life damage','Damage taken','Healing','Character level before','Character level after','OS','CPU','GPU','RAM MiB','Powers','First boss duration seconds','Database record key','Capture notes'],runs.slice(0,100).map(r=>[r.received_at,r.completed_utc,r.run_id,r.report_id,r.installation_id,r.machine.tester_label||'',...prefixRow(r),r.source_commit||'',r.outcome,r.duration_seconds,r.level,r.kills,r.damage,r.damage_taken,r.healing,r.character_level_before,r.character_level_after,r.machine.os,r.machine.cpu,r.machine.gpu,r.machine.ram_mb,r.powers.map(x=>x.id+(x.evolution_id?':'+x.evolution_id:'')).join('; ').slice(0,2000),r.bosses.length?r.bosses[0].duration_seconds:null,r.installation_id+'/'+r.run_id,JSON.stringify(r.capture).slice(0,2000)]));
  const comparisons=[];
  for(const [,rs] of group(runs,r=>JSON.stringify([r.map_id,r.character_id,r.difficulty,r.run_kind]))) {
    const versions=group(rs,r=>r.build_version).sort((a,b)=>a[0].localeCompare(b[0],undefined,{numeric:true}));
    for(let i=1;i<versions.length;i++) {
      const [a,ar]=versions[i-1],[b,br]=versions[i],av=victoryRate(ar),bv=victoryRate(br);
      comparisons.push([rs[0].map_id,displayId(rs[0].character_id),rs[0].difficulty,kind,a,b,ar.length,br.length,av,bv,av!==null&&bv!==null?bv-av:null,median(ar.map(r=>ratio(r.damage,r.duration_seconds))),median(br.map(r=>ratio(r.damage,r.duration_seconds))),'Matched cohort; versions naturally sorted, not commit ancestry; observational',...outcomeCounts(ar),...outcomeCounts(br)]);
    }
  }
  const patches=table('Patch Comparison',['Map ID','Character','Difficulty','Run kind','Earlier version','Later version','Earlier ended runs','Later ended runs','Earlier victory rate (victory/defeat only)','Later victory rate (victory/defeat only)','Victory rate difference','Earlier median damage / second','Later median damage / second','Interpretation','Earlier defeats','Earlier retreated','Earlier victory/defeat samples','Later defeats','Later retreated','Later victory/defeat samples'],comparisons);
  const health=table('Data Health',['Metric','Value','Meaning'],[
    ['Mode',options.mode||'live','Synthetic examples are labelled demo; production reads private PostgreSQL summaries'],
    ['Generated UTC',generatedAt,options.mode==='setup_pending'?'Template created; collection and scheduled refresh not yet verified':'Dashboard generated for the five-minute scheduled publication'],
    ['Run kind',kind,'Human, development and simulation are never pooled'],
    ['Outcome policy','Victory / defeat / retreated','Manual retreat ends a round and is stored separately; hard crashes and process kills may not finalize a report'],
    ['Victory-rate denominator','Victories + defeats only','Retreated rounds are excluded; a retreat-only cohort has a blank victory rate, not zero'],
    ['Other metric samples','All selected ended rounds','Damage/duration medians and paired-window samples include retreated rounds; inspect outcome counts'],
    ['Lookback days',lookbackDays,'Server receipt time; client clocks are unverified'],
    ['Selected runs',runs.length,'Latest matching runs; full historical reports stay in PostgreSQL'],
    ['Selection limit',limit,'Bounded workbook; adjust to at most 1000'],
    ['Eligible processed cache entries',eligible.length,'May exceed selected runs; not necessarily all-time population'],
    ['Pending reports',options.pendingReports??0,'Uploaded reports still awaiting summary processing'],
    ['Cache processing failures',options.processingFailures??0,'Inspect the private index; original report is retained'],
    ['Low sample cohorts',cohorts.filter(([,rs])=>rs.length<20).length,'Fewer than 20 runs; descriptive only, no confidence or balance verdict'],
    ['Installations',unique(runs.map(r=>r.installation_id)).length,'Client-generated pseudonymous installation ID; not verified people'],
    ['Unknown-source Life damage',sum(runs.map(r=>r.unknown_damage)),'Included in totals; incomplete attribution weakens source comparisons'],
    ['Runs with capture warnings',runs.filter(r=>Object.keys(r.capture).some(k=>/drop|truncat/i.test(k)&&r.capture[k]>0)).length,'Inspect capture notes and immutable original JSON for missing detail'],
    ['Active-time measured sources',sources.filter(s=>Number.isFinite(s.active_seconds)).length,'Blank active DPS or casts means unavailable, never zero'],
    ['Hardware authenticity','Client supplied, unverified','OS, CPU, GPU and RAM are not identity or anti-cheat evidence'],
    ['Metric definition','Life damage actually applied','Shield damage, overkill, in-flight attacks and incomplete windows stay distinct'],
    ['Source denominator','Runs with a recorded source window','Not acquisition or pick rate; zero-damage unrecorded sources are absent'],
    ['Workbook scope','Summary and latest 100 runs','No raw hit rows; original database reports hold builds, events, windows and boss details'],
  ]);
  const tabs=[overview,weapons,upgrades,gear,explorer,patches,health];
  for(const t of tabs)if(t.rows.length>1000){health.rows.push([t.title+' omitted groups',t.rows.length-1000,'Workbook groups capped; full detail remains in PostgreSQL']);t.rows=t.rows.slice(0,1000);}
  return {schema_version:1,generated_at:generatedAt,mode:options.mode||'live',notes:['PostgreSQL is the detailed source of truth.','Blank numeric cells mean unavailable.','Observational comparisons do not establish upgrade causality.'],tabs};
}

const dbUrl=Deno.env.get('SUPABASE_URL');
const dbKey=Deno.env.get('SUPABASE_SERVICE_ROLE_KEY');
const exportToken=Deno.env.get('TELEMETRY_EXPORT_TOKEN')||'';
async function secretMatches(candidate) {
  if(exportToken.length<32||candidate.length>256)return false;
  const enc=new TextEncoder();
  const [a,b]=await Promise.all([exportToken,candidate].map(s=>crypto.subtle.digest('SHA-256',enc.encode(s))));
  const aa=new Uint8Array(a),bb=new Uint8Array(b);let different=0;for(let i=0;i<aa.length;i++)different|=aa[i]^bb[i];return different===0;
}
Deno.serve(async request=>{
  const headers={'content-type':'application/json','cache-control':'no-store'};
  if(request.method!=='POST')return new Response('{"error":"method_not_allowed"}',{status:405,headers});
  if(!await secretMatches(request.headers.get('x-styx-export-token')||''))return new Response('{"error":"unauthorized"}',{status:401,headers});
  try{
    const kind=Deno.env.get('TELEMETRY_RUN_KIND')||'human';
    const limit=Math.min(Math.max(Number(Deno.env.get('TELEMETRY_RUN_LIMIT')||500),1),1000);
    const days=Math.min(Math.max(Number(Deno.env.get('TELEMETRY_LOOKBACK_DAYS')||90),1),365);
    const response=await fetch(dbUrl+'/rest/v1/rpc/telemetry_dashboard',{
      method:'POST',headers:{'content-type':'application/json',apikey:dbKey,authorization:'Bearer '+dbKey},
      body:JSON.stringify({p_kind:kind,p_days:days,p_limit:limit,p_build:Deno.env.get('TELEMETRY_BUILD_VERSION')||null,p_map:Deno.env.get('TELEMETRY_MAP_ID')||null,p_character:Deno.env.get('TELEMETRY_CHARACTER_ID')||null}),signal:AbortSignal.timeout(45000)});
    if(!response.ok)throw new Error('read_failed');
    const data=await response.json();
    const workbook=buildWorkbook(data.summaries,{runKind:kind,lookbackDays:days,runLimit:limit,mode:'live'});
    return new Response(JSON.stringify(workbook),{status:200,headers});
  }catch{return new Response('{"error":"temporarily_unavailable"}',{status:503,headers});}
});
