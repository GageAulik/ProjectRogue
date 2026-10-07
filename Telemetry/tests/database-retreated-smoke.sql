-- Retreat outcome smoke after 202610070001 migration; every fixture write rolls back.
begin;
do $test$
declare
 p jsonb='{"schema_version":1,"report_id":"00000000-0000-4000-8000-000000007101","build_version":"smoke","source_commit":null,"run_kind":"simulation","consent":{"enabled":true,"version":1},"machine":{"installation_id":"00000000-0000-4000-8000-000000007199"},"run":{"run_id":"00000000-0000-4000-8000-000000007101","map_id":"Fixture","character_id":"Fixture","difficulty":[],"outcome":"retreated","completed_utc":"2026-10-06T12:00:00Z","duration_seconds":120,"damage":720},"initial_build":{"stats":{},"equipment":[],"talents":[],"powers":[]},"final_build":{"stats":{},"equipment":[],"talents":[],"powers":[]},"events":[{"seq":0,"time_seconds":1,"kind":"fixture","data":{}}],"healing":[],"boss_engagements":[],"loot":[]}'::jsonb;
 p2 jsonb; result jsonb; failed boolean=false;
 i uuid='00000000-0000-4000-8000-000000007199';
 r uuid='00000000-0000-4000-8000-000000007101';
begin
 if has_schema_privilege('anon','telemetry','USAGE')
 or has_function_privilege('anon','public.telemetry_ingest(jsonb,text,jsonb)','execute')
 or has_function_privilege('authenticated','public.telemetry_dashboard(text,integer,integer,text,text,text)','execute') then raise exception 'Client role access leak'; end if;
 p=p||jsonb_build_object('combat_windows',(select jsonb_agg(jsonb_build_object('seq',s,'start_seconds',s*5,'end_seconds',s*5+5,'source_id','Power.Fixture','damage',30,'hits',3)) from generate_series(0,23) s));
 result=public.telemetry_ingest(p,repeat('a',64),'{}');
 if result->>'status'<>'accepted' then raise exception 'Accept failed: %',result; end if;
 result=public.telemetry_ingest(p,repeat('a',64),'{}');
 if result->>'status'<>'duplicate' then raise exception 'Duplicate failed'; end if;
 result=public.telemetry_ingest(jsonb_set(p,'{run,damage}','999'),repeat('b',64),'{}');
 if result->>'status'<>'conflict' then raise exception 'Conflict failed'; end if;
 if (select outcome from telemetry.runs where installation_id=i and run_id=r)<>'retreated' then raise exception 'Retreat outcome was changed'; end if;
 if (select damage from telemetry.runs where installation_id=i and run_id=r)<>720 then raise exception 'Original overwritten'; end if;
 if (select count(*) from telemetry.events where installation_id=i and run_id=r)<>1
 or (select count(*) from telemetry.combat_windows where installation_id=i and run_id=r)<>24
 or (select count(*) from telemetry.builds where installation_id=i and run_id=r)<>2 then raise exception 'Normalization failed'; end if;
 p2=jsonb_set(p,'{run,run_id}','"00000000-0000-4000-8000-000000007102"');
 p2=jsonb_set(p2,'{combat_windows,1,seq}','0');
 begin perform public.telemetry_ingest(p2,repeat('c',64),'{}'); exception when unique_violation then failed=true; end;
 if not failed then raise exception 'Expected child insert failure'; end if;
 if exists(select 1 from telemetry.runs where installation_id=i and run_id=(p2#>>'{run,run_id}')::uuid) then raise exception 'Partial run survived'; end if;
 raise notice 'PASS: retreat acceptance and distinct outcome, role denial, duplicate, conflict, normalized rows, rollback';
end $test$;
rollback;
