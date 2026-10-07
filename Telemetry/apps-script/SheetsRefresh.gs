/* SERVER ONLY. Attach to the private analytics workbook or a standalone Apps
 * Script project. Store secrets in Project Settings > Script Properties:
 * TELEMETRY_EXPORT_TOKEN, TELEMETRY_SHEET_ID, TELEMETRY_PROJECT_URL.
 * No script deployment as a public web app is needed.
 */
var STYX_TABS = ['Overview','Weapons & Powers','Upgrades & Evolutions','Gear & Talents','Run Explorer','Patch Comparison','Data Health'];
function installStyxRefresh() {
  // Re-running setup replaces only this project's own matching refresh trigger.
  var p=PropertiesService.getScriptProperties();
  ['TELEMETRY_EXPORT_TOKEN','TELEMETRY_SHEET_ID','TELEMETRY_PROJECT_URL'].forEach(function(k){if(!p.getProperty(k))throw new Error('Missing Script Property: '+k);});
  refreshStyxWorkbook();
  ScriptApp.getProjectTriggers().forEach(function(t){if(t.getHandlerFunction()==='refreshStyxWorkbook')ScriptApp.deleteTrigger(t);});
  ScriptApp.newTrigger('refreshStyxWorkbook').timeBased().everyMinutes(5).create();
}
function refreshStyxWorkbook() {
  var lock=LockService.getScriptLock();if(!lock.tryLock(1000))return;
  try {
    var p=PropertiesService.getScriptProperties();
    var url=p.getProperty('TELEMETRY_PROJECT_URL');
    if(!/^https:\/\/[a-z0-9]+\.supabase\.co$/.test(url||''))throw new Error('Invalid project URL');
    var response=UrlFetchApp.fetch(url+'/functions/v1/dashboard-data',{
      method:'post',contentType:'application/json',payload:'{}',muteHttpExceptions:true,
      headers:{'x-styx-export-token':p.getProperty('TELEMETRY_EXPORT_TOKEN')}});
    if(response.getResponseCode()!==200)throw new Error('Telemetry export unavailable ('+response.getResponseCode()+')');
    var book=JSON.parse(response.getContentText());
    if(book.schema_version!==1||book.mode!=='live'||!Array.isArray(book.tabs)||book.tabs.length!==7)throw new Error('Invalid dashboard response');
    var sheetId=p.getProperty('TELEMETRY_SHEET_ID'),ss=SpreadsheetApp.openById(sheetId),requests=[];
    book.tabs.forEach(function(tab,index){
      if(tab.title!==STYX_TABS[index]||tab.headers.length>40||tab.rows.length>1000)throw new Error('Invalid table bounds');
      var sh=ss.getSheetByName(tab.title)||ss.insertSheet(tab.title);
      if(sh.getMaxRows()<1002)sh.insertRowsAfter(sh.getMaxRows(),1002-sh.getMaxRows());
      if(sh.getMaxColumns()<40)sh.insertColumnsAfter(sh.getMaxColumns(),40-sh.getMaxColumns());
      sh.setFrozenRows(1);
      var values=[tab.headers].concat(tab.rows).map(function(row){return {values:row.map(function(v){
        if(v===null||v===undefined)return {};
        if(typeof v==='number'){if(!Number.isFinite(v))throw new Error('Invalid numeric cell');return {userEnteredValue:{numberValue:v}};}
        if(typeof v==='boolean')return {userEnteredValue:{boolValue:v}};
        // Explicit stringValue prevents formula injection from all client text.
        return {userEnteredValue:{stringValue:String(v).slice(0,4096)}};
      })};});
      // Atomic replace clears stale cells inside the dedicated managed range.
      requests.push({updateCells:{range:{sheetId:sh.getSheetId(),startRowIndex:0,endRowIndex:1002,startColumnIndex:0,endColumnIndex:40},rows:values,fields:'userEnteredValue'}});
    });
    var result=UrlFetchApp.fetch('https://sheets.googleapis.com/v4/spreadsheets/'+encodeURIComponent(sheetId)+':batchUpdate',{
      method:'post',contentType:'application/json',payload:JSON.stringify({requests:requests}),muteHttpExceptions:true,
      headers:{Authorization:'Bearer '+ScriptApp.getOAuthToken()}});
    if(result.getResponseCode()!==200)throw new Error('Sheets publication failed ('+result.getResponseCode()+')');
    p.setProperty('TELEMETRY_LAST_SUCCESS',book.generated_at);
    p.deleteProperty('TELEMETRY_LAST_ERROR');
  } catch(error) {
    PropertiesService.getScriptProperties().setProperty('TELEMETRY_LAST_ERROR',new Date().toISOString()+': '+String(error.message).slice(0,180));
    throw error;
  } finally {lock.releaseLock();}
}
