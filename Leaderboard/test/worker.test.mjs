import {test,beforeEach} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {DatabaseSync} from 'node:sqlite';
import {sha,validateRun,supportedBuild,COURSES,REQUIRED_CLIENT_BUILD} from '../src/core.mjs';
import {decodeReplay,compressReplay} from '../src/replay.mjs';
import {replayKey} from '../src/replay-storage.mjs';
import {recoverRun} from '../src/recovery.mjs';
import {legacyRunMetadata,purgeReplayObjects} from '../src/times-only.mjs';
const source=readFileSync(new URL('../src/worker.mjs',import.meta.url),'utf8').replace("import html from './index.html';","const html='test';").replace("'./times-only.mjs'",JSON.stringify(new URL('../src/times-only.mjs',import.meta.url).href)).replace("'./snapshot-cache.mjs'",JSON.stringify(new URL('../src/snapshot-cache.mjs',import.meta.url).href)).replace("'./core.mjs'",JSON.stringify(new URL('../src/core.mjs',import.meta.url).href)).replace("'./replay.mjs'",JSON.stringify(new URL('../src/replay.mjs',import.meta.url).href)).replace("'./replay-storage.mjs'",JSON.stringify(new URL('../src/replay-storage.mjs',import.meta.url).href)).replace("'./retention.mjs'",JSON.stringify(new URL('../src/retention.mjs',import.meta.url).href)).replace("'./online-players.mjs'",JSON.stringify(new URL('../src/online-players.mjs',import.meta.url).href));
const worker=(await import('data:text/javascript;base64,'+Buffer.from(source).toString('base64'))).default;
let db,env;
const secret='a'.repeat(64),device='b'.repeat(64);
beforeEach(async()=>{db?.close();db=new DatabaseSync(':memory:');db.exec(readFileSync(new URL('../migrations/0001_leaderboard.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0002_imported_times.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0003_replays.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0004_replay_chunks.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0005_enna_skyline.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0006_special_stage_courses.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0007_tsubaki_line.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0008_replay_retention.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0009_idzero_courses.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0014_leaderboard_snapshot_cache.sql',import.meta.url),'utf8'));const wrap=(sql,args=[])=>({bind(...args){return wrap(sql,args.map(v=>v instanceof ArrayBuffer?new Uint8Array(v):v));},async first(){return db.prepare(sql).get(...args)||null;},async all(){return {results:db.prepare(sql).all(...args)};},async run(){const statement=db.prepare(sql);if(statement.columns().length)return {results:statement.all(...args)};return {meta:statement.run(...args)};}});env={RULESET:'d3-community-v1',ADMIN_KEY_SHA256:await sha(secret),DB:{prepare:wrap,async batch(queries){db.exec('BEGIN');try{const out=[];for(const q of queries)out.push(await q.run());db.exec('COMMIT');return out;}catch(e){db.exec('ROLLBACK');throw e;}}}};for(const key of ['PUBLIC_LIMIT','WRITE_LIMIT','AUTH_LIMIT'])env[key]={async limit(){return {success:true};}};});
async function call(path,data,headers={}){return worker.fetch(new Request('https://example.test'+path,{method:data?'POST':'GET',headers:{...(data?{'Content-Type':'application/json'}:{}),...headers},body:data?JSON.stringify(data):undefined}),env);}
const run=(extra={})=>({id:crypto.randomUUID(),ruleset:'d3-community-v1',epoch:1,condition:0,weather:0,car:0,ticks6000:1200000,nameGlyphs:[162,163,164,221,221],splits:[300000,600000,900000,1200000],manual:1,night:0,points:999999,build:REQUIRED_CLIENT_BUILD,...extra});
const auth=()=>({Authorization:'Bearer '+device});
function objectStorage(){
 const objects=new Map();
 env.REPLAYS={
  async put(key,bytes,options){
   const stored=new Uint8Array(bytes).slice();
   assert.deepEqual(new Uint8Array(options.sha256),new Uint8Array(await crypto.subtle.digest('SHA-256',stored)));
   objects.set(key,stored);return {size:stored.length};
  },
  async delete(keys){for(const key of Array.isArray(keys)?keys:[keys])objects.delete(key);},
  async list({prefix,limit}){const keys=[...objects.keys()].filter(k=>k.startsWith(prefix)).sort();return {objects:keys.slice(0,limit).map(key=>({key,size:objects.get(key).length})),truncated:keys.length>limit};},
  async get(key){const stored=objects.get(key);return stored?{size:stored.length,async arrayBuffer(){return stored.slice().buffer;}}:null;}
 };
 return objects;
}
async function downloadedRaw(id,headers){
 const response=await call((headers?'/api/admin/replay?format=package&id=':'/api/v1/replay?id=')+id,null,headers);
 assert.equal(response.status,200);
 const data=new Uint8Array(await response.arrayBuffer()),size=new DataView(data.buffer).getUint32(0,true);
 return decodeReplay(data.subarray(4+size));
}
test('Enna downhill/uphill dry/wet upload with replays and appear on separate boards',async()=>{
 assert.equal(COURSES[11],'Enna Skyline');
 const html=readFileSync(new URL('../src/index.html',import.meta.url),'utf8');
 assert.ok(html.includes("courses="+JSON.stringify(COURSES).replaceAll('"',"'")));
 await call('/api/v1/register',{token:device});
 for(const condition of [22,23])for(const weather of [0,1]){
  const x=run({condition,weather,night:1});
  assert.equal((await uploadReplay(x)).status,200);
  const board=await(await call(`/api/v1/board?condition=${condition}&weather=${weather}`)).json();
  assert.equal(board.entries.length,1);assert.equal(board.entries[0].id,x.id);
  assert.equal(board.entries[0].replayAvailable,true);
  const download=await call('/api/v1/replay?id='+x.id);assert.equal(download.status,200);
  const bytes=new Uint8Array(await download.arrayBuffer()),n=new DataView(bytes.buffer).getUint32(0,true);
  const meta=JSON.parse(new TextDecoder().decode(bytes.subarray(4,4+n)));
  assert.equal(meta.condition,condition);assert.equal(meta.weather,weather);
 }
 const snapshot=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();
 assert.deepEqual(snapshot.courses,COURSES);assert.equal(snapshot.entries.length,4);
 assert.equal((await call('/api/v1/board?condition=36&weather=0')).status,400);
 assert.equal((await uploadReplay(run({condition:36}))).status,400);
 assert.equal((await uploadReplay(run({condition:22,build:'0.3.95-enna-preview.1'}))).status,409);
 assert.equal((await call('/api/v1/runs',run({condition:22}),auth())).status,426);
 assert.equal((await uploadReplay(run({condition:22,imported:1}))).status,400);
});
test('Special Stage identities preserve six directions and dry/wet boards and replay metadata',async()=>{
 assert.deepEqual(COURSES.slice(12,15),['Myogi (Special Stage)','Usui (Special Stage)','Momiji Line']);
 await call('/api/v1/register',{token:device});
 for(let condition=24;condition<30;++condition)for(const weather of [0,1]){
  const x=run({condition,weather,night:1});
  assert.equal((await uploadReplay(x)).status,200);
  const board=await(await call(`/api/v1/board?condition=${condition}&weather=${weather}`)).json();
  assert.equal(board.entries.length,1);assert.equal(board.entries[0].id,x.id);
  const download=await call('/api/v1/replay?id='+x.id);assert.equal(download.status,200);
  const bytes=new Uint8Array(await download.arrayBuffer()),n=new DataView(bytes.buffer).getUint32(0,true);
  const meta=JSON.parse(new TextDecoder().decode(bytes.subarray(4,4+n)));
  assert.equal(meta.condition,condition);assert.equal(meta.weather,weather);
 }
 for(const condition of [0,1,2,3,4,5,8,9,12,13])assert.equal((await(await call(`/api/v1/board?condition=${condition}&weather=0`)).json()).entries.length,0);
});
test('Tsubaki has separate downhill/uphill dry/wet boards and matching replay downloads',async()=>{
 assert.equal(COURSES[15],'Tsubaki Line');
 await call('/api/v1/register',{token:device});
 for(const condition of [30,31])for(const weather of [0,1]){
  const x=run({condition,weather,night:weather});
  assert.equal((await uploadReplay(x)).status,200);
  const board=await(await call(`/api/v1/board?condition=${condition}&weather=${weather}`)).json();
  assert.equal(board.entries.length,1);assert.equal(board.entries[0].id,x.id);
  const download=await call('/api/v1/replay?id='+x.id);assert.equal(download.status,200);
  const bytes=new Uint8Array(await download.arrayBuffer()),n=new DataView(bytes.buffer).getUint32(0,true);
  const meta=JSON.parse(new TextDecoder().decode(bytes.subarray(4,4+n)));
  assert.equal(meta.condition,condition);assert.equal(meta.weather,weather);
 }
 for(const condition of [18,19,20,21,28,29])assert.equal((await(await call(`/api/v1/board?condition=${condition}&weather=0`)).json()).entries.length,0);
});

test('IDZero migration preserves existing scores, replay bytes and storage foreign keys',()=>{
 const prior=new DatabaseSync(':memory:');
 try{
  prior.exec('PRAGMA foreign_keys=ON');
  for(const name of ['0001_leaderboard','0002_imported_times','0003_replays','0004_replay_chunks','0005_enna_skyline','0006_special_stage_courses','0007_tsubaki_line','0008_replay_retention'])prior.exec(readFileSync(new URL('../migrations/'+name+'.sql',import.meta.url),'utf8'));
  prior.exec("INSERT INTO devices(id,token_hash,created_at) VALUES('device','token',1)");
  const insert=prior.prepare('INSERT INTO runs(id,device_id,ruleset,epoch,condition,weather,car,ticks,glyphs,splits,manual,night,points,build,created_at) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)');
  for(const condition of [0,18,28,30,31]){
   const id='record-'+condition;insert.run(id,'device','d3-community-v1',2,condition,0,0,1200000,'[162,221,221,221,221]','[300000,600000,900000,1200000]',1,0,1000,REQUIRED_CLIENT_BUILD,1);
   prior.prepare('INSERT INTO replays(run_id,data) VALUES(?,?)').run(id,new Uint8Array(44).fill(condition));
   prior.prepare('INSERT INTO replay_objects(run_id,object_key) VALUES(?,?)').run(id,'existing/'+id);
  }
  const before=prior.prepare('SELECT * FROM runs ORDER BY id').all();
  const bytes=prior.prepare('SELECT * FROM replays ORDER BY run_id').all();
  prior.exec(readFileSync(new URL('../migrations/0009_idzero_courses.sql',import.meta.url),'utf8'));
  assert.deepEqual(prior.prepare('SELECT * FROM runs ORDER BY id').all(),before);
  assert.deepEqual(prior.prepare('SELECT * FROM replays ORDER BY run_id').all(),bytes);
  assert.equal(prior.prepare('SELECT count(*) n FROM replay_objects').get().n,5);
  assert.equal(prior.prepare('SELECT count(*) n FROM replay_object_deletions').get().n,0);
  assert.deepEqual(prior.prepare('PRAGMA foreign_key_check').all(),[]);
 }finally{prior.close();}
});

test('IDZero courses keep direction/weather boards and replays separate from old courses',async()=>{
 assert.deepEqual(COURSES.slice(16),['Gunsai','Odawara']);
 await call('/api/v1/register',{token:device});
 const old=run({condition:30});assert.equal((await uploadReplay(old)).status,200);
 for(const condition of [32,33,34,35])for(const weather of [0,1]){
  const x=run({condition,weather,night:weather});
  assert.equal((await uploadReplay(x)).status,200);
  const board=await(await call(`/api/v1/board?condition=${condition}&weather=${weather}`)).json();
  assert.deepEqual(board.entries.map(r=>r.id),[x.id]);
  const download=await call('/api/v1/replay?id='+x.id);assert.equal(download.status,200);
  const bytes=new Uint8Array(await download.arrayBuffer()),n=new DataView(bytes.buffer).getUint32(0,true);
  const meta=JSON.parse(new TextDecoder().decode(bytes.subarray(4,4+n)));
  assert.equal(meta.condition,condition);assert.equal(meta.weather,weather);
  db.prepare('UPDATE runs SET hidden=1 WHERE id=?').run(x.id);
  assert.equal((await(await call(`/api/v1/board?condition=${condition}&weather=${weather}`)).json()).entries.length,0);
  db.prepare('UPDATE runs SET hidden=0 WHERE id=?').run(x.id);
 }
 const oldBoard=await(await call('/api/v1/board?condition=30&weather=0')).json();
 assert.deepEqual(oldBoard.entries.map(r=>r.id),[old.id]);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,9);
 assert.deepEqual(db.prepare('PRAGMA foreign_key_check').all(),[]);
});

