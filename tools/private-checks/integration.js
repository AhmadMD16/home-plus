/* Must run only against mock webOS. */
const {startService}=require('../../test/helpers');
const fs=require('node:fs'),path=require('node:path'),os=require('node:os'),assert=require('node:assert/strict');
(async()=>{
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'hp-privacy-')),log=path.join(dir,'requests.log');
 let srv;
 try{
  fs.writeFileSync(path.join(dir,'apps.txt'),'netflix|Netflix,youtube.leanback.v4|YouTube');
  srv=await startService(dir,{HOMEPLUS_PREVIEW_LUNA_LOG:log});
  for(const [method,route] of [['POST','/api/backup'],['GET','/api/youtube/channels']])
    assert.equal((await srv.call(method,route,{auth:false,body:method==='POST'?{operation:'export'}:undefined})).status,403);
  const city={enabled:true,latitude:57.78,longitude:14.16,name:'Jönköping'};
  assert.equal((await srv.call('POST','/api/prefs',{body:{weather:city}})).status,200);
  const {daily}= (await srv.call('GET','/api/weather/now')).json;
  for(const k of ['temperature_2m_max','temperature_2m_min','weather_code','precipitation_probability_max','time']) assert.equal(daily[k].length,5);
  for(const action of ['screenSaver','screenOff']) await srv.call('POST','/api/control',{body:{action}});
  const calls=fs.readFileSync(log,'utf8').trim().split('\n').filter(Boolean).map(s=>JSON.parse(s).uri);
  for(const k of ['turnOnScreenSaver','turnOffScreen']) assert(calls.some(s=>s.endsWith('/'+k)),k);
  assert(!calls.some(s=>s.endsWith('/powerOff')));
  console.log('Mock webOS: access checks, five-day weather fields and both saver requests OK');
 } finally {if(srv)await srv.stop();fs.rmSync(dir,{recursive:true,force:true})}
})().catch(err=>{console.error(err);process.exitCode=1});
