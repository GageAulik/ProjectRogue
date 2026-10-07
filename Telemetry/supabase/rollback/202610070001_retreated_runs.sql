-- Optional rollback, only before any retreat report has been stored.
-- Fails closed instead of deleting, relabelling or losing existing retreat data.
begin;
do $rollback$
declare
 definition text;
 old_guard text = $guard$p#>>'{run,outcome}' not in ('victory','defeat')$guard$;
 new_guard text = $guard$p#>>'{run,outcome}' not in ('victory','defeat','retreated')$guard$;
begin
 lock table telemetry.runs in access exclusive mode;
 if exists(select 1 from telemetry.runs where outcome='retreated') then
   raise exception 'Retreat reports exist; retain the migration to preserve them';
 end if;
 select pg_get_functiondef('public.telemetry_ingest(jsonb,text,jsonb)'::regprocedure) into definition;
 if position(new_guard in definition)>0 then execute replace(definition,new_guard,old_guard);
 elsif position(old_guard in definition)=0 then raise exception 'Unexpected outcome guard';
 end if;
end $rollback$;
alter table telemetry.runs drop constraint if exists runs_outcome_check;
alter table telemetry.runs add constraint runs_outcome_check check(outcome in ('victory','defeat'));
commit;