test('personal battle and incomplete recordings cannot upload',async()=>{
 await call('/api/v1/register',{token:device});
 for(const extra of [{mode:1},{mode:2},{outcome:1},{outcome:2},{opponentBytes:100}])assert.equal((await uploadReplay(run(extra))).status,400);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
 assert.equal(db.prepare('SELECT count(*) n FROM replay_chunks').get().n,0);
});
function replayFor(x){
 const count=Math.ceil(x.ticks6000/100),b=new Uint8Array(96+160*count),v=new DataView(b.buffer);
 for(const [at,value] of [[0,0x32524449],[4,x.ticks6000],[8,count],[12,60],[16,96],[20,160],[24,1],[28,12],[32,x.weather],[60,5]])v.setUint32(at,value,true);
 x.nameGlyphs.forEach((n,i)=>v.setUint32(40+i*4,n,true));
 for(let i=0;i<count;i++){const tick=i+1,p=96+i*160;v.setUint32(p,tick,true);v.setFloat32(p+4,tick/2,true);v.setFloat32(p+20,30,true);v.setUint32(p+24,3,true);v.setFloat32(p+28,7123.456,true);v.setUint32(p+96,Math.min(tick*100,x.ticks6000),true);v.setUint32(p+124,4,true);}
 return b;
}
async function uploadReplay(x,b=replayFor(x),headers=auth()){
 const meta=new TextEncoder().encode(JSON.stringify(x)),data=new Uint8Array(4+meta.length+b.length);new DataView(data.buffer).setUint32(0,meta.length,true);data.set(meta,4);data.set(b,4+meta.length);
 return worker.fetch(new Request('https://example.test/api/v2/runs',{method:'POST',headers,body:data}),env);
}
async function submit(x,headers={}){return uploadReplay(x,undefined,headers);}
async function seedOld(x){const player=db.prepare('SELECT id FROM devices').get().id;db.prepare('INSERT INTO runs(id,device_id,ruleset,epoch,condition,weather,car,ticks,glyphs,splits,manual,night,points,build,created_at,imported) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)').run(x.id,player,x.ruleset,x.epoch,x.condition,x.weather,x.car,x.ticks6000,JSON.stringify(x.nameGlyphs),JSON.stringify(x.splits),x.manual,x.night,x.points,x.build,1,x.imported||0);}
async function login(){let r=await call('/api/admin/login',{key:secret},{Origin:'https://example.test'});assert.equal(r.status,200);return {Cookie:r.headers.get('Set-Cookie').split(';')[0],Origin:'https://example.test'};}
test('anonymous registration retries preserve identity and reject arbitrary credentials',async()=>{let a=await(await call('/api/v1/register',{token:device})).json(),b=await(await call('/api/v1/register',{token:device})).json();assert.equal(a.player,b.player);assert.equal((await call('/api/v1/register',{token:'x'})).status,400);assert.equal(db.prepare('SELECT count(*) n FROM devices').get().n,1);});
test('valid finish uploads once and snapshot keeps original tick precision',async()=>{await call('/api/v1/register',{token:device});let x=run();assert.equal((await submit(x,auth())).status,200);assert.equal((await submit(x,auth())).status,200);let s=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();assert.equal(s.entries.length,1);assert.equal(s.entries[0].ticks6000,x.ticks6000);assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,1);assert.equal((await submit(run())).status,401);});
test('impossible checkpoints, unknown rules and malformed fields are rejected',()=>{for(let x of [run({splits:[0,600000,900000,1200000]}),run({splits:[300000,600000,900000,0]}),run({ticks6000:-1}),run({ruleset:'other'}),run({car:35}),run({condition:16}),run({nameGlyphs:[999,1,2,3,4]})])assert.throws(()=>validateRun(x,env.RULESET));});
test('admin requires auth and same-origin mutations; wrong key rejected',async()=>{assert.equal((await call('/api/admin/runs')).status,401);assert.equal((await call('/api/admin/login',{key:secret})).status,403);assert.equal((await call('/api/admin/login',{key:'wrong'},{Origin:'https://example.test'})).status,401);let a=await login();assert.equal((await call('/api/admin/runs',null,a)).status,200);assert.equal((await call('/api/admin/reset',{confirm:'RESET RANKINGS',reason:'test'}, {Cookie:a.Cookie,Origin:'https://evil.test'})).status,403);});
test('hide, restore and installation block affect public rankings and uploads',async()=>{let d=await(await call('/api/v1/register',{token:device})).json(),x=run();await submit(x,auth());let a=await login();const rows=async()=> (await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json()).entries;
 await call('/api/admin/run',{id:x.id,value:1,reason:'Review run'},a);assert.equal((await rows()).length,0);
 await call('/api/admin/run',{id:x.id,value:0,reason:'Run approved'},a);assert.equal((await rows()).length,1);
 await call('/api/admin/player',{id:d.player,value:1,reason:'Invalid runs'},a);assert.equal((await rows()).length,0);assert.equal((await submit(run(),auth())).status,403);
 await call('/api/admin/player',{id:d.player,value:0,reason:'Appeal accepted'},a);assert.equal((await rows()).length,1);assert.equal(db.prepare('SELECT count(*) n FROM audit').get().n,4);
});
test('reset starts a new season without deleting history, duplicate runs cannot re-enter',async()=>{await call('/api/v1/register',{token:device});let x=run();await submit(x,auth());let a=await login();assert.equal((await call('/api/admin/reset',{confirm:'RESET RANKINGS',reason:'New season'},a)).status,200);await submit(x,auth());let s=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();assert.equal(s.entries.length,0);assert.equal(s.epoch,2);assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,1);});
test('personal duplicate runs do not crowd out distinct players; model winners retained',async()=>{await call('/api/v1/register',{token:device});for(let i=0;i<15;i++)await submit(run(),auth());await submit(run({car:5,ticks6000:1500000,splits:[300000,600000,900000,1500000]}),auth());let s=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();assert.equal(s.entries.length,2);});
test('rate limits fail closed',async()=>{env.AUTH_LIMIT={async limit(){return {success:false};}};assert.equal((await call('/api/v1/register',{token:device})).status,429);assert.equal(db.prepare('SELECT count(*) n FROM devices').get().n,0);});
test('session logout invalidates server token and expiration cleanup',async()=>{let a=await login();await call('/api/admin/logout',{},a);assert.equal((await call('/api/admin/runs',null,a)).status,401);db.prepare('INSERT INTO admin_sessions VALUES (?,?)').run('expired',1);await worker.scheduled({},env);assert.equal(db.prepare('SELECT count(*) n FROM admin_sessions').get().n,0);});

test('fresh IDs from an old season cannot bypass a ranking reset',async()=>{await call('/api/v1/register',{token:device});let a=await login();await call('/api/admin/reset',{confirm:'RESET RANKINGS',reason:'New season'},a);assert.equal((await submit(run(),auth())).status,409);assert.equal((await submit(run({epoch:2}),auth())).status,200);let s=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();assert.equal(s.entries.length,1);assert.equal(s.entries[0].epoch,2);});

test('legacy upload endpoint rejects live and historical times without inserting anything',async()=>{
 await call('/api/v1/register',{token:device});
 for(const x of [run(),run({imported:1,manual:-1,night:-1,points:-1,splits:[0,0,0,0]})]){
  const response=await call('/api/v1/runs',x,auth());assert.equal(response.status,426);assert.match((await response.json()).error,/Update the game/);
 }
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
});
test('historical uploads remain forbidden even when accompanied by a replay',async()=>{
 await call('/api/v1/register',{token:device});const x=run({imported:1});assert.equal((await uploadReplay(x)).status,400);
 assert.equal((await call('/api/v2/runs',run(),auth())).status,400);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
});
test('existing historical entries survive policy change, remain readable and moderatable',async()=>{
 await call('/api/v1/register',{token:device});const x=run({imported:1,manual:-1,night:-1,points:-1,splits:[0,0,0,0]});await seedOld(x);
 let modern=await(await call('/api/v1/snapshot?ruleset=d3-community-v1&imports=1')).json();assert.equal(modern.entries[0].imported,1);assert.equal(modern.entries[0].replayAvailable,false);
 let old=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();assert.equal(old.entries.length,0);
 const a=await login();await call('/api/admin/run',{id:x.id,value:1,reason:'Review legacy record'},a);modern=await(await call('/api/v1/snapshot?ruleset=d3-community-v1&imports=1')).json();assert.equal(modern.entries.length,0);assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,1);
});

test('time and replay are stored together; admin CSV remains authenticated',async()=>{
 await call('/api/v1/register',{token:device});const x=run(),b=replayFor(x);
 assert.equal((await uploadReplay(x,b)).status,200);assert.equal((await(await uploadReplay(x,b)).json()).duplicate,true);
 assert.equal(db.prepare('SELECT count(*) n FROM replay_chunks').get().n,1);
 const board=await(await call('/api/v1/board?condition=0&weather=0')).json();assert.equal(board.entries[0].replayAvailable,true);assert.equal(board.entries[0].replay_sha256,undefined);
 assert.equal((await call('/api/admin/replay?id='+x.id)).status,401);
 const a=await login(),download=await call('/api/admin/replay?id='+x.id,null,a);assert.equal(download.status,200);
 const csv=await download.text();assert.ok(csv.startsWith('tick,speed,yaw,pos_x,pos_y,pos_z,gear,finish_ticks6000,rpm,'));assert.equal(Number(csv.trimEnd().split('\n').at(-1).split(',')[7]),x.ticks6000);
 assert.equal((await uploadReplay({...x,car:1},b)).status,409);
 const changed=b.slice();new DataView(changed.buffer).setFloat32(100,42,true);assert.equal((await uploadReplay(x,changed)).status,409);
 await call('/api/admin/run',{id:x.id,value:1,reason:'Review replay'},a);assert.equal((await call('/api/admin/replay?id='+x.id,null,a)).status,200);
});
test('wrong time, truncation, gaps, NaN, oversized or imported replays leave no rows',async()=>{
 await call('/api/v1/register',{token:device});const x=run();
 for(const mutate of [b=>b.subarray(0,b.length-1),b=>{new DataView(b.buffer).setUint32(4,123,true);return b;},b=>{new DataView(b.buffer).setUint32(256,99,true);return b;},b=>{new DataView(b.buffer).setFloat32(124,NaN,true);return b;},b=>new Uint8Array(18020000)])assert.equal((await uploadReplay(x,mutate(replayFor(x)))).status,400);
 assert.equal((await uploadReplay({...x,imported:1})).status,400);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);assert.equal(db.prepare('SELECT count(*) n FROM replay_chunks').get().n,0);
});
test('failed replay insert rolls back the time; retries recover; bans prevent replay writes',async()=>{
 const d=await(await call('/api/v1/register',{token:device})).json(),x=run();
 db.exec("CREATE TRIGGER fail_replay BEFORE INSERT ON replay_chunks BEGIN SELECT RAISE(ABORT,'disk failure'); END;");
 assert.equal((await uploadReplay(x)).status,503);assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
 db.exec('DROP TRIGGER fail_replay');assert.equal((await uploadReplay(x)).status,200);
 const a=await login();await call('/api/admin/player',{id:d.player,value:1,reason:'Test blocked'},a);
 assert.equal((await uploadReplay(run())).status,403);assert.equal(db.prepare('SELECT count(*) n FROM replay_chunks').get().n,1);
});
test('source finish gate can settle the recorded clock backwards by two ticks',async()=>{
 await call('/api/v1/register',{token:device});
 const x=run(),b=replayFor(x),v=new DataView(b.buffer);
 v.setUint32(b.length-320+96,x.ticks6000+100,true);
 assert.equal((await uploadReplay(x,b)).status,200);
 const bad=replayFor(x);new DataView(bad.buffer).setUint32(bad.length-320+96,x.ticks6000+300,true);
 assert.equal((await uploadReplay({...x,id:crypto.randomUUID()},bad)).status,400);
});

test('public replay download is anonymous, viewer-compatible and excludes private data',async()=>{
 await call('/api/v1/register',{token:device});const x=run({condition:2,night:1}),raw=replayFor(x);await uploadReplay(x,raw);
 const response=await call('/api/v1/replay?id='+x.id);assert.equal(response.status,200);
 assert.equal(response.headers.get('Content-Type'),'application/octet-stream');assert.equal(response.headers.get('Cache-Control'),'no-store');assert.match(response.headers.get('Content-Disposition'),/attachment;.*\.idreplay/);
 const data=new Uint8Array(await response.arrayBuffer()),size=new DataView(data.buffer).getUint32(0,true),metadata=JSON.parse(new TextDecoder().decode(data.subarray(4,4+size)));
 for(const key of ['id','condition','weather','night','car','manual','ticks6000','build','splits','nameGlyphs'])assert.deepEqual(metadata[key],x[key]);
 for(const key of ['player','device_id','token','token_hash','adminKey','reason','blocked','hidden'])assert.equal(metadata[key],undefined);
 assert.deepEqual(await decodeReplay(data.subarray(4+size)),raw);
 const auth=await login(),adminBytes=new Uint8Array(await(await call('/api/admin/replay?id='+x.id+'&format=package',null,auth)).arrayBuffer());
 assert.deepEqual(data,adminBytes);
});

test('public replay access follows hide, block, restore, season and ruleset visibility',async()=>{
 const registration=await(await call('/api/v1/register',{token:device})).json();const x=run();await uploadReplay(x);const auth=await login(),path='/api/v1/replay?id='+x.id;
 for(const kind of ['run','player']){
  const id=kind==='run'?x.id:registration.player;
  await call('/api/admin/'+kind,{id,value:1,reason:'Public access test'},auth);
  assert.equal((await call(path)).status,404);assert.equal((await call('/api/admin/replay?id='+x.id+'&format=package',null,auth)).status,200);
  await call('/api/admin/'+kind,{id,value:0,reason:'Restore public access'},auth);assert.equal((await call(path)).status,200);
 }
 env.RULESET='new-ruleset';assert.equal((await call(path)).status,404);env.RULESET='d3-community-v1';
 await call('/api/admin/reset',{confirm:'RESET RANKINGS',reason:'New season test'},auth);assert.equal((await call(path)).status,404);
 assert.equal((await call('/api/admin/replay?id='+x.id+'&format=package',null,auth)).status,200);
});

