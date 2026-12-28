import html from './index.html';
import {replaysDisabled,legacyRunMetadata,purgeReplayObjects} from './times-only.mjs';
import {verifyConnectIdentity,checkOnlinePlayer,searchOnlinePlayers,moderateOnlinePlayer} from './online-players.mjs';
import {COURSES,validateRun,publicRun,sha,token,sameSecret,REQUIRED_CLIENT_BUILD,REQUIRED_RELEASE,supportedBuild} from './core.mjs';
import {readSnapshot} from './snapshot-cache.mjs';
import {MAX_REPLAY,validateReplay,replayCsv,decodeReplay,compressReplay} from './replay.mjs';
import {readStoredReplay,storeObjectReplay,moveReplayToObjectStorage,replayKey} from './replay-storage.mjs';
import {retainedSql,retentionEnabled,pruneStatement,qualifiesForBoard,cleanupReplayObjects} from './retention.mjs';
const now=()=>Math.floor(Date.now()/1000);
const scorePaths=new Set(['/api/v1/runs','/api/v2/runs','/api/v3/runs']);
const seasonNumber=env=>Number(env.LEADERBOARD_SEASON)||null;
const scoreClosed=()=>json({error:'Time Attack submissions are paused for the season update. Online play remains available.',code:'score_submissions_closed'},503,{'Retry-After':'60'});
const seasonClosed=epoch=>json({error:'This run belongs to a closed season. Complete a new Time Attack in the current season.',code:'season_closed',epoch,permanent:true},409);
const submissionPolicy=env=>env.DB.prepare("SELECT CAST(value AS INTEGER) AS epoch,(SELECT value FROM settings WHERE key='leaderboard_required_build') AS required_build,(SELECT value FROM settings WHERE key='leaderboard_submissions_closed') AS closed FROM settings WHERE key='epoch'").first();
const headers={'Cache-Control':'no-store','X-Content-Type-Options':'nosniff','Referrer-Policy':'no-referrer','X-Frame-Options':'DENY'};
function json(value,status=200,extra={}){return new Response(JSON.stringify(value),{status,headers:{...headers,'Content-Type':'application/json',...extra}});}
async function rawBody(request,maximum=8192){
 if(Number(request.headers.get('Content-Length')||0)>maximum)throw new Error('Request too large.');
 const reader=request.body?.getReader();if(!reader)throw new SyntaxError();let size=0,chunks=[];
 while(true){let {value,done}=await reader.read();if(done)break;size+=value.length;if(size>maximum){await reader.cancel();throw new Error('Request too large.');}chunks.push(value);}
 const data=new Uint8Array(size);let offset=0;for(const part of chunks){data.set(part,offset);offset+=part.length;}return data;
}
async function body(request){return JSON.parse(new TextDecoder().decode(await rawBody(request)));}
async function limit(binding,key){if(!binding||!(await binding.limit({key})).success)throw new Response('Too many requests. Try again later.',{status:429,headers:{...headers,'Retry-After':'60'}});}
async function admin(request,env){const match=/(?:^|;\s*)idas_admin=([a-f0-9]{64})(?:;|$)/.exec(request.headers.get('Cookie')||'');if(!match)throw new Response('Sign in required.',{status:401});const session=await env.DB.prepare('SELECT token_hash FROM admin_sessions WHERE token_hash=? AND expires_at>?').bind(await sha(match[1]),now()).first();if(!session)throw new Response('Session expired.',{status:401});return session;}
function originCheck(request,url){if(request.headers.get('Origin')!==url.origin)throw new Response('Invalid request origin.',{status:403});}
async function downloadReplay(env,run,asPackage){
 const id=run.id;
 const stored=await readStoredReplay(env,run);
 if(!stored)return json({error:'No replay attached to this run.'},404);
 if(asPackage){
  // Only viewer metadata; never include installation identity or moderation data.
  const {player,...metadata}=publicRun(run);
  const encoded=new TextEncoder().encode(JSON.stringify(metadata));
  const bytes=new Uint8Array(4+encoded.length+stored.length);
  new DataView(bytes.buffer).setUint32(0,encoded.length,true);bytes.set(encoded,4);bytes.set(stored,4+encoded.length);
  return new Response(bytes,{headers:{...headers,'Content-Type':'application/octet-stream','Content-Disposition':`attachment; filename="replay-${id}.idreplay"`}});
 }
 return new Response(replayCsv(await decodeReplay(stored)),{headers:{...headers,'Content-Type':'text/csv; charset=utf-8','Content-Disposition':`attachment; filename="replay-${id}.csv"`}});
}
async function handle(request,env){
 const url=new URL(request.url),path=url.pathname;
 const offline=env.SERVICE_OFFLINE==='true';
 if(offline&&!(request.method==='GET'&&path==='/health')){
  if(request.method==='GET'&&(path==='/'||path==='/admin'))return new Response('<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Initial D — Maintenance</title><style>body{background:#101114;color:#eee;font:1.15rem system-ui;max-width:38rem;margin:15vh auto;padding:2rem}h1{color:#fff}</style><h1>Temporarily offline</h1><p>The community service is being updated. Please try again later.</p><p>Your saved times have been preserved.</p></html>',{status:503,headers:{...headers,'Content-Type':'text/html; charset=utf-8','Retry-After':'60','Content-Security-Policy':"default-src 'none'; style-src 'unsafe-inline'; frame-ancestors 'none'"}});
  return json({error:'Community service maintenance. Please try again later.',code:'service_maintenance'},503,{'Retry-After':'60'});
 }
 if(env.MAINTENANCE==='true'&&request.method!=='GET')return json({error:'Leaderboard maintenance. Your game will retry this upload.'},503,{'Retry-After':'60'});
 // Narrow cutover switch: registration, EOS access checks, activity and all
 // moderation routes remain available. Reject before consuming upload bytes.
 if(env.SCORE_SUBMISSIONS_CLOSED==='true'&&request.method==='POST'&&scorePaths.has(path))return scoreClosed();
 if(request.method==='GET'&&(path==='/'||path==='/admin'))return new Response(html,{headers:{...headers,'Content-Type':'text/html; charset=utf-8','Content-Security-Policy':"default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src 'self'; base-uri 'none'; form-action 'self'; frame-ancestors 'none'"}});
 if(request.method==='GET'&&path==='/health'){
  const policy=offline?null:await submissionPolicy(env);
  return json({ok:!offline,service:'Initial D community times',ruleset:env.RULESET,epoch:policy?.epoch??null,season:seasonNumber(env),requiredBuild:policy?.required_build||env.REQUIRED_CLIENT_BUILD||REQUIRED_CLIENT_BUILD,scoreSubmissionsClosed:offline||env.MAINTENANCE==='true'||env.SCORE_SUBMISSIONS_CLOSED==='true'||policy?.closed==='true',replayStorage:replaysDisabled(env)?'disabled':env.REPLAYS?'object':'database',replayUploads:!replaysDisabled(env),replayDownloads:!replaysDisabled(env),retention:retentionEnabled(env)?'top_ten_overall_and_model':'all_submitted',maintenance:offline||env.MAINTENANCE==='true',offline});
 }
 const ip=request.headers.get('CF-Connecting-IP')||'local';
 if(path==='/api/v1/online/player'&&request.method==='POST'){
  await limit(env.ONLINE_AUTH_LIMIT,'online-auth:'+ip);
  const playerId=await verifyConnectIdentity(request,env);
  await limit(env.ONLINE_LIMIT,'online-player:'+playerId);
  return json(await checkOnlinePlayer(env,playerId,await body(request)));
 }
 const eosActivity=path==='/api/v2/activity';
 const activityKey=eosActivity?'online_activity_eos':'online_activity';
 if((path==='/api/v1/activity'||eosActivity)&&request.method==='GET'){
  await limit(env.PUBLIC_LIMIT,'activity-read:'+ip);
  const row=await env.DB.prepare('SELECT value FROM settings WHERE key=?').bind(activityKey).first();
  const activity=row?JSON.parse(row.value):null;
  return json(activity&&activity.generatedAt<=now()&&now()-activity.generatedAt<45?{available:true,...activity,validFor:45-(now()-activity.generatedAt)}:{available:false});
 }
 if((path==='/api/v1/activity'||eosActivity)&&request.method==='POST'){
  await limit(env.PUBLIC_LIMIT,'activity-write:'+ip);
  const bearer=/^Bearer ([a-f0-9]{64})$/.exec(request.headers.get('Authorization')||'');
  if(!bearer)return json({error:'Installation authentication required.'},401);
  const device=await env.DB.prepare('SELECT id,blocked FROM devices WHERE token_hash=?').bind(await sha(bearer[1])).first();
  if(!device)return json({error:'Unknown installation.'},401);
  if(device.blocked)return json({error:'This installation is blocked.'},403);
  await limit(env.WRITE_LIMIT,'activity:'+device.id);
  const x=await body(request);
  if(!['online','queuing','racing','age'].every(k=>Number.isInteger(x[k]))||x.online<(eosActivity?0:1)||x.online>(eosActivity?200:51)||x.queuing<0||x.racing<0||x.queuing+x.racing>x.online||x.age<0||x.age>30||typeof x.limited!=='boolean'||(!eosActivity&&!x.limited&&x.online>50))return json({error:'Invalid activity.'},400);
  // A report is one product-scoped survey, not a new player to add.
  // Old Steam clients cannot replace or inflate the new EOS count.
  // Keep its original age and reject late surveys so retries cannot extend it.
  const activity={online:x.online,queuing:x.queuing,racing:x.racing,limited:x.limited,generatedAt:now()-x.age};
  await env.DB.prepare("INSERT INTO settings(key,value) VALUES (?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value WHERE CAST(json_extract(settings.value,'$.generatedAt') AS INTEGER)<=?").bind(activityKey,JSON.stringify(activity),activity.generatedAt).run();
  return json({ok:true});
 }
 if(path.startsWith('/api/admin/')){
  if(request.method!=='GET')originCheck(request,url);
  if(path==='/api/admin/login'&&request.method==='POST'){
   await limit(env.AUTH_LIMIT,'admin:'+ip);const data=await body(request);
   if(typeof data.key!=='string'||data.key.length>256||!sameSecret(await sha(data.key),env.ADMIN_KEY_SHA256))return json({error:'Incorrect admin key.'},401);
   const t=token();await env.DB.prepare('INSERT INTO admin_sessions VALUES (?,?)').bind(await sha(t),now()+43200).run();
   return json({ok:true},200,{'Set-Cookie':`idas_admin=${t}; HttpOnly; Secure; SameSite=Strict; Path=/api/admin; Max-Age=43200`});
  }
  const session=await admin(request,env);
  if(replaysDisabled(env)&&(path==='/api/admin/replay'||path==='/api/admin/replay-storage'))return json({error:'Leaderboard replays are disabled.',code:'replays_disabled'},410);
  if(path==='/api/admin/replay-purge'&&request.method==='POST'){
   const x=await body(request);
   if(!replaysDisabled(env)||x.confirm!=='DELETE ALL LEADERBOARD REPLAYS'||typeof x.reason!=='string'||x.reason.trim().length<3||x.reason.length>300)return json({error:'Replay deletion requires disabled replays, confirmation and reason.'},400);
   const result=await purgeReplayObjects(env);
   await cleanupReplayObjects(env,500);
   await env.DB.prepare('INSERT INTO audit(created_at,action,target,reason) VALUES (?,?,?,?)').bind(now(),'delete leaderboard replays',String(result.removed)+' objects',x.reason.trim()).run();
   return json({ok:true,...result});
  }
  if(path==='/api/admin/online-players'&&request.method==='GET'){
   await limit(env.PUBLIC_LIMIT,'online-directory:'+ip);
   return json(await searchOnlinePlayers(env,url.searchParams));
  }
  if(path==='/api/admin/online-player'&&request.method==='POST'){
   await limit(env.WRITE_LIMIT,'online-moderation:'+session.token_hash);
   return json(await moderateOnlinePlayer(env,await body(request)));
  }

  if(path==='/api/admin/replay-objects'&&request.method==='GET'){
   if(!env.REPLAYS)return json({error:'Object storage is not configured.'},503);
   const cursor=url.searchParams.get('cursor');
   if(cursor&&cursor.length>4096)return json({error:'Invalid cursor.'},400);
   const page=await env.REPLAYS.list({prefix:'replays/v1/',limit:1000,...(cursor?{cursor}:{})});
   return json({objects:page.objects.map(x=>({key:x.key,size:x.size})),truncated:page.truncated,cursor:page.cursor});
  }
  if(path==='/api/admin/retention'&&request.method==='GET'){
   const keep=(await env.DB.prepare(retainedSql).bind(env.RULESET).all()).results.map(x=>x.id);
   const total=await env.DB.prepare("SELECT COUNT(*) AS n FROM runs WHERE ruleset=? AND epoch=CAST((SELECT value FROM settings WHERE key='epoch') AS INTEGER)").bind(env.RULESET).first();
   return json({enabled:retentionEnabled(env),keep,total:total.n,remove:total.n-keep.length});
  }
  if(path==='/api/admin/retention'&&request.method==='POST'){
   const x=await body(request);
   if(x.confirm!=='PERMANENTLY KEEP ONLY TOP TEN')return json({error:'Top-ten confirmation required.'},400);
   await env.DB.batch([pruneStatement(env,200),env.DB.prepare('INSERT INTO audit(created_at,action,target,reason) VALUES (?,?,?,?)').bind(now(),'prune leaderboard','all boards','Keep the overall and per-model top tens per course, direction and weather')]);
   const cleaned=await cleanupReplayObjects(env,500);
   return json({ok:true,...cleaned});
  }
  if(path==='/api/admin/replay-cleanup'&&request.method==='POST'){
   const cleaned=await cleanupReplayObjects(env,500);
   const pending=await env.DB.prepare('SELECT COUNT(*) AS n FROM replay_object_deletions').first();
   return json({ok:true,...cleaned,pending:pending.n});
  }
  if(path==='/api/admin/replay-storage'&&request.method==='POST'){
   const x=await body(request);
   if(!/^[-a-f0-9]{36}$/.test(x.id||'')||x.confirm!=='MOVE REPLAY TO OBJECT STORAGE'||typeof x.reason!=='string'||x.reason.trim().length<3||x.reason.length>300)return json({error:'Specify a run, confirmation and reason.'},400);
   const run=await env.DB.prepare('SELECT * FROM runs WHERE id=?').bind(x.id).first();
   if(!run||!run.replay_size)return json({error:'Replay not found.'},404);
   return json(await moveReplayToObjectStorage(env,run,x.reason.trim()));
  }
  if(path==='/api/admin/replay'&&request.method==='GET'){
   await limit(env.PUBLIC_LIMIT,'replay:'+ip);
   const id=url.searchParams.get('id');if(!/^[-a-f0-9]{36}$/.test(id||''))return json({error:'Invalid run ID.'},400);
   const run=await env.DB.prepare('SELECT * FROM runs WHERE id=?').bind(id).first();
   if(!run)return json({error:'Run not found.'},404);
   return downloadReplay(env,run,url.searchParams.get('format')==='package');
  }
  if(path==='/api/admin/logout'&&request.method==='POST'){await env.DB.prepare('DELETE FROM admin_sessions WHERE token_hash=?').bind(session.token_hash).run();return json({ok:true},200,{'Set-Cookie':'idas_admin=; HttpOnly; Secure; SameSite=Strict; Path=/api/admin; Max-Age=0'});}
  if(path==='/api/admin/runs'&&request.method==='GET'){
   const page=Math.min(1000,Math.max(0,parseInt(url.searchParams.get('page')||'0')||0));
   const result=await env.DB.prepare('SELECT r.*,d.blocked FROM runs r JOIN devices d ON d.id=r.device_id ORDER BY r.created_at DESC,r.id LIMIT 50 OFFSET ?').bind(page*50).all();
   const epoch=Number((await env.DB.prepare("SELECT value FROM settings WHERE key='epoch'").first()).value);
   return json({epoch,season:seasonNumber(env),runs:result.results.map(r=>({...publicRun(r),archived:r.epoch!==epoch,hidden:r.hidden,blocked:r.blocked,reason:r.reason})),page});
  }
  if(path==='/api/admin/audit'&&request.method==='GET')return json({events:(await env.DB.prepare('SELECT * FROM audit ORDER BY id DESC LIMIT 100').all()).results});
  if(request.method==='POST'&&['/api/admin/run','/api/admin/player','/api/admin/reset'].includes(path)){
   const x=await body(request);if(typeof x.reason!=='string'||x.reason.trim().length<3||x.reason.length>300)return json({error:'Give a reason (3–300 characters).'},400);
   let query,action,target=x.id||'';
   if(path.endsWith('/reset')){if(x.confirm!=='RESET RANKINGS')return json({error:'Type RESET RANKINGS to confirm.'},400);query=env.DB.prepare("UPDATE settings SET value=CAST(value AS INTEGER)+1 WHERE key='epoch'");action='reset';target='all boards';}
   else{
    if(!/^[a-f0-9-]{36}$/.test(target)||![0,1].includes(x.value))return json({error:'Invalid moderation request.'},400);
    if(path.endsWith('/run')){
     const archived=await env.DB.prepare("SELECT id FROM runs WHERE id=? AND epoch<>CAST((SELECT value FROM settings WHERE key='epoch') AS INTEGER)").bind(target).first();
     if(archived)return json({error:'Closed-season scores are a read-only archive.',code:'season_archive_read_only'},409);
     query=env.DB.prepare('UPDATE runs SET hidden=?,reason=? WHERE id=?').bind(x.value,x.reason,target);action=x.value?'hide run':'restore run';
    }
    else{query=env.DB.prepare('UPDATE devices SET blocked=? WHERE id=?').bind(x.value,target);action=x.value?'block installation':'unblock installation';}
   }
   await env.DB.batch([query,env.DB.prepare('INSERT INTO audit(created_at,action,target,reason) VALUES (?,?,?,?)').bind(now(),action,target,x.reason.trim())]);
   return json({ok:true});
  }
  return json({error:'Not found.'},404);
 }
 if(path==='/api/v1/register'&&request.method==='POST'){
  await limit(env.AUTH_LIMIT,'register:'+ip);const x=await body(request);
  // The installation supplies a random secret, making retries idempotent.
  if(!/^[a-f0-9]{64}$/.test(x.token||''))return json({error:'Invalid installation token.'},400);
  const hash=await sha(x.token);await env.DB.prepare('INSERT OR IGNORE INTO devices(id,token_hash,created_at) VALUES (?,?,?)').bind(crypto.randomUUID(),hash,now()).run();
  const d=await env.DB.prepare('SELECT id,blocked FROM devices WHERE token_hash=?').bind(hash).first();
  return d.blocked?json({error:'This installation is blocked.'},403):json({player:d.id});
 }
 if(scorePaths.has(path)&&request.method==='POST'){
  await limit(env.PUBLIC_LIMIT,'upload:'+ip);
  if(path==='/api/v1/runs')return json({error:'Update the game to upload new Time Attack runs.'},426);
  if(path==='/api/v3/runs'&&!replaysDisabled(env))return json({error:'Time-only submissions are not enabled.'},426);
  const bearer=/^Bearer ([a-f0-9]{64})$/.exec(request.headers.get('Authorization')||'');if(!bearer)return json({error:'Installation authentication required.'},401);
  const d=await env.DB.prepare('SELECT id,blocked FROM devices WHERE token_hash=?').bind(await sha(bearer[1])).first();
  if(!d)return json({error:'Unknown installation.'},401);if(d.blocked)return json({error:'This installation is blocked.'},403);
  await limit(env.WRITE_LIMIT,'device:'+d.id);
  let payload,replay=null,replayHash='';
  if(path==='/api/v3/runs')payload=await body(request);
  else if(replaysDisabled(env))payload=await legacyRunMetadata(request);
  else if(path==='/api/v2/runs'){
   const data=await rawBody(request,MAX_REPLAY+8196);
   if(data.length<4)throw new Error('Invalid replay envelope.');
   const size=new DataView(data.buffer).getUint32(0,true);
   if(size<2||size>8192||4+size>=data.length)throw new Error('Invalid replay envelope.');
   payload=JSON.parse(new TextDecoder().decode(data.subarray(4,4+size)));replay=data.slice(4+size);
  }
  const x=validateRun(payload,env.RULESET);
  if(x.imported!==0)return json({error:'Invalid Time Attack submission: historical imports are not accepted.'},400);
  const requiredBuild=env.REQUIRED_CLIENT_BUILD??REQUIRED_CLIENT_BUILD;
  // Permanent rejection lets updated clients discard ineligible old queued
  // races instead of retrying them forever and blocking new finishes.
  if(!supportedBuild(x.build,requiredBuild))return json({error:`Only version ${REQUIRED_RELEASE} (build ${requiredBuild}) can submit times. Update the game and complete a new Time Attack.`,code:'client_build_required',requiredBuild,permanent:true},409);
  const policy=await submissionPolicy(env);
  if(policy.closed==='true')return scoreClosed();
  if(policy.required_build&&!supportedBuild(x.build,policy.required_build))return json({error:`Only version ${REQUIRED_RELEASE} (build ${policy.required_build}) can submit times. Update the game and complete a new Time Attack.`,code:'client_build_required',requiredBuild:policy.required_build,permanent:true},409);
  const epoch=policy.epoch;
  // Check before duplicate acknowledgement: a previously accepted old run
  // cannot be replayed or relabelled into the new season.
  if(x.epoch!==epoch)return seasonClosed(epoch);
  if(!replaysDisabled(env)){
   const rawReplay=await decodeReplay(replay);validateReplay(rawReplay,x);replayHash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',rawReplay)),v=>v.toString(16).padStart(2,'0')).join('');
   if(new DataView(replay.buffer,replay.byteOffset,replay.byteLength).getUint32(0,true)!==0x32474449)replay=await compressReplay(rawReplay);
  }
  const existing=await env.DB.prepare('SELECT * FROM runs WHERE id=?').bind(x.id).first();
  if(existing){
   if(existing.device_id!==d.id)return json({error:'Run ID already used.'},409);
   if((replay&&existing.replay_sha256!==replayHash)||existing.ruleset!==x.ruleset||existing.imported!==x.imported||existing.ticks!==x.ticks6000||existing.condition!==x.condition||existing.weather!==x.weather||existing.car!==x.car||existing.glyphs!==JSON.stringify(x.nameGlyphs)||existing.splits!==JSON.stringify(x.splits)||existing.manual!==x.manual||existing.night!==x.night||existing.points!==x.points||existing.build!==x.build||existing.epoch!==x.epoch)return json({error:'Run ID already used with different data.'},409);
   return json({ok:true,duplicate:true,replay:!replaysDisabled(env)&&!!existing.replay_size});
  }
  const createdAt=now();
  if(!await qualifiesForBoard(env,x,d.id,createdAt))return json({ok:true,retained:false,reason:'outside_top_ten'});
  const insert=env.DB.prepare('INSERT INTO runs(id,device_id,ruleset,epoch,condition,weather,car,ticks,glyphs,splits,manual,night,points,build,created_at,imported,replay_size,replay_sha256) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)').bind(x.id,d.id,env.RULESET,epoch,x.condition,x.weather,x.car,x.ticks6000,JSON.stringify(x.nameGlyphs),JSON.stringify(x.splits),x.manual,x.night,x.points,x.build,createdAt,x.imported,replay?.length||0,replayHash);
  const statements=[insert];
  let objectKey=null;
  if(replay&&env.REPLAYS){
   const identity={id:x.id,device_id:d.id,replay_sha256:replayHash,replay_size:replay.length};
   objectKey=replayKey(identity).replace(/\.idr$/,`-${crypto.randomUUID()}.idr`);
   try{await storeObjectReplay(env,identity,replay,objectKey);}
   catch(error){
    // Even a lost object-write acknowledgement may have left bytes behind.
    // This unique attempt has no score mapping and is safe to collect later.
    try{await env.DB.prepare('INSERT OR IGNORE INTO replay_object_deletions VALUES (?,?)').bind(objectKey,now()).run();}catch{console.warn('Replay upload cleanup could not be queued.');}
    throw error;
   }
   statements.push(env.DB.prepare('INSERT INTO replay_objects(run_id,object_key) VALUES (?,?)').bind(x.id,objectKey));
  }
  else if(replay)for(let at=0,part=0;at<replay.length;at+=1000000,part++)statements.push(env.DB.prepare('INSERT INTO replay_chunks(run_id,part,data) VALUES (?,?,?)').bind(x.id,part,replay.slice(at,at+1000000).buffer));
  if(retentionEnabled(env))statements.push(pruneStatement(env));
  try{await env.DB.batch(statements);}
  catch(error){
   if(objectKey)try{
    const committed=await env.DB.prepare('SELECT object_key FROM replay_objects WHERE run_id=?').bind(x.id).first();
    if(committed?.object_key!==objectKey)await env.DB.prepare('INSERT OR IGNORE INTO replay_object_deletions VALUES (?,?)').bind(objectKey,now()).run();
   }catch{console.warn('Replay upload cleanup could not be queued.');}
   throw error;
  }
  const retained=!!await env.DB.prepare('SELECT id FROM runs WHERE id=?').bind(x.id).first();
  // A cleanup failure must not make a successfully committed time look failed.
  try{await cleanupReplayObjects(env);}catch{console.warn('Replay cleanup pending.');}
  return json({ok:true,replay:!replaysDisabled(env)&&retained,retained});
 }
 if(path==='/api/v1/replay'&&request.method==='GET'){
  if(replaysDisabled(env))return json({error:'Leaderboard replays are disabled.',code:'replays_disabled'},410);
  await limit(env.PUBLIC_LIMIT,'replay:'+ip);
  const id=url.searchParams.get('id');if(!/^[-a-f0-9]{36}$/.test(id||''))return json({error:'Invalid run ID.'},400);
  // Apply the public board's visibility rules before reading any replay blobs.
  const run=await env.DB.prepare(`SELECT r.* FROM runs r JOIN devices d ON d.id=r.device_id
   WHERE r.id=? AND r.ruleset=? AND r.epoch=CAST((SELECT value FROM settings WHERE key='epoch') AS INTEGER)
   AND r.hidden=0 AND d.blocked=0 AND r.replay_size>0`).bind(id,env.RULESET).first();
  if(!run)return json({error:'Replay not available.'},404);
  return downloadReplay(env,run,true);
 }
 if(path==='/api/v1/board'&&request.method==='GET'){
  await limit(env.PUBLIC_LIMIT,'read:'+ip);
  const condition=Number(url.searchParams.get('condition')),weather=Number(url.searchParams.get('weather')),car=Number(url.searchParams.get('car')??-1);
  if(!Number.isInteger(condition)||condition<0||condition>=COURSES.length*2||![0,1].includes(weather)||!Number.isInteger(car)||car< -1||car>34)return json({error:'Invalid board.'},400);
  const requested=url.searchParams.get('season');
  const current=seasonNumber(env);
  if(requested!==null && !['1','2'].includes(requested))return json({error:'Invalid season.'},400);
  const season=requested===null?current:Number(requested);
  const archived=season===1 && current===2;
  if(!archived && season!==current)return json({error:'Season unavailable.'},404);
  const marker=archived
   ? await env.DB.prepare("SELECT previous_epoch AS value FROM leaderboard_season_cutovers WHERE name='season_2_55'").first()
   : await env.DB.prepare("SELECT value FROM settings WHERE key='epoch'").first();
  if(!marker)return json({error:'Season unavailable.'},404);
  const epoch=Number(marker.value);
  const rows=(await env.DB.prepare(`WITH ranked AS (SELECT r.*,ROW_NUMBER() OVER(PARTITION BY r.device_id,r.car ORDER BY r.ticks,r.created_at,r.id) AS personal_rank FROM runs r JOIN devices d ON r.device_id=d.id WHERE r.ruleset=? AND r.epoch=? AND r.condition=? AND r.weather=? AND r.hidden=0 AND d.blocked=0 AND (?=-1 OR r.car=?)) SELECT * FROM ranked WHERE personal_rank=1 ORDER BY ticks,created_at,id LIMIT 10`).bind(env.RULESET,epoch,condition,weather,car,car).all()).results;
  return json({entries:rows.map(r=>({...publicRun(r),...(archived||replaysDisabled(env)?{replayAvailable:false}:{})})),epoch,season,generatedAt:now()});
 }
 if((path==='/api/v1/snapshot'||path==='/api/v2/snapshot')&&request.method==='GET'){
  await limit(env.PUBLIC_LIMIT,'read:'+ip);
  if(url.searchParams.get('ruleset')!==env.RULESET)return json({error:'Update the game to use this leaderboard.'},409);
  const {epoch,entries}=await readSnapshot(env,url.searchParams.get('imports')==='1'?1:0);
  // Released clients reject the entire v1 snapshot if replayAvailable is false.
  // Preserve that legacy validation bit only here; downloads always return 410.
  // Website boards and updated clients use truthful availability (v2 snapshot).
  return json({ruleset:env.RULESET,epoch,season:seasonNumber(env),generatedAt:now(),courses:COURSES,requiredBuild:env.REQUIRED_CLIENT_BUILD??REQUIRED_CLIENT_BUILD,replaysEnabled:!replaysDisabled(env),entries:entries.map(r=>({...r,...(replaysDisabled(env)?{replayAvailable:path==='/api/v1/snapshot'}:{})}))});
 }
 return json({error:'Not found.'},404);
}
export default {
 async fetch(request,env){try{return await handle(request,env);}catch(e){if(e instanceof Response)return e;
  const message=String(e.message||'');
  if(message.includes('Leaderboard submissions closed'))return scoreClosed();
  if(message.includes('Leaderboard season closed'))return seasonClosed();
  if(message.includes('Leaderboard client build required'))return json({error:'This game build cannot submit to the current season. Update and complete a new Time Attack.',code:'client_build_required',permanent:true},409);
  return json({error:e instanceof SyntaxError?'Invalid request JSON.':message.startsWith('Invalid')||message.startsWith('Incomplete')||message==='Request too large.'?message:'Service temporarily unavailable.'},e instanceof SyntaxError||/^(Invalid|Incomplete|Request too large)/.test(message)?400:503);}},
 async scheduled(event,env){
  if(env.SERVICE_OFFLINE==='true'||env.MAINTENANCE==='true')return;
  await env.DB.prepare('DELETE FROM admin_sessions WHERE expires_at<?').bind(now()).run();
  if(retentionEnabled(env))await env.DB.batch([pruneStatement(env)]);
  await cleanupReplayObjects(env,500);
  if(replaysDisabled(env))await purgeReplayObjects(env);
 }
};
