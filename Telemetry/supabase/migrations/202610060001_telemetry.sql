-- Private schema is deliberately not added to Supabase exposed schemas.
create schema if not exists telemetry;
revoke all on schema telemetry from public, anon, authenticated;
create table telemetry.installations (
  installation_id uuid primary key,
  first_seen timestamptz not null default now(), last_seen timestamptz not null default now(),
  latest_machine jsonb not null, accepted_runs bigint not null default 0
);
create table telemetry.runs (
  installation_id uuid not null references telemetry.installations,
  run_id uuid not null, report_id uuid not null, digest text not null check(digest ~ '^[a-f0-9]{64}$'),
  received_at timestamptz not null default now(), schema_version int not null check(schema_version=1),
  build_version text not null, source_commit text, run_kind text not null check(run_kind in ('human','development','simulation')),
  map_id text not null, character_id text not null, difficulty jsonb not null,
  outcome text not null check(outcome in ('victory','defeat')),
  completed_utc timestamptz not null, duration_seconds double precision not null check(duration_seconds between 0 and 86400),
  level bigint, kills bigint, damage double precision, damage_taken double precision, healing double precision,
  character_level_before bigint, character_level_after bigint,
  machine jsonb not null, capture jsonb not null default '{}',
  payload jsonb not null, summary jsonb not null, payload_bytes int not null,
  primary key(installation_id,run_id)
);
create index runs_receipt on telemetry.runs(received_at desc);
create index runs_cohort on telemetry.runs(run_kind,build_version,map_id,character_id,received_at desc);
create table telemetry.builds (
  installation_id uuid not null,run_id uuid not null,phase text not null check(phase in ('initial','final')),
  stats jsonb not null, equipment jsonb not null, talents jsonb not null, powers jsonb not null,
  primary key(installation_id,run_id,phase), foreign key(installation_id,run_id) references telemetry.runs on delete cascade
);
create table telemetry.events (
  installation_id uuid not null,run_id uuid not null,seq int not null,time_seconds double precision not null,kind text not null,data jsonb not null,
  primary key(installation_id,run_id,seq),foreign key(installation_id,run_id) references telemetry.runs on delete cascade
);
create table telemetry.build_entries (
  installation_id uuid not null,run_id uuid not null,phase text not null,kind text not null,ordinal int not null,
  stable_id text,rank int,rarity text,details jsonb not null,
  primary key(installation_id,run_id,phase,kind,ordinal),foreign key(installation_id,run_id) references telemetry.runs on delete cascade
);
create table telemetry.loot (
  installation_id uuid not null,run_id uuid not null,ordinal int not null,base_id text,named_id text,item_level int,rarity text,details jsonb not null,
  primary key(installation_id,run_id,ordinal),foreign key(installation_id,run_id) references telemetry.runs on delete cascade
);
create index events_kind on telemetry.events(kind);
create table telemetry.combat_windows (
  installation_id uuid not null,run_id uuid not null,seq int not null,
  start_seconds double precision not null,end_seconds double precision not null,source_id text not null,
  damage double precision not null,hits bigint not null,shield_damage double precision,overkill double precision,
  critical_hits bigint,casts bigint,active_seconds double precision,build_revision int,
  damage_by_type jsonb,damage_by_target jsonb,damage_by_delivery jsonb,
  primary key(installation_id,run_id,seq),foreign key(installation_id,run_id) references telemetry.runs on delete cascade
);
create index windows_source on telemetry.combat_windows(source_id);
create table telemetry.healing_sources (
  installation_id uuid not null,run_id uuid not null,ordinal int not null,source_id text not null,life double precision not null,applications bigint not null,
  primary key(installation_id,run_id,ordinal),foreign key(installation_id,run_id) references telemetry.runs on delete cascade
);
create table telemetry.boss_engagements (
  installation_id uuid not null,run_id uuid not null,ordinal int not null,enemy_id text not null,instance_id bigint not null,
  first_hit_seconds double precision not null,defeated_seconds double precision,duration_seconds double precision,
  primary key(installation_id,run_id,ordinal),foreign key(installation_id,run_id) references telemetry.runs on delete cascade
);
create table telemetry.quotas (key text primary key,bucket timestamptz not null,count bigint not null default 0,bytes bigint not null default 0);
create table telemetry.export_state (id boolean primary key default true check(id),lease_until timestamptz,last_success timestamptz,last_error text,exported_runs int,token uuid);
insert into telemetry.export_state(id) values(true);
-- No client SELECT/INSERT/UPDATE/DELETE policies: all app access fails closed.
do $$ declare t record; begin for t in select tablename from pg_tables where schemaname='telemetry' loop
 execute format('alter table telemetry.%I enable row level security',t.tablename);
 execute format('revoke all on telemetry.%I from public, anon, authenticated',t.tablename);