test('public replay rejects missing/invalid IDs, older times without replays and rate limits',async()=>{
 for(const id of ['', 'invalid','../../admin'])assert.equal((await call('/api/v1/replay?id='+encodeURIComponent(id))).status,400);
 assert.equal((await call('/api/v1/replay?id='+crypto.randomUUID())).status,404);
 await call('/api/v1/register',{token:device});const old=run();await seedOld(old);assert.equal((await call('/api/v1/replay?id='+old.id)).status,404);
 const x=run();await uploadReplay(x);env.PUBLIC_LIMIT={async limit(){return {success:false};}};
 assert.equal((await call('/api/v1/replay?id='+x.id)).status,429);
});
test('neutral final gear is legitimate and old times explicitly have no replay',async()=>{
 await call('/api/v1/register',{token:device});const x=run(),b=replayFor(x);new DataView(b.buffer).setUint32(b.length-160+24,0,true);
 assert.equal((await uploadReplay(x,b)).status,200);
 const old=run({car:1});await seedOld(old);const rows=(await(await call('/api/v1/board?condition=0&weather=0')).json()).entries;
 assert.equal(rows.find(r=>r.id===old.id).replayAvailable,false);
});
test('viewer download preserves metadata and every pose without installation identity or credentials',async()=>{
 await call('/api/v1/register',{token:device});const x=run({condition:19,weather:1,night:1,car:34}),poses=replayFor(x);await uploadReplay(x,poses);
 const path='/api/admin/replay?id='+x.id+'&format=package';assert.equal((await call(path)).status,401);
 const auth=await login(),response=await call(path,null,auth);assert.equal(response.status,200);assert.match(response.headers.get('Content-Disposition'),/\.idreplay/);
 const data=new Uint8Array(await response.arrayBuffer()),size=new DataView(data.buffer).getUint32(0,true),metadata=JSON.parse(new TextDecoder().decode(data.subarray(4,4+size)));
 for(const key of ['id','condition','weather','night','car','manual','ticks6000','build','splits','nameGlyphs'])assert.deepEqual(metadata[key],x[key],key);
 for(const key of ['player','device_id','token','adminKey'])assert.equal(metadata[key],undefined);
 assert.deepEqual(await decodeReplay(data.subarray(4+size)),poses);
 assert.equal((await call('/api/admin/replay?id='+crypto.randomUUID()+'&format=package',null,auth)).status,404);
});
test('upload build policy accepts only the exact ROM-required release',()=>{
 assert.equal(REQUIRED_CLIENT_BUILD,'0.3.95-community-replays.73');for(const old of ['0.3.95-community-replays.56','0.3.95-community-replays.72','1.0.0'])assert.equal(supportedBuild(old),false);
 assert.equal(supportedBuild(REQUIRED_CLIENT_BUILD),true);
 for(const build of ['0.3.95-community-replays.1','0.3.95-community-replays.28','0.3.95-community-replays.29','0.3.95-community-replays.30','0.3.95-community-replays.31','0.3.95-community-replays.32','0.3.95-community-replays.35','0.3.95-community-replays.36','0.3.95-community-replays.37','0.3.95-community-replays.38','0.3.95-community-replays.39','0.3.95-community-replays.40','0.3.95-community-replays.41','0.3.95-community-replays.42','0.3.95-community-replays.43','0.3.95-community-replays.44','0.3.95-community-replays.45','0.3.95-community-replays.46','0.3.95-community-replays.47','0.3.95-community-replays.48','0.3.95-community-replays.49','0.3.95-community-replays.50','0.3.95-community-replays.51','0.3.95-community-replays.52','0.3.95-community-replays.53','0.3.95-community-replays.54','0.3.95-community-replays.55','0.3.95-community-replays.57','0.3.95-community-replays.440','0.3.96-community-replays.36','0.4.0','1.0.0','0.3.95','0.3.95-community-replays.044','0.3.95-Community-replays.44','0.3.95-community-replays.44-extra','0.3.95-community-replays.44 ','replay-smoke','',null,33])assert.equal(supportedBuild(build),false,String(build));
 for(const required of ['',null,'invalid','0.3.95-community-replays.*'])assert.equal(supportedBuild(required,required),false);
});
test('nonmatching builds are permanently rejected before replay work and without database writes',async()=>{
 await call('/api/v1/register',{token:device});
 env.MIN_CLIENT_BUILD='0.3.95-community-replays.1'; // A stale variable cannot restore the old minimum policy.
 const before=db.prepare('SELECT total_changes() n').get().n;
 for(const build of ['0.3.90-performance.5','0.3.95-community-replays.1','0.3.95-community-replays.28','0.3.95-community-replays.29','0.3.95-community-replays.30','0.3.95-community-replays.31','0.3.95-community-replays.32','0.3.95-community-replays.35','0.3.95-community-replays.36','0.3.95-community-replays.37','0.3.95-community-replays.38','0.3.95-community-replays.39','0.3.95-community-replays.40','0.3.95-community-replays.41','0.3.95-community-replays.42','0.3.95-community-replays.43','0.3.95-community-replays.44','0.3.95-community-replays.45','0.3.95-community-replays.46','0.3.95-community-replays.47','0.3.95-community-replays.48','0.3.95-community-replays.49','0.3.95-community-replays.50','0.3.95-community-replays.51','0.3.95-community-replays.52','0.3.95-community-replays.53','0.3.95-community-replays.54','0.3.95-community-replays.55','0.3.95-community-replays.57','0.3.96-community-replays.1','0.4.0','0.3.95-community-replays.044']){
  const response=await uploadReplay(run({build}));assert.equal(response.status,409);
  const error=await response.json();assert.equal(error.code,'client_build_required');assert.equal(error.requiredBuild,REQUIRED_CLIENT_BUILD);assert.equal(error.permanent,true);assert.ok(error.error.includes(REQUIRED_CLIENT_BUILD));
 }
 assert.equal((await uploadReplay(run({build:'0.3.95-community-replays.30'}),new Uint8Array([0]))).status,409);
 assert.equal(db.prepare('SELECT total_changes() n').get().n,before);
 for(const table of ['runs','replays','replay_chunks'])assert.equal(db.prepare(`SELECT count(*) n FROM ${table}`).get().n,0);
 const current=run();assert.equal((await uploadReplay(current)).status,200);assert.equal((await uploadReplay(current)).status,200);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,1);
 env.REQUIRED_CLIENT_BUILD='invalid';assert.equal((await uploadReplay(run())).status,409);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,1);
});

test('Gunsai/Odawara reset rejects old queued physics while preserving other scores and accepting fresh .45 runs',async()=>{
 await call('/api/v1/register',{token:device});const objects=objectStorage();
 env.REQUIRED_CLIENT_BUILD='0.3.95-community-replays.44';
 const other=run({condition:30,build:env.REQUIRED_CLIENT_BUILD});
 assert.equal((await uploadReplay(other)).status,200);
 const beforeOther=db.prepare('SELECT * FROM runs WHERE id=?').get(other.id);
 const old=[];
 for(const condition of [32,33,34,35])for(const weather of [0,1])for(const car of [0,5]){
  const x=run({condition,weather,car,build:env.REQUIRED_CLIENT_BUILD});old.push(x);
  assert.equal((await uploadReplay(x)).status,200);
 }
 db.exec('BEGIN');db.exec(readFileSync(new URL('../migrations/0010_idzero_handling_reset.sql',import.meta.url),'utf8'));db.exec('COMMIT');
 env.REQUIRED_CLIENT_BUILD=REQUIRED_CLIENT_BUILD;
 for(const x of old){
  const response=await uploadReplay(x);assert.equal(response.status,409);
  assert.equal((await response.json()).code,'client_build_required');
  assert.equal((await call('/api/v1/replay?id='+x.id)).status,404);
 }
 assert.equal(db.prepare('SELECT count(*) n FROM runs WHERE condition BETWEEN 32 AND 35').get().n,0);
 assert.deepEqual(db.prepare('SELECT * FROM runs WHERE id=?').get(other.id),beforeOther);
 assert.deepEqual(await downloadedRaw(other.id),replayFor(other));
 assert.equal(db.prepare("SELECT value FROM settings WHERE key='epoch'").get().value,'1');
 for(const condition of [32,33,34,35]){
  const fresh=run({condition});assert.equal((await uploadReplay(fresh)).status,200);
  const board=await(await call(`/api/v1/board?condition=${condition}&weather=0`)).json();
  assert.deepEqual(board.entries.map(x=>x.id),[fresh.id]);
 }
 await worker.scheduled({},env);
 assert.equal(objects.size,5); // Four new runs plus the unrelated historical replay.
});

test('an old upload already writing R2 at cutover cannot reinsert a reset score',async()=>{
 await call('/api/v1/register',{token:device});const objects=objectStorage();
 env.REQUIRED_CLIENT_BUILD='0.3.95-community-replays.44';
 const store=env.REPLAYS.put;
 env.REPLAYS.put=async(...args)=>{
  const result=await store(...args);
  db.exec('BEGIN');db.exec(readFileSync(new URL('../migrations/0010_idzero_handling_reset.sql',import.meta.url),'utf8'));db.exec('COMMIT');
  env.REQUIRED_CLIENT_BUILD=REQUIRED_CLIENT_BUILD;
  return result;
 };
 const stale=run({condition:34,build:'0.3.95-community-replays.44'});
 assert.equal((await uploadReplay(stale)).status,503);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
 assert.equal(db.prepare('SELECT count(*) n FROM replay_objects').get().n,0);
 await worker.scheduled({},env);assert.equal(objects.size,0);
 const retry=await uploadReplay(stale);assert.equal(retry.status,409);
 assert.equal((await retry.json()).code,'client_build_required');
});

test('Odawara .47 reset clears website/model/snapshot records and replay downloads while preserving Gunsai',async()=>{
 await call('/api/v1/register',{token:device});const objects=objectStorage();
 env.REQUIRED_CLIENT_BUILD='0.3.95-community-replays.46';
 const other=run({condition:32,build:env.REQUIRED_CLIENT_BUILD});
 assert.equal((await uploadReplay(other)).status,200);
 const beforeOther=db.prepare('SELECT * FROM runs WHERE id=?').get(other.id),old=[];
 for(const condition of [34,35])for(const weather of [0,1])for(const car of [0,5,34]){
  const x=run({condition,weather,car,build:env.REQUIRED_CLIENT_BUILD});old.push(x);assert.equal((await uploadReplay(x)).status,200);
 }
 db.exec('BEGIN');db.exec(readFileSync(new URL('../migrations/0011_odawara_handling_reset_47.sql',import.meta.url),'utf8'));db.exec('COMMIT');
 env.REQUIRED_CLIENT_BUILD=REQUIRED_CLIENT_BUILD;
 for(const x of old){
  const response=await uploadReplay(x);assert.equal(response.status,409);assert.equal((await response.json()).code,'client_build_required');
  assert.equal((await call('/api/v1/replay?id='+x.id)).status,404);
  for(const car of [-1,x.car])assert.deepEqual((await(await call(`/api/v1/board?condition=${x.condition}&weather=${x.weather}&car=${car}`)).json()).entries,[]);
 }
 const snapshot=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();
 assert.deepEqual(snapshot.entries.map(row=>row.id),[other.id]);
 assert.deepEqual(db.prepare('SELECT * FROM runs WHERE id=?').get(other.id),beforeOther);
 assert.deepEqual(await downloadedRaw(other.id),replayFor(other));
 assert.equal(db.prepare("SELECT value FROM settings WHERE key='epoch'").get().value,'1');
 await worker.scheduled({},env);assert.equal(objects.size,1);
 for(const condition of [34,35])assert.equal((await uploadReplay(run({condition}))).status,200);
 assert.equal(objects.size,3);
});

test('Odawara .46 upload paused inside R2 cannot commit after the .47 reset and its orphan is removed',async()=>{
 await call('/api/v1/register',{token:device});const objects=objectStorage();env.REQUIRED_CLIENT_BUILD='0.3.95-community-replays.46';
 const store=env.REPLAYS.put;
 env.REPLAYS.put=async(...args)=>{const result=await store(...args);
  db.exec('BEGIN');db.exec(readFileSync(new URL('../migrations/0011_odawara_handling_reset_47.sql',import.meta.url),'utf8'));db.exec('COMMIT');
  env.REQUIRED_CLIENT_BUILD=REQUIRED_CLIENT_BUILD;return result;};
 const stale=run({condition:35,build:'0.3.95-community-replays.46'});
 assert.equal((await uploadReplay(stale)).status,503);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
 assert.equal(db.prepare('SELECT count(*) n FROM replay_objects').get().n,0);
 assert.equal(db.prepare('SELECT count(*) n FROM replay_object_deletions').get().n,1);
 await worker.scheduled({},env);assert.equal(objects.size,0);
 const retry=await uploadReplay(stale);assert.equal(retry.status,409);assert.equal((await retry.json()).permanent,true);
});

