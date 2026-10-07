-- Production verification: metadata SELECT only; no report inserts or changes.
with ingest as (
  select pg_get_functiondef('public.telemetry_ingest(jsonb,text,jsonb)'::regprocedure) as definition
), outcome_constraint as (
  select pg_get_constraintdef(oid) as definition, convalidated
  from pg_constraint where conrelid='telemetry.runs'::regclass
    and conname='runs_outcome_check' and contype='c'
), checks as (
  select 'Ingest guard accepts victory, defeat and retreated' as check_name,
    position($guard$p#>>'{run,outcome}' not in ('victory','defeat','retreated')$guard$ in definition)>0 as passed,
    'Installed function inspected; ingestion was not called.' as detail
  from ingest
  union all
  select 'Run constraint retains all three outcomes and is validated',
    coalesce((select convalidated and position('''victory''' in definition)>0
      and position('''defeat''' in definition)>0 and position('''retreated''' in definition)>0
      from outcome_constraint),false),
    coalesce((select definition from outcome_constraint),'Missing runs_outcome_check')
  union all
  select 'Anonymous and authenticated roles cannot execute telemetry RPCs',
    not exists(select 1 from pg_proc p join pg_namespace n on n.oid=p.pronamespace
      cross join (values('anon'),('authenticated')) roles(role_name)
      where n.nspname='public' and p.proname like 'telemetry\_%' escape '\'
        and has_function_privilege(roles.role_name,p.oid,'EXECUTE')),
    'Checks effective grants, including grants inherited through PUBLIC.'
  union all
  select 'Anonymous and authenticated roles cannot use the private schema',
    not has_schema_privilege('anon','telemetry','USAGE')
      and not has_schema_privilege('authenticated','telemetry','USAGE'),
    'No private schema access for either game-facing role.'
  union all
  select 'Private tables keep RLS and have no client read/write grants',
    not exists(select 1 from pg_class c join pg_namespace n on n.oid=c.relnamespace
      cross join (values('anon'),('authenticated')) roles(role_name)
      where n.nspname='telemetry' and c.relkind in ('r','p')
        and (not c.relrowsecurity or has_table_privilege(roles.role_name,c.oid,
          'SELECT,INSERT,UPDATE,DELETE,TRUNCATE,REFERENCES,TRIGGER'))),
    'Metadata-only permission inspection; no report content is returned.'
  union all
  select 'Server role retains ingest and dashboard execution',
    has_function_privilege('service_role','public.telemetry_ingest(jsonb,text,jsonb)','EXECUTE')
      and has_function_privilege('service_role','public.telemetry_dashboard(text,integer,integer,text,text,text)','EXECUTE'),
    'Required for the collector and private export server calls.'
)
select check_name,passed,detail from checks order by check_name;
