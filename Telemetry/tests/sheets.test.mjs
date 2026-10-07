import test from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';
import {buildWorkbook} from '../core/analytics.mjs';
const source=await readFile(new URL('../apps-script/SheetsRefresh.gs',import.meta.url),'utf8');
function runtime(book,responseCode=200){
  const properties=new Map([['TELEMETRY_EXPORT_TOKEN','private-test-only-token'],['TELEMETRY_PROJECT_URL','https://exampleproject.supabase.co'],['TELEMETRY_SHEET_ID','fixture-sheet']]);
  const publications=[];let released=false;
  const context={PropertiesService:{getScriptProperties:()=>({getProperty:k=>properties.get(k),setProperty:(k,v)=>properties.set(k,v),deleteProperty:k=>properties.delete(k)})},LockService:{getScriptLock:()=>({tryLock:()=>true,releaseLock:()=>{released=true;}})},SpreadsheetApp:{openById:()=>({getSheetByName:title=>({getMaxRows:()=>1002,getMaxColumns:()=>40,setFrozenRows:()=>{},getSheetId:()=>book.tabs.findIndex(t=>t.title===title)})})},ScriptApp:{getOAuthToken:()=> 'server-only-oauth'},UrlFetchApp:{fetch:(url,options)=>{if(url.includes('dashboard-data'))return{getResponseCode:()=>responseCode,getContentText:()=>JSON.stringify(book)};publications.push(JSON.parse(options.payload));return{getResponseCode:()=>200};}},Date,JSON,Array,String,Number,Error,encodeURIComponent};
  vm.createContext(context);vm.runInContext(source,context);return {context,publications,properties,released:()=>released};
}
test('Google writer atomically replaces seven tab ranges with numeric and literal string cells',()=>{
  const book=buildWorkbook([]);book.tabs[0].rows=[['=IMPORTXML("https://bad.invalid")',12.5,null]];
  const r=runtime(book);r.context.refreshStyxWorkbook();
  assert.equal(r.publications.length,1);assert.equal(r.publications[0].requests.length,7);
  const values=r.publications[0].requests[0].updateCells.rows[1].values;
  assert.equal(values[0].userEnteredValue.stringValue,book.tabs[0].rows[0][0]);assert.equal(values[1].userEnteredValue.numberValue,12.5);assert.deepEqual(values[2],{});
  assert.equal(r.publications[0].requests[0].updateCells.fields,'userEnteredValue');assert.equal(r.publications[0].requests[0].updateCells.range.endRowIndex,1002);
  assert.ok(r.properties.get('TELEMETRY_LAST_SUCCESS'));assert.equal(r.released(),true);
});
test('failed private export leaves published workbook untouched and records failure',()=>{const r=runtime(buildWorkbook([]),503);assert.throws(()=>r.context.refreshStyxWorkbook(),/unavailable/);assert.equal(r.publications.length,0);assert.equal(r.properties.has('TELEMETRY_LAST_SUCCESS'),false);assert.ok(r.properties.get('TELEMETRY_LAST_ERROR'));assert.equal(r.released(),true);});
test('setup-pending fixture is never treated as a live export',()=>{const r=runtime(buildWorkbook([],{mode:'setup_pending'}));assert.throws(()=>r.context.refreshStyxWorkbook(),/Invalid dashboard/);assert.equal(r.publications.length,0);});