test('configured exact release rejects both sides of its version and cached policy reads are read-only',async()=>{
 env.REQUIRED_CLIENT_BUILD=REQUIRED_CLIENT_BUILD;
 await call('/api/v1/register',{token:device});
 await call('/api/v1/snapshot?ruleset=d3-community-v1'); // Populate the derived cache first.
 const before=db.prepare('SELECT total_changes() n').get().n;
 const health=await(await call('/health')).json();assert.equal(health.requiredBuild,REQUIRED_CLIENT_BUILD);
 const snapshot=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();assert.equal(snapshot.requiredBuild,REQUIRED_CLIENT_BUILD);assert.equal(snapshot.epoch,1);
 assert.equal(db.prepare('SELECT total_changes() n').get().n,before);
 for(const build of ['0.3.95-community-replays.32','0.3.95-community-replays.35','0.3.95-community-replays.36','0.3.95-community-replays.37','0.3.95-community-replays.38','0.3.95-community-replays.39','0.3.95-community-replays.40','0.3.95-community-replays.41','0.3.95-community-replays.42','0.3.95-community-replays.43','0.3.95-community-replays.44','0.3.95-community-replays.45','0.3.95-community-replays.46','0.3.95-community-replays.47','0.3.95-community-replays.48','0.3.95-community-replays.49','0.3.95-community-replays.50','0.3.95-community-replays.51','0.3.95-community-replays.52','0.3.95-community-replays.53','0.3.95-community-replays.54','0.3.95-community-replays.55','0.3.95-community-replays.57'])assert.equal((await uploadReplay(run({build}))).status,409);
 assert.equal((await uploadReplay(run())).status,200);
});

test('shared snapshot retains current build policy and separate v1/v2 replay compatibility',async()=>{
 await call('/api/v1/register',{token:device});await uploadReplay(run());
 const first=await(await call('/api/v2/snapshot?ruleset=d3-community-v1&imports=1')).json();
 assert.equal(first.entries[0].replayAvailable,true);
 const cached=db.prepare('SELECT * FROM leaderboard_snapshots').all();
 env.DISABLE_REPLAYS='true';env.REQUIRED_CLIENT_BUILD='0.3.95-community-replays.999';
 const modern=await(await call('/api/v2/snapshot?imports=1&ruleset=d3-community-v1&unused=ignored')).json();
 const legacy=await(await call('/api/v1/snapshot?ruleset=d3-community-v1&imports=1')).json();
 assert.equal(modern.entries[0].replayAvailable,false);assert.equal(legacy.entries[0].replayAvailable,true);
 assert.equal(modern.replaysEnabled,false);assert.equal(modern.requiredBuild,env.REQUIRED_CLIENT_BUILD);
 assert.deepEqual(db.prepare('SELECT * FROM leaderboard_snapshots').all(),cached);
 assert.equal((await call('/api/v1/replay?id='+first.entries[0].id)).status,410);
});

test('a warm snapshot never bypasses maintenance, rate limits or ruleset validation',async()=>{
 await call('/api/v2/snapshot?ruleset=d3-community-v1');
 env.DB.prepare=()=>{throw new Error('No database work allowed for these requests');};
 assert.equal((await call('/api/v2/snapshot?ruleset=wrong')).status,409);
 env.PUBLIC_LIMIT={async limit(){return {success:false};}};
 assert.equal((await call('/api/v2/snapshot?ruleset=d3-community-v1')).status,429);
 env.SERVICE_OFFLINE='true';
 assert.equal((await call('/api/v2/snapshot?ruleset=d3-community-v1')).status,503);
});

test('exact upload policy preserves historical scores, current season and replay downloads',async()=>{
 await call('/api/v1/register',{token:device});
 const historical=run();assert.equal((await uploadReplay(historical)).status,200);
 db.prepare('UPDATE runs SET build=? WHERE id=?').run('0.3.95-community-replays.30',historical.id);
 const rowBefore=db.prepare('SELECT * FROM runs WHERE id=?').get(historical.id);
 await call('/api/v1/snapshot?ruleset=d3-community-v1'); // Only the derived cache is written on a miss.
 const changesBefore=db.prepare('SELECT total_changes() n').get().n;
 const board=await(await call('/api/v1/board?condition=0&weather=0')).json();
 const snapshot=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();
 for(const result of [board,snapshot]){assert.equal(result.epoch,1);assert.equal(result.entries.length,1);assert.equal(result.entries[0].id,historical.id);assert.equal(result.entries[0].build,'0.3.95-community-replays.30');}
 assert.equal((await call('/api/v1/replay?id='+historical.id)).status,200);
 assert.equal((await uploadReplay({...historical,build:'0.3.95-community-replays.30'})).status,409);
 assert.deepEqual(db.prepare('SELECT * FROM runs WHERE id=?').get(historical.id),rowBefore);
 assert.equal(db.prepare('SELECT total_changes() n').get().n,changesBefore);
 assert.equal(db.prepare("SELECT value FROM settings WHERE key='epoch'").get().value,'1');
});

test('replay-only season migration deletes times and recordings, preserves identities and bans, rejects stale queues',async()=>{
 const player=await(await call('/api/v1/register',{token:device})).json();
 const previous=run();await uploadReplay(previous);
 const legacy=run({imported:1});await seedOld(legacy);
 db.prepare('INSERT INTO replays(run_id,data) VALUES (?,?)').run(legacy.id,new Uint8Array(44));
 db.prepare('UPDATE devices SET blocked=1 WHERE id=?').run(player.player);
 db.exec('BEGIN');db.exec(readFileSync(new URL('../migrations/0005_replay_only_season.sql',import.meta.url),'utf8'));db.exec('COMMIT');
 for(const table of ['runs','replays','replay_chunks'])assert.equal(db.prepare(`SELECT count(*) n FROM ${table}`).get().n,0);
 assert.equal(db.prepare('SELECT blocked FROM devices WHERE id=?').get(player.player).blocked,1);
 assert.equal(db.prepare("SELECT value FROM settings WHERE key='epoch'").get().value,'2');
 assert.equal(db.prepare("SELECT count(*) n FROM audit WHERE action='delete all records'").get().n,1);
 assert.equal((await call('/api/v1/replay?id='+previous.id)).status,404);
 assert.equal((await uploadReplay(run({epoch:2}))).status,403);
 db.prepare('UPDATE devices SET blocked=0 WHERE id=?').run(player.player);
 assert.equal((await uploadReplay(previous)).status,409);
 assert.equal((await uploadReplay(run({epoch:2,build:'0.3.94-player-replays.4'}))).status,409);
 assert.equal((await uploadReplay(run({epoch:2,imported:1}))).status,400);
 assert.equal((await uploadReplay(run({epoch:2}))).status,200);
 const board=await(await call('/api/v1/snapshot?ruleset=d3-community-v1&imports=1')).json();
 assert.equal(board.epoch,2);assert.equal(board.entries.length,1);assert.equal(board.entries[0].replayAvailable,true);
});

test('compressed detailed replay preserves every RPM and pose bit through multiple storage chunks',async()=>{
 await call('/api/v1/register',{token:device});const x=run({ticks6000:3500000,splits:[500000,1500000,2500000,3500000]}),raw=replayFor(x),v=new DataView(raw.buffer);
 let seed=1234567;for(let i=0;i<35000;i++)for(const field of [1,2,3,4,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23]){seed=(Math.imul(seed,1664525)+1013904223)>>>0;v.setFloat32(96+i*160+field*4,seed/4294967296*100,true);}
 const compressed=await compressReplay(raw);assert.ok(compressed.length>1000000);assert.deepEqual(await decodeReplay(compressed),raw);
 assert.equal((await uploadReplay(x,compressed)).status,200);assert.ok(db.prepare('SELECT count(*) n FROM replay_chunks').get().n>1);
 const a=await login(),res=await call('/api/admin/replay?id='+x.id+'&format=package',null,a),data=new Uint8Array(await res.arrayBuffer()),size=new DataView(data.buffer).getUint32(0,true);
 assert.deepEqual(await decodeReplay(data.subarray(4+size)),raw);
 const publicResponse=await call('/api/v1/replay?id='+x.id);
 assert.equal(publicResponse.status,200);assert.deepEqual(new Uint8Array(await publicResponse.arrayBuffer()),data);
});
test('missing single simulation frames, invalid RPM and compressed expansion errors are rejected',async()=>{
 await call('/api/v1/register',{token:device});const x=run();
 for(const mutate of [b=>{new DataView(b.buffer).setUint32(256,3,true);return b;},b=>{new DataView(b.buffer).setFloat32(124,Infinity,true);return b;},b=>{new DataView(b.buffer).setUint32(0,0x31524449,true);return b;}])assert.equal((await uploadReplay(x,mutate(replayFor(x)))).status,400);
 const compressed=await compressReplay(replayFor(x));new DataView(compressed.buffer).setUint32(4,96,true);assert.equal((await uploadReplay(x,compressed)).status,400);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
});

test('activity surveys require an authenticated unblocked installation and valid bounded counts',async()=>{
 const activity={online:12,queuing:3,racing:6,age:0,limited:false};
 assert.deepEqual(await(await call('/api/v1/activity')).json(),{available:false});
 assert.equal((await call('/api/v1/activity',activity)).status,401);
 assert.equal((await call('/api/v1/activity',activity,auth())).status,401);
 await call('/api/v1/register',{token:device});
 for(const extra of [{online:0},{online:52},{online:51},{queuing:-1},{queuing:8,racing:6},{age:31},{age:-1},{age:1.5},{limited:1}])assert.equal((await call('/api/v1/activity',{...activity,...extra},auth())).status,400);
 assert.equal((await call('/api/v1/activity',activity,auth())).status,200);
 const result=await(await call('/api/v1/activity')).json();
 assert.equal(result.available,true);assert.equal(result.online,12);assert.equal(result.queuing,3);assert.equal(result.racing,6);assert.equal(result.limited,false);assert.ok(result.validFor>40&&result.validFor<=45);
 assert.deepEqual(Object.keys(result).sort(),['available','generatedAt','limited','online','queuing','racing','validFor'].sort());
 db.prepare('UPDATE devices SET blocked=1').run();
 assert.equal((await call('/api/v1/activity',activity,auth())).status,403);
});
test('activity surveys are not summed, cannot overwrite newer observations and expire',async()=>{
 await call('/api/v1/register',{token:device});
 const activity={online:4,queuing:1,racing:2,age:0,limited:false};
 await call('/api/v1/activity',activity,auth());await call('/api/v1/activity',activity,auth());
 assert.equal((await(await call('/api/v1/activity')).json()).online,4);
 await call('/api/v1/activity',{...activity,online:20,age:20},auth());
 assert.equal((await(await call('/api/v1/activity')).json()).online,4);
 await call('/api/v1/activity',{...activity,online:51,limited:true},auth());
 assert.equal((await(await call('/api/v1/activity')).json()).limited,true);
 for(const generatedAt of [Math.floor(Date.now()/1000)-45,Math.floor(Date.now()/1000)+100]){
  db.prepare("UPDATE settings SET value=? WHERE key='online_activity'").run(JSON.stringify({...activity,generatedAt}));
  assert.deepEqual(await(await call('/api/v1/activity')).json(),{available:false});
 }
});

test('EOS activity is authenticated and isolated from legacy Steam surveys',async()=>{
 const activity={online:150,queuing:20,racing:80,age:0,limited:false};
 assert.deepEqual(await(await call('/api/v2/activity')).json(),{available:false});
 assert.equal((await call('/api/v2/activity',activity)).status,401);
 assert.equal((await call('/api/v2/activity',activity,auth())).status,401);
 await call('/api/v1/register',{token:device});
 await call('/api/v1/activity',{online:15,queuing:0,racing:0,age:0,limited:false},auth());
 assert.deepEqual(await(await call('/api/v2/activity')).json(),{available:false});
 assert.equal((await call('/api/v2/activity',activity,auth())).status,200);
 await call('/api/v1/activity',{online:30,queuing:2,racing:6,age:0,limited:false},auth());
 const result=await(await call('/api/v2/activity')).json();
 assert.equal(result.online,150);assert.equal(result.queuing,20);assert.equal(result.racing,80);
 assert.equal((await(await call('/api/v1/activity')).json()).online,30);
 assert.deepEqual(Object.keys(result).sort(),['available','generatedAt','limited','online','queuing','racing','validFor'].sort());
 db.prepare('UPDATE devices SET blocked=1').run();
 assert.equal((await call('/api/v2/activity',activity,auth())).status,403);
 assert.ok(readFileSync(new URL('../src/index.html',import.meta.url),'utf8').includes("fetch('/api/v2/activity'"));
});

test('EOS activity bounds, expiry and newest-survey semantics are preserved',async()=>{
 await call('/api/v1/register',{token:device});
 const activity={online:200,queuing:80,racing:120,age:0,limited:true};
 for(const extra of [{online:-1},{online:201},{online:2.5},{queuing:-1},{queuing:100},{age:31},{age:-1},{age:1.5},{limited:1}])assert.equal((await call('/api/v2/activity',{...activity,...extra},auth())).status,400);
 assert.equal((await call('/api/v2/activity',activity,auth())).status,200);
 await call('/api/v2/activity',activity,auth());
 await call('/api/v2/activity',{online:3,queuing:1,racing:2,age:20,limited:false},auth());
 let result=await(await call('/api/v2/activity')).json();
 assert.equal(result.online,200);assert.equal(result.limited,true);assert.ok(result.validFor>40&&result.validFor<=45);
 for(const generatedAt of [Math.floor(Date.now()/1000)-45,Math.floor(Date.now()/1000)+100]){
  db.prepare("UPDATE settings SET value=? WHERE key='online_activity_eos'").run(JSON.stringify({...activity,generatedAt}));
  assert.deepEqual(await(await call('/api/v2/activity')).json(),{available:false});
 }
 db.prepare("DELETE FROM settings WHERE key='online_activity_eos'").run();
 assert.equal((await call('/api/v2/activity',{online:0,queuing:0,racing:0,age:0,limited:false},auth())).status,200);
 result=await(await call('/api/v2/activity')).json();assert.equal(result.available,true);assert.equal(result.online,0);
});

