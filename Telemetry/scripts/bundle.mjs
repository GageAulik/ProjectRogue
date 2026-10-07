import {readFile,mkdir,writeFile} from 'node:fs/promises';
const root=new URL('../',import.meta.url);
const clean=s=>s.replace(/^import .*;\r?\n/gm,'').replace(/^export /gm,'');
const read=async path=>clean(await readFile(new URL(path,root),'utf8'));
await mkdir(new URL('dist/',root),{recursive:true});
const analytics=await read('core/analytics.mjs');
// Collector needs summarizeReport and its helpers, never workbook construction.
const summaryAnalytics=analytics.slice(0,analytics.indexOf('\nfunction table('));
if(!summaryAnalytics.includes('function summarizeReport'))throw new Error('Summary boundary missing');
await writeFile(new URL('dist/collector-index.ts',root),'// GENERATED: node scripts/bundle.mjs; edit core sources, not this file.\n'+await read('core/contract.mjs')+'\n'+summaryAnalytics+'\n'+await read('core/collector.mjs')+'\n'+await read('supabase/functions/collect-run/index.ts'));
await writeFile(new URL('dist/dashboard-index.ts',root),'// GENERATED: node scripts/bundle.mjs; edit core sources, not this file.\n'+analytics+'\n'+await read('supabase/functions/dashboard-data/index.ts'));
