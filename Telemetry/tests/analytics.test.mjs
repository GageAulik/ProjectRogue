import test from 'node:test';
import assert from 'node:assert/strict';
import {fixture} from '../fixtures/make-fixture.mjs';
import {buildWorkbook,summarizeReport,TAB_TITLES} from '../core/analytics.mjs';
const received='2026-10-06T12:01:00Z',options={mode:'demo',generatedAt:'2026-10-06T12:05:00Z'};
test('seven bounded tables preserve numeric cells and isolate synthetic cohorts',()=>{const reports=[fixture(1),fixture(2),fixture(3,'simulation')];const book=buildWorkbook(reports.map(p=>summarizeReport(p,received,null)),options);assert.deepEqual(book.tabs.map(t=>t.title),TAB_TITLES);assert.equal(book.tabs[4].rows.length,2);const health=book.tabs[6];assert.equal(health.rows.find(r=>r[0]==='Selected runs')[1],2);assert.equal(typeof book.tabs[0].rows[0][5],'number');assert.equal(book.tabs[1].rows[0][13],null);assert.equal(book.tabs[1].rows[0][15],null);assert.equal(book.tabs[2].rows.reduce((n,r)=>n+r[7],0),4);});
test('offered choices are not selections; adjacent complete windows pair without invented active time',()=>{const s=summarizeReport(fixture(),received,null);assert.equal(s.selections.length,2);assert.equal(s.selections[0].source,'Power.MoonScythe');assert.equal(s.selections[0].before_seconds,30);assert.equal(s.selections[0].after_seconds,30);assert.equal(s.sources[0].active_seconds,null);assert.equal(s.sources[0].casts,null);});
test('snapshot isolation and empty workbook produce genuine blank metrics',()=>{const p=fixture();const s=summarizeReport(p,received,null);assert.equal(s.machine.cpu,'Synthetic CPU');const book=buildWorkbook([],options);assert.equal(book.tabs[0].rows.length,0);assert.equal(book.tabs[4].rows.length,0);assert.equal(book.tabs[6].rows.find(r=>r[0]==='Selected runs')[1],0);});
test('retreats are separately counted and excluded from victory/defeat rate denominators',()=>{
  const rows=['victory','defeat','retreated'].map((outcome,i)=>{const p=fixture(i+1);p.build_version='same-build';p.run.outcome=outcome;return summarizeReport(p,received,null);});
  const book=buildWorkbook(rows,options);
  for(const title of ['Overview','Weapons & Powers','Upgrades & Evolutions','Gear & Talents']){
    const tab=book.tabs.find(t=>t.title===title),row=tab.rows[0],rateColumn=tab.headers.findIndex(h=>h.startsWith('Victory rate'));
    assert.equal(row[rateColumn],0.5,title);assert.equal(row[tab.headers.indexOf('Defeats')],1,title);assert.equal(row[tab.headers.indexOf('Retreated')],1,title);assert.equal(row[tab.headers.indexOf('Victory/defeat samples')],2,title);
  }
  const explorer=book.tabs.find(t=>t.title==='Run Explorer');assert.ok(explorer.rows.some(r=>r[explorer.headers.indexOf('Outcome')]==='retreated'));
  for(const t of book.tabs)for(const r of t.rows)assert.equal(r.length,t.headers.length,t.title);
});
test('retreat-only cohorts and patch comparisons have unavailable victory rates',()=>{
  const rows=[1,2].map(i=>{const p=fixture(i);p.run.outcome='retreated';return summarizeReport(p,received,null);});
  const book=buildWorkbook(rows,options),overview=book.tabs.find(t=>t.title==='Overview'),patch=book.tabs.find(t=>t.title==='Patch Comparison');
  assert.ok(overview.rows.every(r=>r[overview.headers.indexOf('Victory rate (victory/defeat only)')]===null));
  assert.equal(patch.rows.length,1);assert.equal(patch.rows[0][patch.headers.indexOf('Earlier victory rate (victory/defeat only)')],null);assert.equal(patch.rows[0][patch.headers.indexOf('Later victory rate (victory/defeat only)')],null);assert.equal(patch.rows[0][patch.headers.indexOf('Victory rate difference')],null);
});