test('object-backed upload appears immediately in both boards without growing replay tables',async()=>{
 const objects=objectStorage();await call('/api/v1/register',{token:device});
 const x=run(),raw=replayFor(x);
 assert.equal((await uploadReplay(x,raw)).status,200);
 assert.equal(objects.size,1);
 assert.equal(db.prepare('SELECT count(*) n FROM replay_chunks').get().n,0);
 assert.equal(db.prepare('SELECT count(*) n FROM replays').get().n,0);
 for(const path of ['/api/v1/board?condition=0&weather=0','/api/v1/snapshot?ruleset=d3-community-v1']){
  const response=await call(path);assert.equal(response.headers.get('Cache-Control'),'no-store');
  const data=await response.json();assert.equal(data.entries[0].id,x.id);assert.equal(data.entries[0].replayAvailable,true);
 }
 assert.deepEqual(await downloadedRaw(x.id),raw);
 assert.equal((await uploadReplay(x,raw)).status,200);assert.equal(objects.size,1);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,1);
 assert.equal((await(await call('/health')).json()).replayStorage,'object');
});

test('object write failure is retryable and never publishes a score without its replay',async()=>{
 objectStorage();await call('/api/v1/register',{token:device});
 const put=env.REPLAYS.put;env.REPLAYS.put=async()=>{throw Error('Storage unavailable');};
 const x=run();assert.equal((await uploadReplay(x)).status,503);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
 env.REPLAYS.put=put;assert.equal((await uploadReplay(x)).status,200);
 assert.deepEqual(await downloadedRaw(x.id),replayFor(x));
});

test('SQL failure after durable replay write can be retried without duplicating objects or scores',async()=>{
 const objects=objectStorage();await call('/api/v1/register',{token:device});
 const batch=env.DB.batch;env.DB.batch=async()=>{throw Error('database or disk is full');};
 const x=run();assert.equal((await uploadReplay(x)).status,503);assert.equal(objects.size,1);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
 env.DB.batch=batch;assert.equal((await uploadReplay(x)).status,200);assert.equal(objects.size,1);
 assert.deepEqual(await downloadedRaw(x.id),replayFor(x));
});

test('object-backed replays preserve moderation and reject conflicting duplicate IDs',async()=>{
 const objects=objectStorage();await call('/api/v1/register',{token:device});
 const x=run();await uploadReplay(x);const original=[...objects.values()][0].slice();
 assert.equal((await uploadReplay({...x,points:123})).status,409);
 assert.deepEqual([...objects.values()][0],original);
 const a=await login();await call('/api/admin/run',{id:x.id,value:1,reason:'Under review'},a);
 assert.equal((await call('/api/v1/replay?id='+x.id)).status,404);
 assert.deepEqual(await downloadedRaw(x.id,a),replayFor(x));
 await call('/api/admin/run',{id:x.id,value:0,reason:'Review complete'},a);
 db.prepare('UPDATE devices SET blocked=1').run();
 assert.equal((await call('/api/v1/replay?id='+x.id)).status,404);
 db.prepare('UPDATE devices SET blocked=0').run();
 assert.deepEqual(await downloadedRaw(x.id),replayFor(x));
});

const move=(id,headers)=>call('/api/admin/replay-storage',{id,confirm:'MOVE REPLAY TO OBJECT STORAGE',reason:'Separate replay storage'},headers);

test('legacy replay migration preserves exact metadata and bytes and safely repeats',async()=>{
 await call('/api/v1/register',{token:device});const x=run();await uploadReplay(x);
 const before={...db.prepare('SELECT * FROM runs').get()},raw=replayFor(x),objects=objectStorage();
 assert.deepEqual(await downloadedRaw(x.id),raw); // legacy fallback before migration
 const a=await login();const response=await move(x.id,a);
 assert.equal(response.status,200);assert.equal((await response.json()).alreadyMoved,false);
 assert.equal(objects.size,1);assert.equal(db.prepare('SELECT count(*) n FROM replay_chunks').get().n,0);
 assert.deepEqual({...db.prepare('SELECT * FROM runs').get()},before);
 assert.deepEqual(await downloadedRaw(x.id),raw);
 assert.equal((await(await move(x.id,a)).json()).alreadyMoved,true);
 assert.equal(db.prepare('SELECT count(*) n FROM audit').get().n,1);
 assert.equal(db.prepare("SELECT value FROM settings WHERE key='epoch'").get().value,'1');
});

test('migration refuses missing, truncated and damaged object copies without deleting original',async()=>{
 await call('/api/v1/register',{token:device});const x=run();await uploadReplay(x);
 const objects=objectStorage(),a=await login(),get=env.REPLAYS.get;
 for(const mode of ['missing','truncated','damaged']){
  env.REPLAYS.get=async key=>{
   if(mode==='missing')return null;
   const value=objects.get(key).slice();if(mode==='damaged')value[value.length-1]^=1;
   return {size:mode==='truncated'?value.length-1:value.length,async arrayBuffer(){return value.buffer;}};
  };
  assert.equal((await move(x.id,a)).status,503);
  assert.ok(db.prepare('SELECT count(*) n FROM replay_chunks').get().n>0);
  assert.equal(db.prepare('SELECT count(*) n FROM audit').get().n,0);
 }
 env.REPLAYS.get=get;assert.equal((await move(x.id,a)).status,200);
 assert.deepEqual(await downloadedRaw(x.id),replayFor(x));
});

test('migration requires admin authentication, same origin, confirmation and configured storage',async()=>{
 await call('/api/v1/register',{token:device});const x=run();await uploadReplay(x);
 assert.equal((await move(x.id,{Origin:'https://example.test'})).status,401);
 const a=await login();assert.equal((await move(x.id,{...a,Origin:'https://evil.test'})).status,403);
 assert.equal((await call('/api/admin/replay-storage',{id:x.id},a)).status,400);
 assert.equal((await move(x.id,a)).status,503); // R2 disabled
 assert.ok(db.prepare('SELECT count(*) n FROM replay_chunks').get().n>0);
 objectStorage();assert.equal((await move(crypto.randomUUID(),a)).status,404);
});

test('migration SQL failure leaves both copies valid for retry',async()=>{
 await call('/api/v1/register',{token:device});const x=run();await uploadReplay(x);
 const objects=objectStorage(),a=await login(),batch=env.DB.batch;
 env.DB.batch=async()=>{throw Error('write failed');};
 assert.equal((await move(x.id,a)).status,503);assert.equal(objects.size,1);
 assert.ok(db.prepare('SELECT count(*) n FROM replay_chunks').get().n>0);
 assert.deepEqual(await downloadedRaw(x.id),replayFor(x));
 env.DB.batch=batch;assert.equal((await move(x.id,a)).status,200);
});

test('object keys isolate owners, content and alternate compressed lengths during upload races',()=>{
 const row={id:crypto.randomUUID(),device_id:crypto.randomUUID(),replay_sha256:'a'.repeat(64),replay_size:1234};
 const key=replayKey(row);
 for(const change of [{id:crypto.randomUUID()},{device_id:crypto.randomUUID()},{replay_sha256:'b'.repeat(64)},{replay_size:1235}])assert.notEqual(replayKey({...row,...change}),key);
 for(const change of [{id:'../bad'},{device_id:'x'},{replay_sha256:'bad'},{replay_size:0}])assert.throws(()=>replayKey({...row,...change}));
});

const shortRun=(car,ticks=120000,extra={})=>run({car,ticks6000:ticks,splits:[20000,40000,ticks,0],...extra});
async function uploadFor(x,player){
 const token=player.toString(16).padStart(64,'0');
 await call('/api/v1/register',{token});
 return uploadReplay(x,replayFor(x),{Authorization:'Bearer '+token});
}
async function topTenFixture(){
 const objects=objectStorage();env.RETAIN_TOP_TEN='true';await call('/api/v1/register',{token:device});
 const entries=[];for(let i=0;i<10;i++){const x=shortRun(0,100000+i*1000);entries.push(x);assert.equal((await uploadFor(x,i+1)).status,200);}
 return {objects,entries};
}

test('top ten accepts every valid submission but stores no score or replay below the cutoff',async()=>{
 const {objects}=await topTenFixture();
 const x=shortRun(0,120000),response=await uploadReplay(x);
 assert.equal(response.status,200);assert.equal((await response.json()).retained,false);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,10);assert.equal(objects.size,10);
 assert.equal(db.prepare('SELECT count(*) n FROM replay_objects').get().n,10);
 assert.equal((await uploadReplay(x)).status,200);assert.equal(objects.size,10);
});

test('a future faster score displaces a time outside both the model and overall top tens',async()=>{
 const {objects,entries}=await topTenFixture(),x=shortRun(0,90000);
 const response=await uploadReplay(x);assert.equal(response.status,200);assert.equal((await response.json()).retained,true);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,10);assert.equal(objects.size,10);
 assert.equal(db.prepare('SELECT id FROM runs WHERE id=?').get(entries[9].id),undefined);
 assert.equal((await call('/api/v1/replay?id='+entries[9].id)).status,404);
 const board=await(await call('/api/v1/board?condition=0&weather=0')).json();assert.equal(board.entries[0].id,x.id);assert.equal(board.entries.length,10);
 assert.equal((await(await call('/api/v1/board?condition=0&weather=0&car=9')).json()).entries.length,0);
 assert.deepEqual(await downloadedRaw(x.id),replayFor(x));
 const a=await login();assert.equal((await call('/api/admin/replay?id='+entries[9].id,null,a)).status,404);
});

test('same player/car improvement replaces its old best and slower repeats never consume slots',async()=>{
 const {objects,entries}=await topTenFixture();
 assert.equal((await(await uploadFor(shortRun(0,105000),5)).json()).retained,false);
 const improved=shortRun(0,80000);assert.equal((await(await uploadFor(improved,5)).json()).retained,true);
 assert.equal(db.prepare('SELECT id FROM runs WHERE id=?').get(entries[4].id),undefined);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,10);assert.equal(objects.size,10);
});

test('top ten is independent for each direction and weather, across all cars',async()=>{
 const {objects}=await topTenFixture();
 for(const extra of [{condition:1},{weather:1},{condition:2},{condition:30},{condition:31,weather:1}]){
  const x=shortRun(12,200000,extra);assert.equal((await(await uploadReplay(x)).json()).retained,true);
  const board=await(await call(`/api/v1/board?condition=${x.condition}&weather=${x.weather}`)).json();assert.equal(board.entries.length,1);assert.equal(board.entries[0].id,x.id);
 }
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,15);assert.equal(objects.size,15);
});

test('cutoff is rechecked atomically if a faster submission arrives during object upload',async()=>{
 const {objects}=await topTenFixture(),put=env.REPLAYS.put;
 let raced=false;
 env.REPLAYS.put=async(...args)=>{const result=await put(...args);if(!raced){raced=true;assert.equal((await uploadFor(shortRun(0,80000),11)).status,200);}return result;};
 const x=shortRun(0,108500); // initially beats #10, but not after the competing score
 assert.equal((await(await uploadReplay(x)).json()).retained,false);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,10);assert.equal(objects.size,10);
 assert.equal(db.prepare('SELECT id FROM runs WHERE id=?').get(x.id),undefined);
});

test('failed object deletion never delays the score and is retried by maintenance',async()=>{
 const {objects}=await topTenFixture(),remove=env.REPLAYS.delete;
 env.REPLAYS.delete=async()=>{throw Error('Temporary object outage');};
 const x=shortRun(0,80000);assert.equal((await(await uploadReplay(x)).json()).retained,true);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,10);assert.equal(objects.size,11);
 assert.equal(db.prepare('SELECT count(*) n FROM replay_object_deletions').get().n,1);
 env.REPLAYS.delete=remove;await worker.scheduled({},env);
 assert.equal(objects.size,10);assert.equal(db.prepare('SELECT count(*) n FROM replay_object_deletions').get().n,0);
 assert.deepEqual(await downloadedRaw(x.id),replayFor(x));
});

