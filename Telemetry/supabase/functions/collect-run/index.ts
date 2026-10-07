import { createCollector } from '../../../core/collector.mjs';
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
