import { buildWorkbook } from '../../../core/analytics.mjs';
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