test('explicit retention purge removes legacy blobs but keeps the exact previewed top ten',async()=>{
 await call('/api/v1/register',{token:device});const entries=[];
 for(let i=0;i<15;i++){const x=shortRun(0,100000+i*1000);entries.push(x);await uploadFor(x,i+1);}
 const a=await login(),before=new Map(db.prepare('SELECT * FROM runs').all().map(r=>[r.id,{...r}]));
 const preview=await(await call('/api/admin/retention',null,a)).json();assert.equal(preview.keep.length,10);assert.equal(preview.remove,5);
 const body={confirm:'PERMANENTLY KEEP ONLY TOP TEN'};
 assert.equal((await call('/api/admin/retention',{confirm:'wrong'},a)).status,400);
 env.RETAIN_TOP_TEN='true';objectStorage();
 assert.equal((await call('/api/admin/retention',body,{Origin:'https://example.test'})).status,401);
 assert.equal((await call('/api/admin/retention',body,{...a,Origin:'https://evil.test'})).status,403);
 assert.equal((await call('/api/admin/retention',body,a)).status,200);
 const remaining=db.prepare('SELECT * FROM runs').all();assert.equal(remaining.length,10);
 assert.deepEqual(remaining.map(r=>r.id).sort(),preview.keep.sort());
 for(const row of remaining)assert.deepEqual({...row},before.get(row.id));
 assert.equal(db.prepare('SELECT count(DISTINCT run_id) n FROM replay_chunks').get().n,10);
 assert.equal(db.prepare('SELECT count(*) n FROM replay_object_deletions').get().n,0);
 assert.equal((await(await call('/api/admin/retention',null,a)).json()).remove,0);
});

test('lost object-write acknowledgement leaves no score and its unclaimed replay is collected',async()=>{
 const objects=objectStorage();await call('/api/v1/register',{token:device});const put=env.REPLAYS.put;
 env.REPLAYS.put=async(...args)=>{await put(...args);throw Error('Object acknowledgement lost');};
 const x=shortRun(0);assert.equal((await uploadReplay(x)).status,503);
 assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);assert.equal(objects.size,1);
 await worker.scheduled({},env);assert.equal(objects.size,0);
 env.REPLAYS.put=put;assert.equal((await uploadReplay(x)).status,200);
 assert.deepEqual(await downloadedRaw(x.id),replayFor(x));assert.equal(objects.size,1);
});

test('model top tens survive outside the overall top ten and remain visible on the website',async()=>{
 const {objects,entries}=await topTenFixture();
 const models=[];
 for(let i=0;i<11;i++){
  const x=shortRun(1,200000+i*1000);models.push(x);
  assert.equal((await(await uploadFor(x,20+i)).json()).retained,i<10);
 }
 const overall=await(await call('/api/v1/board?condition=0&weather=0')).json();
 const model=await(await call('/api/v1/board?condition=0&weather=0&car=1')).json();
 assert.deepEqual(overall.entries.map(x=>x.id),entries.map(x=>x.id));
 assert.deepEqual(model.entries.map(x=>x.id),models.slice(0,10).map(x=>x.id));
 assert.equal(objects.size,20);
 const snapshot=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();
 assert.ok(snapshot.entries.some(x=>x.id===models[0].id));
 await worker.scheduled({},env);assert.equal(objects.size,20);
 assert.deepEqual(await downloadedRaw(models[9].id),replayFor(models[9]));
 const faster=shortRun(1,90000);assert.equal((await(await uploadFor(faster,40)).json()).retained,true);
 assert.equal((await call('/api/v1/replay?id='+models[9].id)).status,404);
 assert.equal((await call('/api/v1/replay?id='+entries[9].id)).status,200);
 assert.equal(objects.size,20);
});

test('maintenance keeps boards readable and submissions retryable without changing data',async()=>{
 const {objects}=await topTenFixture();env.MAINTENANCE='true';
 const response=await uploadReplay(shortRun(0,80000));
 assert.equal(response.status,503);assert.equal(response.headers.get('Retry-After'),'60');
 assert.equal((await call('/api/v1/register',{token:'c'.repeat(64)})).status,503);
 assert.equal((await call('/api/v1/board?condition=0&weather=0')).status,200);
 assert.equal((await(await call('/health')).json()).maintenance,true);
 await worker.scheduled({},env);assert.equal(objects.size,10);
 delete env.MAINTENANCE;
 assert.equal((await(await uploadReplay(shortRun(0,80000))).json()).retained,true);
});

test('full outage blocks all service routes before storage or identity verification and is reversible',async()=>{
 await call('/api/v1/register',{token:device});
 const originalDb=env.DB;
 env.SERVICE_OFFLINE='true';
 env.DB={prepare(){throw new Error('Storage must not be accessed while offline');}};
 env.REPLAYS={list(){throw new Error('Replay storage must not be accessed while offline');}};
 for(const path of ['/','/admin','/api/v1/board?condition=0&weather=0','/api/v2/snapshot?ruleset=d3-community-v1','/api/v2/activity','/api/admin/online-players','/unknown']){
  const response=await call(path);
  assert.equal(response.status,503,path);
  assert.equal(response.headers.get('Retry-After'),'60');
  assert.equal(response.headers.get('Cache-Control'),'no-store');
  if(path==='/')assert.match(await response.text(),/Temporarily offline/);
 }
 for(const path of ['/api/v1/register','/api/v3/runs','/api/v1/online/player','/api/admin/login']){
  const response=await worker.fetch(new Request('https://example.test'+path,{method:'POST',body:'invalid json'}),env);
  assert.equal(response.status,503,path);
  assert.equal((await response.json()).code,'service_maintenance');
 }
 const health=await(await call('/health')).json();
 assert.equal(health.ok,false);assert.equal(health.offline,true);assert.equal(health.maintenance,true);
 await worker.scheduled({},env);
 env.SERVICE_OFFLINE='false';env.DB=originalDb;delete env.REPLAYS;
 assert.equal((await call('/api/v1/board?condition=0&weather=0')).status,200);
 assert.equal((await(await call('/health')).json()).offline,false);
 assert.equal(db.prepare('SELECT count(*) n FROM devices').get().n,1);
});

function historicalSource(){
 const historical=new DatabaseSync(':memory:');
 for(const table of ['runs','replays','replay_chunks']){
  const columns=db.prepare('PRAGMA table_info('+table+')').all();
  historical.exec('CREATE TABLE '+table+' ('+columns.map(x=>x.name+' '+x.type).join(',')+')');
  const insert=historical.prepare('INSERT INTO '+table+' VALUES ('+columns.map(()=>'?').join(',')+')');
  for(const row of db.prepare('SELECT * FROM '+table).all())insert.run(...columns.map(x=>row[x.name]));
 }
 const wrap=(sql,args=[])=>({bind(...args){return wrap(sql,args);},async first(){return historical.prepare(sql).get(...args)||null;},async all(){return {results:historical.prepare(sql).all(...args)};}});
 env.SOURCE={prepare:wrap};return historical;
}
async function recoveryFixture(){
 await call('/api/v1/register',{token:device});const x=shortRun(1);await uploadReplay(x);
 const original={...db.prepare('SELECT * FROM runs WHERE id=?').get(x.id)},historical=historicalSource();
 db.exec('DELETE FROM runs; DELETE FROM replay_object_deletions');
 const objects=objectStorage();env.RETAIN_TOP_TEN='true';
 return {x,original,historical,objects};
}

test('recovery restores exact metadata and a verified replay without changing the historical source',async()=>{
 const {x,original,historical,objects}=await recoveryFixture();
 try{
  assert.equal((await recoverRun(env,x.id)).status,'recovered');
  assert.deepEqual({...db.prepare('SELECT * FROM runs WHERE id=?').get(x.id)},original);
  assert.deepEqual(await downloadedRaw(x.id),replayFor(x));
  assert.equal((await recoverRun(env,x.id)).status,'already_present');assert.equal(objects.size,1);
  assert.equal(historical.prepare('SELECT count(*) n FROM replay_chunks').get().n,1);
  assert.equal(db.prepare('SELECT count(*) n FROM replay_chunks').get().n,0);
 }finally{historical.close();}
});

test('recovery preserves current moderation and refuses conflicting existing scores',async()=>{
 const {x,historical,original}=await recoveryFixture();
 try{
  db.prepare('UPDATE devices SET blocked=1 WHERE id=?').run(original.device_id);
  assert.equal((await recoverRun(env,x.id)).status,'ineligible');
  db.exec('UPDATE devices SET blocked=0');await recoverRun(env,x.id);
  db.prepare('UPDATE runs SET points=1 WHERE id=?').run(x.id);
  await assert.rejects(recoverRun(env,x.id),/refusing to overwrite/);
  assert.equal(db.prepare('SELECT points FROM runs WHERE id=?').get(x.id).points,1);
 }finally{historical.close();}
});

test('recovery with a corrupt source or failed readback cannot publish a broken replay',async()=>{
 const {x,historical,original,objects}=await recoveryFixture();
 try{
  historical.prepare('UPDATE runs SET replay_sha256=? WHERE id=?').run('0'.repeat(64),x.id);
  await assert.rejects(recoverRun(env,x.id),/Source replay verification/);assert.equal(objects.size,0);
  historical.prepare('UPDATE runs SET replay_sha256=? WHERE id=?').run(original.replay_sha256,x.id);
  const get=env.REPLAYS.get;env.REPLAYS.get=async()=>null;
  await assert.rejects(recoverRun(env,x.id),/readback/);
  assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
  assert.equal(db.prepare('SELECT count(*) n FROM replay_object_deletions').get().n,1);
  env.REPLAYS.get=get;await worker.scheduled({},env);
  assert.equal(objects.size,0);assert.equal((await recoverRun(env,x.id)).status,'recovered');
  assert.equal(historical.prepare('SELECT count(*) n FROM replay_chunks').get().n,1);
 }finally{historical.close();}
});

test('recovery transaction failures preserve the source and cannot remove another committed replay',async()=>{
 const {x,historical,objects}=await recoveryFixture();
 try{
  const batch=env.DB.batch;env.DB.batch=async()=>{throw Error('database write failed');};
  await assert.rejects(recoverRun(env,x.id),/database write failed/);
  assert.equal(db.prepare('SELECT count(*) n FROM runs').get().n,0);
  env.DB.batch=batch;assert.equal((await recoverRun(env,x.id)).status,'recovered');
  assert.equal(objects.size,2);await worker.scheduled({},env);assert.equal(objects.size,1);
  assert.deepEqual(await downloadedRaw(x.id),replayFor(x));
  assert.equal(historical.prepare('SELECT count(*) n FROM replay_chunks').get().n,1);
 }finally{historical.close();}
});

// Shared paints remain appearance-only and use the existing replay word.
test('all shared car paints validate and out-of-range paint is rejected',async()=>{
 const {validateReplay}=await import('../src/replay.mjs');
 const x=run(),bytes=replayFor(x);
 for(const color of [0,7,15,16,92]){new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength).setUint32(36,color,true);assert.doesNotThrow(()=>validateReplay(bytes,x));}
 for(const color of [93,0xffffffff]){new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength).setUint32(36,color,true);assert.throws(()=>validateReplay(bytes,x),/appearance/);}
});

