-- Add the existing client outcome without changing schema_version or old rows.
begin;
do $migration$
declare
 definition text;
 old_guard text = $guard$p#>>'{run,outcome}' not in ('victory','defeat')$guard$;
 new_guard text = $guard$p#>>'{run,outcome}' not in ('victory','defeat','retreated')$guard$;
begin
 select pg_get_functiondef('public.telemetry_ingest(jsonb,text,jsonb)'::regprocedure) into definition;
 if position(old_guard in definition)>0 then
   -- Preserve the installed transaction, quotas, security, owner and permissions.
   execute replace(definition,old_guard,new_guard);
 elsif position(new_guard in definition)=0 then
   raise exception 'Unexpected telemetry_ingest outcome guard; no migration applied';
 end if;
end $migration$;
alter table telemetry.runs drop constraint if exists runs_outcome_check;
alter table telemetry.runs add constraint runs_outcome_check check(outcome in ('victory','defeat','retreated'));
commit;
