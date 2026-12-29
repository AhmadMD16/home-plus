/* node tools/private-checks/upgrade-smart.js /path/to/0.35.0/service/build/linux/homeplus-service */
const {startService}=require('../../test/helpers');
const fs=require('node:fs'),path=require('node:path'),os=require('node:os'),assert=require('node:assert/strict');
(async()=>{
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'hp-migrate-')),file=path.join(dir,'config/config.json');
 const read=()=>JSON.parse(fs.readFileSync(file));
 let srv;
 try{
  fs.writeFileSync(path.join(dir,'apps.txt'),'netflix|Netflix,youtube.leanback.v4|YouTube');
  srv=await startService(dir,{HOMEPLUS_SERVICE_BIN:path.resolve(process.argv[2])});
  assert.equal((await srv.call('GET','/api/status')).json.version,'0.35.0');
  const prefs={iconLook:'clear',clock24:true,prayer:{enabled:true,bar:true,overlay:false,name:"Jönköping",latitude:57.78,longitude:14.16,mask:15,seconds:5},shelfTurns:false,sounds:false,weather:{enabled:true,latitude:57.78,longitude:14.16,name:'Jönköping'},wrapApps:true,hiddenInputMask:2,inputsRow:true,saverMode:2,shelfSeconds:5,loopShelf:false,dateStyle:2,hdmi2:'Speldator',ytPriority:['UCabcdefghijklmnopqrstuv'],futureValue:42};
  assert.equal((await srv.call('POST','/api/prefs',{body:prefs})).status,200);
  await srv.stop();srv=null;
  const before=read();
  before.layout={order:['youtube.leanback.v4','netflix'],hidden:['netflix']};
  before.youtubeAccess='PRIVATE_TEST_ACCESS';before.youtubeRefresh='PRIVATE_TEST_REFRESH';
  before.tmdbKey='PRIVATE_TEST_KEY';
  fs.writeFileSync(file,JSON.stringify(before));
  srv=await startService(dir,{HOMEPLUS_PREVIEW_KEEP_CONFIG:'1'});
  assert.equal((await srv.call('GET','/api/status')).json.version,'0.35.0');
  assert.deepEqual((await srv.call('GET','/api/prefs')).json,before.prefs);
  await srv.call('POST','/api/prefs',{body:{wrapApps:false}});
  const after=read();
  assert.deepEqual(after.prefs,{...before.prefs,wrapApps:false});
  for (const k of ['layout','youtubeAccess','youtubeRefresh','tmdbKey']) assert.deepEqual(after[k],before[k]);
  assert.equal((await srv.call('POST','/api/backup',{body:{operation:'export'}})).status,200);
  const bytes=fs.readFileSync(path.join(dir,'config/homeplus-backup.json'),'utf8');
  assert(!bytes.includes('PRIVATE_TEST'));
  assert.equal(JSON.parse(bytes).prefs.hiddenInputMask,2);
  assert.deepEqual(JSON.parse(bytes).layout,before.layout);
  assert.deepEqual(JSON.parse(bytes).prefs.ytPriority,prefs.ytPriority);
  await srv.call('POST','/api/prefs',{body:{hiddenInputMask:0,hdmi2:'Changed',dateStyle:0,shelfSeconds:10,ytPriority:[]}});
  assert.equal((await srv.call('POST','/api/backup',{body:{operation:'restore'}})).status,200);
  assert.deepEqual(read().prefs,after.prefs);
  for(const k of ['layout','youtubeAccess','youtubeRefresh','tmdbKey']) assert.deepEqual(read()[k],before[k]);
  console.log('0.35.0 -> 0.35.0: prefs, layout, test secrets, safe export OK');
 } finally {if(srv)await srv.stop();fs.rmSync(dir,{recursive:true,force:true})}
})().catch(err=>{console.error(err);process.exitCode=1});