const disableReplayStorage=()=>db.exec(readFileSync(new URL('../migrations/0013_disable_leaderboard_replays.sql',import.meta.url),'utf8'));
const submitTime=x=>call('/api/v3/runs',x,auth());
test('time-only JSON submissions preserve precision, authenticate, and never access object storage',async()=>{
 await call('/api/v1/register',{token:device});env.DISABLE_REPLAYS='true';disableReplayStorage();
 env.REPLAYS={async put(){throw Error('must not store');},async get(){throw Error('must not read');}};
 const x=run();const response=await submitTime(x);assert.equal(response.status,200);assert.equal((await response.json()).replay,false);
 assert.equal((await submitTime(x)).status,200);assert.equal(db.prepare('SELECT COUNT(*) n FROM runs').get().n,1);
 assert.equal(db.prepare('SELECT replay_size FROM runs').get().replay_size,0);
 const data=await(await call('/api/v2/snapshot?ruleset=d3-community-v1')).json();
 assert.equal(data.entries[0].ticks6000,x.ticks6000);assert.equal(data.entries[0].replayAvailable,false);assert.equal(data.replaysEnabled,false);
 assert.equal((await call('/api/v3/runs',run())).status,401);
 assert.equal((await submitTime({...x,ticks6000:x.ticks6000+1,splits:[300000,600000,900000,x.ticks6000+1]})).status,409);
 assert.equal((await submitTime(run({imported:1}))).status,400);
 for(const bad of [{build:'0.3.95-community-replays.49'},{epoch:2},{car:35},{mode:1},{splits:[0,0,0,0]}])assert.notEqual((await submitTime(run(bad))).status,200);
 for(const table of ['replays','replay_chunks','replay_objects'])assert.equal(db.prepare('SELECT COUNT(*) n FROM '+table).get().n,0);
});
test('time-only mode rejects blocked installations, limits writes and keeps exact build policy',async()=>{
 await call('/api/v1/register',{token:device});env.DISABLE_REPLAYS='true';
 db.exec('UPDATE devices SET blocked=1');assert.equal((await submitTime(run())).status,403);
 db.exec('UPDATE devices SET blocked=0');env.WRITE_LIMIT={async limit(){return {success:false};}};
 assert.equal((await submitTime(run())).status,429);assert.equal(db.prepare('SELECT COUNT(*) n FROM runs').get().n,0);
});
test('legacy uploads discard recordings but still commit and acknowledge times',async()=>{
 await call('/api/v1/register',{token:device});env.DISABLE_REPLAYS='true';const objects=objectStorage();disableReplayStorage();
 const x=run();assert.equal((await uploadReplay(x,new Uint8Array([1,2,3]))).status,200);
 assert.equal(objects.size,0);assert.equal((await uploadReplay(x,new Uint8Array([4,5]))).status,200);
 assert.equal((await uploadReplay({...x,points:1})).status,409);
});
test('metadata prefix reader handles fragmented boundaries and cancels without reading replay bytes',async()=>{
 const x=run(),json=new TextEncoder().encode(JSON.stringify(x)),prefix=new Uint8Array(4+json.length);new DataView(prefix.buffer).setUint32(0,json.length,true);prefix.set(json,4);
 let reads=0,cancelled=false;
 const stream=new ReadableStream({pull(c){if(reads<prefix.length)c.enqueue(prefix.slice(reads,++reads));else throw Error('Recording must not be read');},cancel(){cancelled=true;}},{highWaterMark:0});
 assert.deepEqual(await legacyRunMetadata(new Request('https://example.test',{method:'POST',body:stream,duplex:'half'})),x);
 assert.equal(cancelled,true);assert.equal(reads,prefix.length);
 await assert.rejects(legacyRunMetadata(new Request('https://example.test',{method:'POST',body:new Uint8Array([2,0,0,0,255,255])})),SyntaxError);
 for(const bytes of [new Uint8Array([1,2]),new Uint8Array([0,0,0,0]),new Uint8Array([255,255,255,255]),new Uint8Array([4,0,0,0,123])]){
  await assert.rejects(legacyRunMetadata(new Request('https://example.test',{method:'POST',body:bytes})),/Invalid/);
 }
});
test('replay removal migration preserves every score and identity while emptying all replay stores',async()=>{
 await call('/api/v1/register',{token:device});const objects=objectStorage(),a=run(),b=run({condition:35,car:3});
 await uploadReplay(a);await uploadReplay(b);
 db.prepare('INSERT INTO replays(run_id,data) VALUES(?,?)').run(a.id,new Uint8Array(44));
 db.prepare('INSERT INTO replay_chunks(run_id,part,data) VALUES(?,?,?)').run(b.id,0,new Uint8Array(44));
 db.prepare('UPDATE runs SET hidden=1,reason=? WHERE id=?').run('kept moderation',b.id);
 const scores=()=>db.prepare('SELECT * FROM runs ORDER BY id').all().map(({replay_size,replay_sha256,...x})=>x);
 const before=scores(),devices=db.prepare('SELECT * FROM devices').all(),settings=db.prepare('SELECT * FROM settings').all();
 disableReplayStorage();disableReplayStorage();
 assert.deepEqual(scores(),before);assert.deepEqual(db.prepare('SELECT * FROM devices').all(),devices);
 for(const x of settings)assert.deepEqual(db.prepare('SELECT * FROM settings WHERE key=?').get(x.key),x);
 for(const table of ['replays','replay_chunks','replay_objects'])assert.equal(db.prepare('SELECT COUNT(*) n FROM '+table).get().n,0);
 assert.equal(db.prepare("SELECT COUNT(*) n FROM runs WHERE replay_size<>0 OR replay_sha256<>''").get().n,0);
 assert.equal(db.prepare("SELECT COUNT(*) n FROM audit WHERE action='disable leaderboard replays'").get().n,1);
 assert.throws(()=>db.prepare('INSERT INTO replay_objects VALUES(?,?)').run(a.id,'replays/v1/stale'),/disabled/);
 assert.throws(()=>db.prepare('INSERT INTO replays VALUES(?,?)').run(a.id,new Uint8Array(44)),/disabled/);
 assert.throws(()=>db.prepare('INSERT INTO replay_chunks VALUES(?,?,?)').run(a.id,0,new Uint8Array(44)),/disabled/);
 assert.throws(()=>db.prepare('UPDATE runs SET replay_size=44 WHERE id=?').run(a.id),/disabled/);
 assert.equal((await uploadReplay(run())).status,503); // stale Worker cannot commit a replay
 env.DISABLE_REPLAYS='true';await worker.scheduled({},env);assert.equal(objects.size,0);
 assert.deepEqual(db.prepare('PRAGMA foreign_key_check').all(),[]);
});
test('disabled downloads cannot access legacy bytes, while old and new clients keep seeing rankings',async()=>{
 await call('/api/v1/register',{token:device});const x=run();await uploadReplay(x);const a=await login();env.DISABLE_REPLAYS='true';
 for(const path of ['/api/v1/replay?id='+x.id,'/api/admin/replay?id='+x.id])assert.equal((await call(path,null,a)).status,410);
 assert.equal((await move(x.id,a)).status,410);
 const old=await(await call('/api/v1/snapshot?ruleset=d3-community-v1')).json();assert.equal(old.entries[0].replayAvailable,true);assert.equal(old.replaysEnabled,false);
 for(const path of ['/api/v2/snapshot?ruleset=d3-community-v1','/api/v1/board?condition=0&weather=0']){
  const result=await(await call(path)).json();assert.equal(result.entries[0].id,x.id);assert.equal(result.entries[0].replayAvailable,false);
 }
 const health=await(await call('/health')).json();assert.equal(health.replayStorage,'disabled');assert.equal(health.replayUploads,false);assert.equal(health.replayDownloads,false);
});
test('time-only retention accepts future submissions and preserves each model top ten',async()=>{
 const {objects}=await topTenFixture();env.DISABLE_REPLAYS='true';disableReplayStorage();await worker.scheduled({},env);
 assert.equal(objects.size,0);assert.equal((await(await submitTime(shortRun(0,120000))).json()).retained,false);
 assert.equal((await(await submitTime(shortRun(1,150000))).json()).retained,true);
 assert.equal((await(await submitTime(shortRun(0,80000))).json()).retained,true);
 assert.equal(db.prepare('SELECT COUNT(*) n FROM runs').get().n,11);assert.equal(objects.size,0);
});
test('replay purge requires admin, same origin, disabled mode and explicit scope; catches only replay orphans',async()=>{
 const objects=objectStorage();objects.set('replays/v1/orphan',new Uint8Array(11));objects.set('unrelated/keep',new Uint8Array(3));
 const payload={confirm:'DELETE ALL LEADERBOARD REPLAYS',reason:'Owner requested removal'},a=await login();
 assert.equal((await call('/api/admin/replay-purge',payload)).status,403);
 assert.equal((await call('/api/admin/replay-purge',payload,{Origin:'https://example.test'})).status,401);
 assert.equal((await call('/api/admin/replay-purge',payload,a)).status,400);
 env.DISABLE_REPLAYS='true';assert.equal((await call('/api/admin/replay-purge',{reason:'missing confirmation'},a)).status,400);
 assert.equal((await call('/api/admin/replay-purge',payload,{...a,Origin:'https://other.test'})).status,403);
 const result=await(await call('/api/admin/replay-purge',payload,a)).json();assert.equal(result.removed,1);assert.equal(result.bytes,11);
 assert.deepEqual([...objects.keys()],['unrelated/keep']);
 objects.set('replays/v1/late-upload',new Uint8Array(2));await worker.scheduled({},env);assert.deepEqual([...objects.keys()],['unrelated/keep']);
});
test('replay purge handles pagination and retries partial deletion without touching scores',async()=>{
 const objects=objectStorage();env.DISABLE_REPLAYS='true';for(let i=0;i<501;i++)objects.set('replays/v1/'+i,new Uint8Array(1));
 let r=await purgeReplayObjects(env);assert.equal(r.removed,500);assert.equal(r.more,true);
 r=await purgeReplayObjects(env);assert.equal(r.removed,1);assert.equal(r.more,false);assert.equal(objects.size,0);
});
test('website and admin omit replay downloads and exports',()=>{
 const html=readFileSync(new URL('../src/index.html',import.meta.url),'utf8');
 assert.doesNotMatch(html,/<th>REPLAY<\/th>|Download replay|Download for 3D viewer|Export CSV|href=['"]\/api\/(v1|admin)\/replay/);
 assert.match(html,/New Time Attack finishes post times only/);
});

const season2Sql=readFileSync(new URL('../migrations/0015_season_2_55.sql',import.meta.url),'utf8');
function season2Cutover(){
 db.exec('BEGIN');
 try{db.exec(season2Sql);db.exec(readFileSync(new URL('../migrations/0016_submission_build_56.sql',import.meta.url),'utf8'));db.exec(readFileSync(new URL('../migrations/0019_submission_build_73.sql',import.meta.url),'utf8'));db.exec('COMMIT');}catch(error){db.exec('ROLLBACK');throw error;}
 env.LEADERBOARD_SEASON='2';
}
const openSeason2=()=>db.exec("UPDATE settings SET value='false' WHERE key='leaderboard_submissions_closed'");
async function season1Times(){
 await call('/api/v1/register',{token:device});env.DISABLE_REPLAYS='true';disableReplayStorage();
 db.exec("UPDATE settings SET value='2' WHERE key='epoch'");
 const old=run({epoch:2});assert.equal((await submitTime(old)).status,200);return old;
}

test('score-only closure rejects all upload routes before reading bytes while registration, activity and moderation work',async()=>{
 env.SCORE_SUBMISSIONS_CLOSED='true';
 let reads=0;
 for(const path of ['/api/v1/runs','/api/v2/runs','/api/v3/runs']){
  const body=new ReadableStream({pull(){reads++;throw Error('Must not read a closed submission');}},{highWaterMark:0});
  const response=await worker.fetch(new Request('https://example.test'+path,{method:'POST',body,duplex:'half'}),env);
  assert.equal(response.status,503,path);assert.equal(response.headers.get('Retry-After'),'60');
  assert.equal((await response.json()).code,'score_submissions_closed');
 }
 assert.equal(reads,0);
 const registered=await call('/api/v1/register',{token:device});assert.equal(registered.status,200);
 const {player}=await registered.json();
 assert.equal((await call('/api/v2/activity',{online:2,queuing:0,racing:2,age:0,limited:false},auth())).status,200);
 assert.equal((await(await call('/api/v2/activity')).json()).racing,2);
 const a=await login();
 assert.equal((await call('/api/admin/player',{id:player,value:1,reason:'Test block during score maintenance'},a)).status,200);
 assert.equal((await call('/api/v1/register',{token:device})).status,403);
 assert.equal((await call('/api/v1/board?condition=0&weather=0')).status,200);
 const health=await(await call('/health')).json();
 assert.equal(health.scoreSubmissionsClosed,true);assert.equal(health.maintenance,false);assert.equal(health.ok,true);
});

test('Season 2 migration preserves scores, identities, moderation, activity and cached old rows while advancing to unused epoch3',async()=>{
 const old=await season1Times(),a=await login();
 db.prepare('UPDATE runs SET hidden=1,reason=? WHERE id=?').run('Preserved prior review',old.id);
 db.exec("INSERT INTO settings VALUES('online_activity_eos','preserved activity')");
 const before=db.prepare('SELECT * FROM runs ORDER BY id').all();
 const devices=db.prepare('SELECT * FROM devices ORDER BY id').all();
 const sessions=db.prepare('SELECT * FROM admin_sessions').all();
 season2Cutover();
 assert.deepEqual(db.prepare('SELECT * FROM runs ORDER BY id').all(),before);
 assert.deepEqual(db.prepare('SELECT * FROM devices ORDER BY id').all(),devices);
 assert.deepEqual(db.prepare('SELECT * FROM admin_sessions').all(),sessions);
 assert.equal(db.prepare("SELECT value FROM settings WHERE key='online_activity_eos'").get().value,'preserved activity');
 const health=await(await call('/health')).json();
 assert.equal(health.epoch,3);assert.equal(health.season,2);assert.equal(health.requiredBuild,REQUIRED_CLIENT_BUILD);
 assert.equal(health.scoreSubmissionsClosed,true);assert.equal(health.maintenance,false);
 assert.equal((await submitTime(run({epoch:3}))).status,503);
 const history=await(await call('/api/admin/runs',null,a)).json();
 assert.equal(history.runs[0].archived,true);assert.equal(history.runs[0].reason,'Preserved prior review');
 assert.equal((await call('/api/admin/run',{id:old.id,value:0,reason:'Cannot restore archived score'},a)).status,409);
 for(const path of ['/api/v1/board?condition=0&weather=0','/api/v1/snapshot?ruleset=d3-community-v1','/api/v2/snapshot?ruleset=d3-community-v1&imports=1']){
  const board=await(await call(path)).json();assert.equal(board.epoch,3);assert.equal(board.season,2);assert.equal(board.entries.length,0);
 }
 openSeason2();assert.equal((await(await call('/health')).json()).scoreSubmissionsClosed,false);
 assert.equal((await submitTime(run({epoch:3}))).status,200);
 season2Cutover(); // A repeated migration must not close or clear an opened season.
 assert.equal((await(await call('/health')).json()).scoreSubmissionsClosed,false);
 assert.equal(db.prepare('SELECT COUNT(*) n FROM runs').get().n,2);
 assert.equal(db.prepare("SELECT COUNT(*) n FROM audit WHERE action='start Season 2'").get().n,1);
});

test('Season 2 migration rejects reused current or stored epoch3 and rolls back every change',async()=>{
 await season1Times();
 for(const type of ['current','stored']){
  db.exec("UPDATE settings SET value='2' WHERE key='epoch'");
  db.exec('UPDATE runs SET epoch=2');
  if(type==='current')db.exec("UPDATE settings SET value='3' WHERE key='epoch'");
  else db.exec('UPDATE runs SET epoch=3');
  const scores=db.prepare('SELECT * FROM runs').all(),settings=db.prepare('SELECT * FROM settings').all();
  assert.throws(season2Cutover,/CHECK constraint failed/);
  assert.deepEqual(db.prepare('SELECT * FROM runs').all(),scores);
  assert.deepEqual(db.prepare('SELECT * FROM settings').all(),settings);
  assert.equal(db.prepare("SELECT COUNT(*) n FROM sqlite_master WHERE name='leaderboard_season_cutovers'").get().n,0);
 }
});

test('Season 2 accepts only new epoch3 current-build times on both supported upload routes and rejects old duplicate queues',async()=>{
 const old=await season1Times();season2Cutover();openSeason2();
 for(const upload of [submitTime,x=>uploadReplay(x,new Uint8Array([1,2,3]))]){
  for(const x of [old,{...old,id:crypto.randomUUID()},run({epoch:1}),run({epoch:4})]){
   const response=await upload(x);assert.equal(response.status,409);
   const rejection=await response.json();assert.equal(rejection.code,'season_closed');assert.equal(rejection.permanent,true);
  }
  for(const build of ['0.3.95-community-replays.53','0.3.95-community-replays.54','0.3.95-community-replays.55','0.3.95-community-replays.57']){
   const response=await upload(run({epoch:3,build}));assert.equal(response.status,409);
   assert.equal((await response.json()).code,'client_build_required');
  }
  // Changing epoch on an existing old ID also cannot migrate its score.
  assert.equal((await upload({...old,epoch:3})).status,409);
  const fresh=run({epoch:3,car:1});assert.equal((await upload(fresh)).status,200);
  assert.equal((await(await upload(fresh)).json()).duplicate,true);
 }
 assert.equal((await call('/api/v1/runs',run({epoch:3}),auth())).status,426);
 assert.equal(db.prepare('SELECT COUNT(*) n FROM runs WHERE epoch=2').get().n,1);
 assert.equal(db.prepare('SELECT COUNT(*) n FROM runs WHERE epoch=3').get().n,2);
 const snapshot=await(await call('/api/v2/snapshot?ruleset=d3-community-v1')).json();
 assert.equal(snapshot.season,2);assert.equal(snapshot.epoch,3);
 assert.ok(snapshot.entries.every(x=>x.epoch===3&&x.build===REQUIRED_CLIENT_BUILD));
});

test('Season 2 database gate blocks stale Worker build allowances and direct backing-table inserts',async()=>{
 const old=await season1Times();season2Cutover();openSeason2();
 env.REQUIRED_CLIENT_BUILD='0.3.95-community-replays.54';
 const stale=await submitTime(run({epoch:3,build:env.REQUIRED_CLIENT_BUILD}));
 assert.equal(stale.status,409);assert.equal((await stale.json()).requiredBuild,REQUIRED_CLIENT_BUILD);
 const clone=(table,epoch,build)=>db.prepare(`INSERT INTO ${table} (id,device_id,ruleset,epoch,condition,weather,car,ticks,glyphs,splits,manual,night,points,build,created_at,imported,replay_size,replay_sha256) SELECT ?,device_id,ruleset,?,condition,weather,car,ticks,glyphs,splits,manual,night,points,?,created_at,imported,replay_size,replay_sha256 FROM runs WHERE id=?`).run(crypto.randomUUID(),epoch,build,old.id);
 for(const table of ['runs','runs_storage']){
  assert.throws(()=>clone(table,2,REQUIRED_CLIENT_BUILD),/Leaderboard season closed/);
  assert.throws(()=>clone(table,3,'0.3.95-community-replays.53'),/Leaderboard client build required/);
 }
 clone('runs_storage',3,REQUIRED_CLIENT_BUILD);
 db.exec("UPDATE settings SET value='true' WHERE key='leaderboard_submissions_closed'");
 assert.throws(()=>clone('runs_storage',3,REQUIRED_CLIENT_BUILD),/Leaderboard submissions closed/);
 assert.equal(db.prepare('SELECT COUNT(*) n FROM runs WHERE epoch=3').get().n,1);
});

test('in-flight uploads cannot commit across cutover even after request-level epoch and build checks passed',async()=>{
 await season1Times();
 const batch=env.DB.batch;
 env.DB.batch=async queries=>{season2Cutover();openSeason2();env.DB.batch=batch;return batch(queries);};
 const response=await submitTime(run({epoch:2}));
 assert.equal(response.status,409);assert.equal((await response.json()).code,'season_closed');
 assert.equal(db.prepare('SELECT COUNT(*) n FROM runs').get().n,1);
 assert.equal(db.prepare('SELECT COUNT(*) n FROM runs WHERE epoch=3').get().n,0);
});

test('closing durable score gate between validation and insert is retryable without creating a score',async()=>{
 await season1Times();season2Cutover();openSeason2();
 const batch=env.DB.batch;
 env.DB.batch=async queries=>{db.exec("UPDATE settings SET value='true' WHERE key='leaderboard_submissions_closed'");env.DB.batch=batch;return batch(queries);};
 const x=run({epoch:3}),response=await submitTime(x);
 assert.equal(response.status,503);assert.equal((await response.json()).code,'score_submissions_closed');
 assert.equal(db.prepare('SELECT COUNT(*) n FROM runs WHERE epoch=3').get().n,0);
 openSeason2();assert.equal((await submitTime(x)).status,200);
});

test('current retention and stale old cleanup preserve closed-season score archive',async()=>{
 const old=await season1Times();
 db.prepare('UPDATE runs SET hidden=1,reason=? WHERE id=?').run('Archived review',old.id);
 const before=db.prepare('SELECT * FROM runs WHERE id=?').get(old.id);
 season2Cutover();openSeason2();
 env.RETAIN_TOP_TEN='true';const x=run({epoch:3});assert.equal((await submitTime(x)).status,200);
 await worker.scheduled({},env);
 assert.deepEqual(db.prepare('SELECT * FROM runs WHERE id=?').get(old.id),before);
 const a=await login(),preview=await(await call('/api/admin/retention',null,a)).json();
 assert.equal(preview.total,1);assert.equal(preview.keep.length,1);assert.equal(preview.remove,0);
 // Simulate the old unscoped retention query, including a hidden archive row.
 db.prepare('DELETE FROM runs WHERE id<>?').run(x.id);
 assert.deepEqual(db.prepare('SELECT * FROM runs WHERE id=?').get(old.id),before);
 assert.throws(()=>db.prepare('UPDATE runs SET epoch=3 WHERE id=?').run(old.id),/read-only/);
 assert.throws(()=>db.prepare('UPDATE runs_storage SET hidden=0 WHERE id=?').run(old.id),/read-only/);
 db.prepare('DELETE FROM runs WHERE id=?').run(x.id);
 assert.equal(db.prepare('SELECT COUNT(*) n FROM runs').get().n,1);
 assert.deepEqual(db.prepare('PRAGMA foreign_key_check').all(),[]);
});

test('archive cleanup guard preserves old metadata independent of SQLite trigger execution order',async()=>{
 await call('/api/v1/register',{token:device});db.exec("UPDATE settings SET value='2' WHERE key='epoch'");
 const old=run({epoch:2});assert.equal((await uploadReplay(old)).status,200);
 db.prepare('INSERT INTO replay_objects VALUES(?,?)').run(old.id,'private/archive-object');
 const tables=['runs','replay_chunks','replay_objects','replay_object_deletions'];
 const before=tables.map(table=>db.prepare('SELECT * FROM '+table).all());
 season2Cutover();
 db.exec('DELETE FROM runs');
 assert.deepEqual(tables.map(table=>db.prepare('SELECT * FROM '+table).all()),before);
});

test('public season selector isolates scores, applies filters and respects moderation',async()=>{
 const old=await season1Times();
 const hidden=run({epoch:2,car:2});assert.equal((await submitTime(hidden)).status,200);
 db.prepare('UPDATE runs SET hidden=1 WHERE id=?').run(hidden.id);
 season2Cutover();openSeason2();
 const recent=run({epoch:3});assert.equal((await submitTime(recent)).status,200);
 const board=(params='')=>call('/api/v1/board?condition=0&weather=0'+params);
 const archived=await(await board('&season=1')).json();
 assert.equal(archived.season,1);assert.equal(archived.epoch,2);
 assert.deepEqual(archived.entries.map(r=>r.id),[old.id]);assert.equal(archived.entries[0].replayAvailable,false);
 for(const params of ['','&season=2']){
  const current=await(await board(params)).json();
  assert.equal(current.season,2);assert.deepEqual(current.entries.map(r=>r.id),[recent.id]);
 }
 assert.deepEqual((await(await board('&season=1&car=1')).json()).entries,[]);
 assert.deepEqual((await(await call('/api/v1/board?condition=1&weather=1&season=1')).json()).entries,[]);
 for(const invalid of ['0','3','1.0',''])assert.equal((await board('&season='+invalid)).status,400);
 db.exec('UPDATE devices SET blocked=1');
 assert.deepEqual((await(await board('&season=1')).json()).entries,[]);
 db.exec('DELETE FROM leaderboard_season_cutovers');
 assert.equal((await board('&season=1')).status,404);
});

test('release .56 advances only the required build and preserves existing Season 2 times',async()=>{
 await season1Times();db.exec(season2Sql);openSeason2();env.REQUIRED_CLIENT_BUILD='0.3.95-community-replays.55';
 const previous=run({epoch:3,build:env.REQUIRED_CLIENT_BUILD});assert.equal((await submitTime(previous)).status,200);
 const scores=db.prepare('SELECT * FROM runs_storage ORDER BY id').all();
 const devices=db.prepare('SELECT * FROM devices ORDER BY id').all();
 const settings=db.prepare("SELECT * FROM settings WHERE key<>'leaderboard_required_build' ORDER BY key").all();
 const sql=readFileSync(new URL('../migrations/0016_submission_build_56.sql',import.meta.url),'utf8');
 db.exec(sql);env.REQUIRED_CLIENT_BUILD='0.3.95-community-replays.56';
 assert.deepEqual(db.prepare('SELECT * FROM runs_storage ORDER BY id').all(),scores);
 assert.deepEqual(db.prepare('SELECT * FROM devices ORDER BY id').all(),devices);
 assert.deepEqual(db.prepare("SELECT * FROM settings WHERE key<>'leaderboard_required_build' ORDER BY key").all(),settings);
 assert.equal(db.prepare("SELECT value FROM settings WHERE key='leaderboard_required_build'").get().value,'0.3.95-community-replays.56');
 assert.equal((await submitTime(run({epoch:3,build:'0.3.95-community-replays.55'}))).status,409);
 assert.equal((await submitTime(run({epoch:3,condition:1,build:'0.3.95-community-replays.56'}))).status,200);
 const after=db.prepare('SELECT * FROM runs_storage ORDER BY id').all();db.exec(sql);
 assert.deepEqual(db.prepare('SELECT * FROM runs_storage ORDER BY id').all(),after);
});

test('release 1.00 locks out .56, accepts only its own build on every course and keeps every posted time',async()=>{
 const old='0.3.95-community-replays.56',now='0.3.95-community-replays.73',required=()=>db.prepare("SELECT value FROM settings WHERE key='leaderboard_required_build'").get().value;
 const all=()=>['runs_storage','devices'].map(t=>db.prepare(`SELECT * FROM ${t} ORDER BY id`).all());
 for(const name of ['0010_idzero_handling_reset','0011_odawara_handling_reset_47'])db.exec(readFileSync(new URL(`../migrations/${name}.sql`,import.meta.url),'utf8'));
 await season1Times();db.exec(season2Sql);openSeason2();db.exec(readFileSync(new URL('../migrations/0016_submission_build_56.sql',import.meta.url),'utf8'));assert.equal(required(),old);
 env.REQUIRED_CLIENT_BUILD=old;assert.equal((await submitTime(run({epoch:3,build:old}))).status,200);
 const before=all(),settings=db.prepare("SELECT * FROM settings WHERE key<>'leaderboard_required_build' ORDER BY key").all();
 // Between the two steps nobody can post, and nothing is lost.
 env.REQUIRED_CLIENT_BUILD=now;
 for(const build of [old,now])assert.equal((await submitTime(run({epoch:3,condition:1,build}))).status,409);
 db.exec(readFileSync(new URL('../migrations/0019_submission_build_73.sql',import.meta.url),'utf8'));assert.equal(required(),now);assert.deepEqual(all(),before);
 assert.deepEqual(db.prepare("SELECT * FROM settings WHERE key<>'leaderboard_required_build' ORDER BY key").all(),settings);
 for(const build of [old,'0.3.95-community-replays.72','0.3.95-community-replays.74','1.0.0']){
  const r=await submitTime(run({epoch:3,condition:1,build}));assert.equal(r.status,409);const e=await r.json();
  assert.equal(e.requiredBuild,now);assert.equal(e.permanent,true);assert.match(e.error,/Only version 1\.00 /);
 }
 for(let condition=0;condition<COURSES.length*2;condition++)assert.equal((await submitTime(run({epoch:3,condition,weather:condition>>1===8?1:0,night:condition>>1===8?1:0,car:condition%35,build:now}))).status,200,'condition '+condition);
 const rows=db.prepare('SELECT build,count(*) n FROM runs_storage WHERE epoch=3 GROUP BY build ORDER BY build').all().map(r=>[r.build,r.n]);
 assert.deepEqual(rows,[[old,1],[now,COURSES.length*2]]);
 db.exec(readFileSync(new URL('../migrations/0019_submission_build_73.sql',import.meta.url),'utf8'));assert.equal(required(),now);
});
