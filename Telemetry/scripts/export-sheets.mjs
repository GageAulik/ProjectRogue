// Optional server-side diagnostic export; the live writer is Apps Script.
import {mkdir,writeFile} from 'node:fs/promises';
const url=process.env.SUPABASE_URL,token=process.env.TELEMETRY_EXPORT_TOKEN;
if(!url||!token)throw new Error('Set server-only SUPABASE_URL and TELEMETRY_EXPORT_TOKEN.');
const response=await fetch(url+'/functions/v1/dashboard-data',{method:'POST',headers:{'x-styx-export-token':token,'content-type':'application/json'},body:'{}',signal:AbortSignal.timeout(60000)});
if(!response.ok)throw new Error('Dashboard unavailable: '+response.status);
const data=await response.json();if(data.schema_version!==1||data.mode!=='live')throw new Error('Invalid dashboard response');
await mkdir(new URL('../output/',import.meta.url),{recursive:true});
await writeFile(new URL('../output/latest-workbook.json',import.meta.url),JSON.stringify(data,null,2));
console.log('Saved output/latest-workbook.json');