end loop; end $$;
revoke all on all sequences in schema telemetry from public,anon,authenticated;
alter default privileges in schema telemetry revoke all on tables from public,anon,authenticated;
alter default privileges in schema telemetry revoke all on functions from public,anon,authenticated;

create or replace function public.telemetry_reserve_request() returns boolean
language plpgsql security definer set search_path='' as $$
declare n bigint; begin
  -- One fixed row bounds attacker-controlled quota cardinality. Invalid bodies count too.
  insert into telemetry.quotas(key,bucket,count) values('requests_minute',date_trunc('minute',now()),1)
  on conflict(key) do update set bucket=excluded.bucket,count=case when telemetry.quotas.bucket=excluded.bucket then telemetry.quotas.count+1 else 1 end returning count into n;
  return n<=240;
end $$;
revoke all on function public.telemetry_reserve_request() from public,anon,authenticated;
grant execute on function public.telemetry_reserve_request() to service_role;

create or replace function public.telemetry_ingest(p jsonb,p_digest text,p_summary jsonb) returns jsonb
language plpgsql security definer set search_path='' as $$
declare i uuid; r uuid; existing_digest text; size_bytes int; item jsonb; n bigint; used_bytes bigint; phase_name text; category text;
begin
  if p->>'schema_version'<>'1' or p#>>'{consent,enabled}'<>'true' or p#>>'{consent,version}'<>'1'
    or p#>>'{run,outcome}' not in ('victory','defeat') or p->>'run_kind' not in ('human','development','simulation')
    or p_digest !~ '^[a-f0-9]{64}$' then raise exception 'invalid_report'; end if;
  if p->'machine' is null or p->'run' is null or p_summary is null then raise exception 'invalid_report'; end if;
  i=(p#>>'{machine,installation_id}')::uuid; r=(p#>>'{run,run_id}')::uuid;
  size_bytes=octet_length(p::text);
  -- jsonb spaces can be larger than the canonical 4MiB wire representation.
  if size_bytes>6291456 or octet_length(p_summary::text)>262144
    or jsonb_array_length(p->'events')>2048 or jsonb_array_length(p->'combat_windows')>4096
    or jsonb_array_length(p->'healing')>256 or jsonb_array_length(p->'boss_engagements')>128 then raise exception 'invalid_report'; end if;
  -- Serialize one run's retries. The full function is one transaction, including children.
  perform pg_advisory_xact_lock(hashtextextended(i::text||r::text,0));
  select digest into existing_digest from telemetry.runs where installation_id=i and run_id=r;
  if found then return jsonb_build_object('status',case when existing_digest=p_digest then 'duplicate' else 'conflict' end); end if;
  -- The daily global row is also the serialization lock for atomic storage quotas.
  insert into telemetry.quotas(key,bucket,count,bytes) values('ingest_day',date_trunc('day',now()),0,0) on conflict do nothing;
  select count,bytes into n,used_bytes from telemetry.quotas where key='ingest_day' for update;
  if (select bucket from telemetry.quotas where key='ingest_day')<>date_trunc('day',now()) then
    update telemetry.quotas set bucket=date_trunc('day',now()),count=0,bytes=0 where key='ingest_day'; n=0;used_bytes=0;
  end if;
  if n>=5000 or used_bytes+size_bytes>16777216 then return '{"status":"quota"}'::jsonb; end if;
  if (select count(*) from telemetry.runs where installation_id=i and received_at>now()-interval '1 hour')>=120 then return '{"status":"quota"}'::jsonb; end if;
  insert into telemetry.quotas(key,bucket,count,bytes) values('storage_total',now(),0,0) on conflict do nothing;
  select bytes into used_bytes from telemetry.quotas where key='storage_total' for update;
  -- Free-plan guard: raw JSON budget leaves room for normalized rows and indexes.
  if used_bytes+size_bytes>67108864 or pg_database_size(current_database())>367001600 then return '{"status":"quota"}'::jsonb; end if;
  insert into telemetry.installations(installation_id,latest_machine,accepted_runs) values(i,p->'machine',1)
    on conflict(installation_id) do update set last_seen=now(),latest_machine=excluded.latest_machine,accepted_runs=telemetry.installations.accepted_runs+1;
  insert into telemetry.runs(installation_id,run_id,report_id,digest,schema_version,build_version,source_commit,run_kind,map_id,character_id,difficulty,outcome,completed_utc,duration_seconds,level,kills,damage,damage_taken,healing,character_level_before,character_level_after,machine,capture,payload,summary,payload_bytes)
  values(i,r,(p->>'report_id')::uuid,p_digest,1,p->>'build_version',p->>'source_commit',p->>'run_kind',p#>>'{run,map_id}',p#>>'{run,character_id}',p#>'{run,difficulty}',p#>>'{run,outcome}',(p#>>'{run,completed_utc}')::timestamptz,(p#>>'{run,duration_seconds}')::double precision,(p#>>'{run,level}')::bigint,(p#>>'{run,kills}')::bigint,(p#>>'{run,damage}')::double precision,(p#>>'{run,damage_taken}')::double precision,(p#>>'{run,healing}')::double precision,(p#>>'{run,character_level_before}')::bigint,(p#>>'{run,character_level_after}')::bigint,p->'machine',coalesce(p->'capture','{}'),p,p_summary||jsonb_build_object('received_at',now()),size_bytes);
  insert into telemetry.builds select i,r,phase,b->'stats',b->'equipment',b->'talents',b->'powers' from (values('initial',p->'initial_build'),('final',p->'final_build')) as v(phase,b);
  foreach phase_name in array array['initial','final'] loop
    foreach category in array array['equipment','talents','powers'] loop
      insert into telemetry.build_entries select i,r,phase_name,category,ordinal::int,coalesce(x->>'id',nullif(x->>'named_id',''),nullif(x->>'base_id',''),x->>'item_id'),coalesce((x->>'rank')::int,(x->>'item_level')::int),x->>'rarity',x from jsonb_array_elements(p->(phase_name||'_build')->category) with ordinality as a(x,ordinal);
    end loop;
  end loop;
  insert into telemetry.loot select i,r,ordinal::int,x->>'base_id',x->>'named_id',(x->>'item_level')::int,x->>'rarity',x from jsonb_array_elements(coalesce(p->'loot','[]')) with ordinality as a(x,ordinal);
  insert into telemetry.events select i,r,(x->>'seq')::int,(x->>'time_seconds')::double precision,x->>'kind',x->'data' from jsonb_array_elements(p->'events') x;
  insert into telemetry.combat_windows select i,r,(x->>'seq')::int,(x->>'start_seconds')::double precision,(x->>'end_seconds')::double precision,x->>'source_id',(x->>'damage')::double precision,(x->>'hits')::bigint,(x->>'shield_damage')::double precision,(x->>'overkill')::double precision,(x->>'critical_hits')::bigint,(x->>'casts')::bigint,(x->>'active_seconds')::double precision,(x->>'build_revision')::int,x->'damage_by_type',x->'damage_by_target',x->'damage_by_delivery' from jsonb_array_elements(p->'combat_windows') x;
  insert into telemetry.healing_sources select i,r,ordinal::int,x->>'source_id',(x->>'life')::double precision,(x->>'applications')::bigint from jsonb_array_elements(p->'healing') with ordinality as a(x,ordinal);
  insert into telemetry.boss_engagements select i,r,ordinal::int,x->>'enemy_id',(x->>'instance_id')::bigint,(x->>'first_hit_seconds')::double precision,(x->>'defeated_seconds')::double precision,(x->>'duration_seconds')::double precision from jsonb_array_elements(p->'boss_engagements') with ordinality as a(x,ordinal);
  update telemetry.quotas set count=count+1,bytes=bytes+size_bytes where key in ('ingest_day','storage_total');
  return '{"status":"accepted"}'::jsonb;
end $$;
revoke all on function public.telemetry_ingest(jsonb,text,jsonb) from public,anon,authenticated;
grant execute on function public.telemetry_ingest(jsonb,text,jsonb) to service_role;

create or replace function public.telemetry_dashboard(p_kind text default 'human',p_days int default 90,p_limit int default 500,p_build text default null,p_map text default null,p_character text default null) returns jsonb
language sql stable security definer set search_path='' as $$
  select jsonb_build_object('summaries',coalesce(jsonb_agg(summary order by received_at desc,run_id),'[]'::jsonb),'selected',count(*)) from (
    select summary,received_at,run_id from telemetry.runs where run_kind=p_kind and received_at>=now()-make_interval(days=>least(greatest(p_days,1),365))
      and (p_build is null or build_version=p_build) and (p_map is null or map_id=p_map) and (p_character is null or character_id=p_character)
    order by received_at desc,run_id limit least(greatest(p_limit,1),1000)
  ) bounded;
$$;
revoke all on function public.telemetry_dashboard(text,int,int,text,text,text) from public,anon,authenticated;
grant execute on function public.telemetry_dashboard(text,int,int,text,text,text) to service_role;

create or replace function public.telemetry_export_lease(p_token uuid,p_finish boolean default false,p_error text default null,p_runs int default null) returns boolean
language plpgsql security definer set search_path='' as $$ begin
  if p_finish then
    update telemetry.export_state set lease_until=null,last_success=case when p_error is null then now() else last_success end,last_error=left(p_error,128),exported_runs=coalesce(p_runs,exported_runs),token=null where id and token=p_token;
    return found;
  end if;
  update telemetry.export_state set lease_until=now()+interval '4 minutes',token=p_token where id and (lease_until is null or lease_until<now());
  return found;
end $$;
revoke all on function public.telemetry_export_lease(uuid,boolean,text,int) from public,anon,authenticated;
grant execute on function public.telemetry_export_lease(uuid,boolean,text,int) to service_role;
