(function(on,thr,dism){
if(!root)return;
function thrc(x){x=Math.round(x);if(isNaN(x))return 20;if(x<0)x=0;if(x>200)x=200;return x;}
if(root.__sokolovdsDinoReady&&root.querySelector&&root.querySelector('#ws-dino-wrap')){
 try{if(window.sokolovdsDinoSetCfg)window.sokolovdsDinoSetCfg(on,thr);}catch(e){}
 return;
}
if(window.__sokolovdsDinoStop){try{window.__sokolovdsDinoStop();}catch(e){}}
root.__sokolovdsDinoReady=1;
var PAGE_TOKEN=(root.getAttribute&&root.getAttribute('data-ws-page'))||'';

function qEl(id){return root.querySelector?root.querySelector('#'+id):null;}
var wrap=qEl('ws-dino-wrap');
var card=qEl('ws-dino-card');
var stage=qEl('ws-dino-stage');
var hint=qEl('ws-dino-hint');
var trexEl=qEl('ws-dino-trex');
var hclipEl=qEl('ws-dino-hclip');
var h1El=qEl('ws-dino-h1');
var h2El=qEl('ws-dino-h2');
var moonEl=qEl('ws-dino-moon');
var hiBox=qEl('ws-dino-hi');
var scBox=qEl('ws-dino-sc');
var overBox=qEl('ws-dino-over');
var stEls=[qEl('ws-dino-st0'),qEl('ws-dino-st1')];
var cldEls=[qEl('ws-dino-c0'),qEl('ws-dino-c1'),qEl('ws-dino-c2'),qEl('ws-dino-c3'),qEl('ws-dino-c4'),qEl('ws-dino-c5')];
var obsEls=[qEl('ws-dino-o0'),qEl('ws-dino-o1'),qEl('ws-dino-o2'),qEl('ws-dino-o3'),qEl('ws-dino-o4'),qEl('ws-dino-o5')];
var hdEls=[qEl('ws-dino-hd0'),qEl('ws-dino-hd1'),qEl('ws-dino-hd2'),qEl('ws-dino-hd3'),qEl('ws-dino-hd4')];
var sdEls=[qEl('ws-dino-sd0'),qEl('ws-dino-sd1'),qEl('ws-dino-sd2'),qEl('ws-dino-sd3'),qEl('ws-dino-sd4')];

if(!wrap||!card||!stage||!hint||!trexEl||!hclipEl||!h1El||!h2El||!moonEl||!hiBox||!scBox||!overBox)return;
for(var ei=0;ei<6;ei++){if(!cldEls[ei]||!obsEls[ei])return;}
for(var di=0;di<5;di++){if(!hdEls[di]||!sdEls[di])return;}
if(!stEls[0]||!stEls[1])return;

var CFG={on:!!on,thr:thrc(thr)};
var VISIBLE=false,PREVIEW=false,DISMISSED=!!dism,LAST_Q=0,RAF_ID=0,LAST_T=0,WATCH_IV=0,FOCUS_TID=0;

function lo2(a,b){return a<b?a:b;}
function hi2(a,b){return a>b?a:b;}

var lastCardScale='';
function fitSize(){
 var w=window.innerWidth||1280;
 var want='';
 if(w<680){
  var cw=hi2(300,w-64);
  want='scale('+(cw/600).toFixed(3)+')';
 }
 if(want!==lastCardScale){lastCardScale=want;card.style.transform=want;}
}

// -- Game constants (Chromium offline.js physics) ----------------
var W=600,H=190,GROUND_Y=173;
var TREX_X=25,TREX_H=46,TREX_DUCK_H=28,TREX_GROUND_Y=GROUND_Y-TREX_H;
var TREX_DUCK_Y=GROUND_Y-TREX_DUCK_H;
var SPEED_INIT=6,MAX_SPEED=13,ACCEL=0.001,GRAV=0.6,JUMP_V=-10,DROP_COEF=3;
var DIST_COEF=0.025,INVERT_DIST=700,INVERT_DUR=12000;

var ST='WAIT';
var INTRO_W=56;
var hScroll=0,nextObsUid=1;
var speed=SPEED_INIT,dist=0,hi=0,hiShow=false;
try{var sv=localStorage.getItem('ws_dino_hi');if(sv)hi=parseInt(sv,10)||0;if(hi>0)hiShow=true;}catch(e){}

var trex={
 y:TREX_GROUND_Y,vy:0,jumping:false,ducking:false,speedDrop:false,
 frame:0,frameT:0,blink:false,blinkT:0,nextBlink:2500
};
var holdJump=false,holdDuck=false,overAt=0;

var clouds=[],nextCloudGap=220;
var stars=[],moon={x:480,y:42,phase:0};
function initNightSky(){
 stars=[];
 for(var i=0;i<2;i++)stars.push({x:100+i*240+Math.random()*90,y:24+Math.random()*65,f:i%2});
}
initNightSky();

var night={on:false,t:0};
var flash={on:false,t:0,val:0};
var lastMilestone=0;
var obs=[];
var obsSlotUsed=[0,0,0,0,0,0];
var cldSlotUsed=[0,0,0,0,0,0];
var obsFrame=[null,null,null,null,null,null];
var cldFrame=[null,null,null,null,null,null];

function allocSlot(used){
 for(var i=0;i<6;i++){if(!used[i]){used[i]=1;return i;}}
 return -1;
}

var BOX_RUN=[[22,2,18,15],[6,18,26,17],[10,35,16,10]];
var BOX_DUCK=[[2,4,52,22]];
var BOX_SM=[[2,6,14,29],[6,1,6,34]];
var BOX_LG=[[2,10,20,39],[8,1,8,48]];
var BOX_PTERO=[[4,12,34,10],[14,4,14,20]];

function boxHit(a,b){
 return a[0]<b[0]+b[2]&&a[0]+a[2]>b[0]&&a[1]<b[1]+b[3]&&a[1]+a[3]>b[1];
}

function addObstacle(){
 if(obs.length>=6)return;
 var slot=allocSlot(obsSlotUsed);
 if(slot<0)return;
 var minGap=Math.round(120+speed*8);
 var maxGap=Math.round(minGap*1.5+100);
 var ngap=Math.round(minGap+Math.random()*(maxGap-minGap));
 var canPtero=speed>=8.5;
 var kind=canPtero?Math.floor(Math.random()*3):Math.floor(Math.random()*2);
 var size=1+Math.floor(Math.random()*3);
 if(speed<7&&size>2)size=2;
 var uid=nextObsUid++;
 if(kind===0){
  obs.push({slot:slot,uid:uid,kind:0,size:size,x:W+20,y:GROUND_Y-36,w:size*18,h:36,nextGap:ngap,f:0,ft:0,spOff:0});
 }else if(kind===1){
  obs.push({slot:slot,uid:uid,kind:1,size:size,x:W+20,y:GROUND_Y-50,w:size*24,h:50,nextGap:ngap,f:0,ft:0,spOff:0});
 }else{
  var ys=[GROUND_Y-36,GROUND_Y-62,GROUND_Y-86];
  var py=ys[Math.floor(Math.random()*ys.length)];
  var so=(Math.random()>0.5?0.8:-0.8);
  obs.push({slot:slot,uid:uid,kind:2,size:1,x:W+20,y:py,w:46,h:36,nextGap:ngap,f:0,ft:0,spOff:so});
 }
}

function checkCollisions(){
 var tx=TREX_X,ty=trex.ducking&&!trex.jumping?TREX_DUCK_Y:trex.y;
 var tBoxes=trex.ducking&&!trex.jumping?BOX_DUCK:BOX_RUN;
 var outerT=[tx+1,ty+1,(trex.ducking&&!trex.jumping?56:44)-2,(trex.ducking&&!trex.jumping?28:46)-2];
 for(var i=0;i<obs.length;i++){
  var o=obs[i];
  var outerO=[o.x+1,o.y+1,o.w-2,o.h-2];
  if(!boxHit(outerT,outerO))continue;
  var oBoxes=o.kind===2?BOX_PTERO:(o.kind===1?BOX_LG:BOX_SM);
  var step=(o.kind===1)?24:(o.kind===0?18:0);
  var cnt=(o.kind===2)?1:o.size;
  for(var k=0;k<cnt;k++){
   var ox=o.x+k*step;
   for(var ti=0;ti<tBoxes.length;ti++){
    var tb=tBoxes[ti];
    var ta=[tx+tb[0],ty+tb[1],tb[2],tb[3]];
    for(var oi=0;oi<oBoxes.length;oi++){
     var ob=oBoxes[oi];
     var oa=[ox+ob[0],o.y+ob[1],ob[2],ob[3]];
     if(boxHit(ta,oa))return true;
    }
   }
  }
 }
 return false;
}

function pad5(n){var s=String(lo2(99999,hi2(0,n)));while(s.length<5)s='0'+s;return s;}

// -- DOM state-diff cache (zero layout reflows in PLAY) ------------
var PARK='translate(-200px,0px)';
var dc={
 night:false,
 trexBg:'0 0',trexPos:'',
 hClipL:18,hClipW:56,h1Pos:'translate(0px,0px)',h2Pos:'translate(600px,0px)',
 cldPos:[PARK,PARK,PARK,PARK,PARK,PARK],
 obsKey:['','','','','',''],obsPos:[PARK,PARK,PARK,PARK,PARK,PARK],
 moonPos:PARK,moonBg:'-280px -100px',
 stPos:[PARK,PARK],stBg:['-496px 0','-496px 0'],
 hiOp:'0',hiStr:'',
 scOp:'0',scStr:'',
 overOp:'0'
};

var TREX_BG={
 idle:'0 0',
 blink:'-56px 0',
 r1:'-112px 0',
 r2:'-168px 0',
 crash:'-224px 0',
 d1:'-280px 0',
 d2:'-336px 0'
};

function obsBg(o){
 if(o.kind===0){
  if(o.size===1)return '-0px -48px';
  if(o.size===2)return '-72px -48px';
  return '-144px -48px';
 }
 if(o.kind===1){
  if(o.size===1)return '-216px -48px';
  if(o.size===2)return '-288px -48px';
  return '-360px -48px';
 }
 return (o.f===0)?'-432px -48px':'-504px -48px';
}

function updateDigits(els,prevStr,newStr,isHi){
 var base=isHi?152:0;
 for(var i=0;i<5;i++){
  var ch=newStr.charAt(i);
  if(prevStr.charAt(i)!==ch){
   var d=parseInt(ch,10)||0;
   els[i].style.backgroundPosition=(-(base+d*12))+'px -100px';
  }
 }
}

function renderGame(){
 if(dc.night!==night.on){
  dc.night=night.on;
  card.className=night.on?'ws-dino-night':'';
 }

 var hl=(ST==='WAIT')?18:0;
 var hw=(ST==='WAIT')?Math.round(INTRO_W):W;
 if(dc.hClipL!==hl){dc.hClipL=hl;hclipEl.style.left=hl+'px';}
 if(dc.hClipW!==hw){dc.hClipW=hw;hclipEl.style.width=hw+'px';}
 if(ST==='WAIT'){
  if(dc.h1Pos!=='translate(0px,0px)'){dc.h1Pos='translate(0px,0px)';h1El.style.transform=dc.h1Pos;}
  if(dc.h2Pos!=='translate(600px,0px)'){dc.h2Pos='translate(600px,0px)';h2El.style.transform=dc.h2Pos;}
 }else{
  var hx1=Math.round(hScroll);
  var p1='translate('+hx1+'px,0px)';
  var p2='translate('+(hx1+W)+'px,0px)';
  if(dc.h1Pos!==p1){dc.h1Pos=p1;h1El.style.transform=p1;}
  if(dc.h2Pos!==p2){dc.h2Pos=p2;h2El.style.transform=p2;}
 }

 if(night.on){
  var mbg=(-(280+moon.phase*24))+'px -100px';
  if(dc.moonBg!==mbg){dc.moonBg=mbg;moonEl.style.backgroundPosition=mbg;}
  var mp='translate('+Math.round(moon.x-10)+'px,'+Math.round(moon.y-10)+'px)';
  if(dc.moonPos!==mp){dc.moonPos=mp;moonEl.style.transform=mp;}
  for(var si=0;si<2;si++){
   var s=stars[si];
   var sbg=(s.f===0?'-496px 0':'-510px 0');
   if(dc.stBg[si]!==sbg){dc.stBg[si]=sbg;stEls[si].style.backgroundPosition=sbg;}
   var sp='translate('+Math.round(s.x)+'px,'+Math.round(s.y)+'px)';
   if(dc.stPos[si]!==sp){dc.stPos[si]=sp;stEls[si].style.transform=sp;}
  }
 }else{
  if(dc.moonPos!==PARK){dc.moonPos=PARK;moonEl.style.transform=PARK;}
  if(dc.stPos[0]!==PARK){dc.stPos[0]=PARK;stEls[0].style.transform=PARK;}
  if(dc.stPos[1]!==PARK){dc.stPos[1]=PARK;stEls[1].style.transform=PARK;}
 }

 for(var i=0;i<6;i++){cldFrame[i]=null;obsFrame[i]=null;}
 for(var ci=0;ci<clouds.length;ci++)cldFrame[clouds[ci].slot]=clouds[ci];
 for(var cs=0;cs<6;cs++){
  var c=cldFrame[cs];
  var cp=c?('translate('+Math.round(c.x)+'px,'+Math.round(c.y)+'px)'):PARK;
  if(dc.cldPos[cs]!==cp){dc.cldPos[cs]=cp;cldEls[cs].style.transform=cp;}
 }

 for(var oi=0;oi<obs.length;oi++)obsFrame[obs[oi].slot]=obs[oi];
 for(var os=0;os<6;os++){
  var o=obsFrame[os];
  var oel=obsEls[os];
  if(o){
   var obg=obsBg(o);
   var oKey=o.uid+':'+obg;
   if(dc.obsKey[os]!==oKey){dc.obsKey[os]=oKey;oel.style.backgroundPosition=obg;}
   var op='translate('+Math.round(o.x)+'px,'+Math.round(o.y)+'px)';
   if(dc.obsPos[os]!==op){dc.obsPos[os]=op;oel.style.transform=op;}
  }else{
   if(dc.obsPos[os]!==PARK){dc.obsPos[os]=PARK;oel.style.transform=PARK;}
  }
 }

 var tk='idle',ty=trex.y;
 if(ST==='OVER'){tk='crash';}
 else if(ST==='WAIT'&&!trex.jumping){tk=trex.blink?'blink':'idle';}
 else if(trex.jumping){tk='idle';}
 else if(trex.ducking){tk=(trex.frame===0?'d1':'d2');ty=TREX_GROUND_Y;}
 else{tk=(trex.frame===0?'r1':'r2');}
 var tbg=TREX_BG[tk];
 if(dc.trexBg!==tbg){dc.trexBg=tbg;trexEl.style.backgroundPosition=tbg;}
 var tp='translate('+TREX_X+'px,'+Math.round(ty)+'px)';
 if(dc.trexPos!==tp){dc.trexPos=tp;trexEl.style.transform=tp;}

 var wantHiOp=hiShow?'1':'0';
 if(dc.hiOp!==wantHiOp){dc.hiOp=wantHiOp;hiBox.style.opacity=wantHiOp;}
 if(hiShow){
  var hs=pad5(hi);
  if(dc.hiStr!==hs){updateDigits(hdEls,dc.hiStr,hs,true);dc.hiStr=hs;}
 }

 if(ST!=='WAIT'||hiShow){
  var curSc=Math.round(dist*DIST_COEF);
  var showCur=true,dispSc=curSc;
  if(flash.on){
   var fl=Math.floor(flash.t/250);
   showCur=(fl%2)===0;
   dispSc=flash.val;
  }
  var wantScOp=showCur?'1':'0';
  if(dc.scOp!==wantScOp){dc.scOp=wantScOp;scBox.style.opacity=wantScOp;}
  if(showCur){
   var ss=pad5(dispSc);
   if(dc.scStr!==ss){updateDigits(sdEls,dc.scStr,ss,false);dc.scStr=ss;}
  }
 }else{
  if(dc.scOp!=='0'){dc.scOp='0';scBox.style.opacity='0';}
 }

 var wantOverOp=(ST==='OVER')?'1':'0';
 if(dc.overOp!==wantOverOp){dc.overOp=wantOverOp;overBox.style.opacity=wantOverOp;}
}

var raf=window.requestAnimationFrame?function(fn){return window.requestAnimationFrame(fn);}:function(fn){return setTimeout(fn,16);};
var caf=window.cancelAnimationFrame?function(id){window.cancelAnimationFrame(id);}:function(id){clearTimeout(id);};
function nowMs(){return (window.performance&&window.performance.now)?window.performance.now():Date.now();}

function isAlive(){
 return !(!wrap||wrap.isConnected===false||(document.body&&!document.body.contains(wrap)));
}
function isAliveFast(){
 return !!(wrap&&wrap.isConnected!==false&&wrap.parentNode);
}

function ensureLoop(){
 if(VISIBLE&&!RAF_ID)RAF_ID=raf(loop);
}

function resetRun(){
 ST='PLAY';
 INTRO_W=600;hScroll=0;
 speed=SPEED_INIT;dist=0;lastMilestone=0;
 obs=[];clouds=[];nextCloudGap=140;
 for(var si=0;si<6;si++){obsSlotUsed[si]=0;cldSlotUsed[si]=0;}
 night.on=false;night.t=0;
 flash.on=false;flash.t=0;
 trex.y=TREX_GROUND_Y;trex.vy=0;trex.jumping=false;trex.ducking=false;trex.speedDrop=false;
 trex.frame=0;trex.frameT=0;trex.blink=false;
 hint.style.display='none';
 LAST_T=nowMs();
 renderGame();
 ensureLoop();
}

function doJump(){
 if(trex.jumping||trex.ducking)return;
 if(ST==='WAIT'){hint.style.display='none';ensureLoop();}
 trex.jumping=true;trex.vy=JUMP_V-(speed/10);trex.speedDrop=false;
}

function gameOver(){
 ST='OVER';overAt=Date.now();
 trex.ducking=false;trex.jumping=false;trex.speedDrop=false;
 if(trex.y>TREX_GROUND_Y)trex.y=TREX_GROUND_Y;
 var sc=Math.round(dist*DIST_COEF);
 if(sc>hi){
  hi=sc;hiShow=true;
  try{localStorage.setItem('ws_dino_hi',String(hi));}catch(e){}
 }
 renderGame();
}

function stepGame(dtMs){
 var f=lo2(50,hi2(0.5,dtMs))/16.6667;
 if(ST==='WAIT'){
  if(trex.jumping){
   trex.y+=trex.vy*f;trex.vy+=GRAV*f;
   if(trex.y>=TREX_GROUND_Y){
    trex.y=TREX_GROUND_Y;trex.vy=0;trex.jumping=false;
    ST='PLAY';INTRO_W=600;hScroll=0;hint.style.display='none';
   }
   return true;
  }else{
   var prevB=trex.blink;
   trex.blinkT+=dtMs;
   if(!trex.blink&&trex.blinkT>=trex.nextBlink){trex.blink=true;trex.blinkT=0;}
   else if(trex.blink&&trex.blinkT>=200){trex.blink=false;trex.blinkT=0;trex.nextBlink=2000+Math.random()*5000;}
   return trex.blink!==prevB;
  }
 }
 if(ST!=='PLAY')return false;

 if(INTRO_W<W)INTRO_W=lo2(W,INTRO_W+18*f);
 dist+=speed*f;
 if(speed<MAX_SPEED)speed=lo2(MAX_SPEED,speed+ACCEL*f);

 if(trex.jumping){
  var g=trex.speedDrop?GRAV*DROP_COEF:GRAV;
  trex.y+=trex.vy*f;trex.vy+=g*f;
  if(!holdJump&&!trex.speedDrop&&trex.vy<-5)trex.vy=-5;
  if(trex.y>=TREX_GROUND_Y){
   trex.y=TREX_GROUND_Y;trex.vy=0;trex.jumping=false;
   if(trex.speedDrop){trex.speedDrop=false;trex.ducking=true;}
   else trex.ducking=holdDuck;
  }
 }else{
  trex.ducking=holdDuck;
 }

 trex.frameT+=dtMs;
 var fDur=trex.ducking?125:83;
 if(trex.frameT>=fDur){trex.frame=(trex.frame+1)%2;trex.frameT=0;}

 var dx=speed*f;
 hScroll-=dx;
 if(hScroll<=-W)hScroll+=W;

 if(clouds.length===0||(W-clouds[clouds.length-1].x)>=nextCloudGap&&clouds.length<6){
  var cs=allocSlot(cldSlotUsed);
  if(cs>=0){
   clouds.push({slot:cs,x:W+20,y:22+Math.floor(Math.random()*68)});
   nextCloudGap=120+Math.random()*280;
  }
 }
 for(var ci=clouds.length-1;ci>=0;ci--){
  clouds[ci].x-=dx*0.2;
  if(clouds[ci].x<-60){
   cldSlotUsed[clouds[ci].slot]=0;
   clouds.splice(ci,1);
  }
 }

 if(obs.length===0){
  if(dist>150)addObstacle();
 }else{
  var last=obs[obs.length-1];
  if(W-last.x>=last.nextGap)addObstacle();
 }
 for(var oi=obs.length-1;oi>=0;oi--){
  var o=obs[oi];
  o.x-=(speed+o.spOff)*f;
  if(o.kind===2){o.ft+=dtMs;if(o.ft>=166){o.f=(o.f+1)%2;o.ft=0;}}
  if(o.x+o.w<-20){
   obsSlotUsed[o.slot]=0;
   obs.splice(oi,1);
  }
 }

 var sc=Math.round(dist*DIST_COEF);
 var ms=Math.floor(sc/100);
 if(ms>0&&ms>lastMilestone){lastMilestone=ms;flash.on=true;flash.t=0;flash.val=ms*100;}
 if(flash.on){flash.t+=dtMs;if(flash.t>=2000)flash.on=false;}

 if(!night.on&&sc>0&&Math.floor(sc/INVERT_DIST)>Math.floor(((dist-dx)*DIST_COEF)/INVERT_DIST)){
  night.on=true;night.t=0;moon.phase=(moon.phase+1)%7;
 }
 if(night.on){
  night.t+=dtMs;
  if(night.t>=INVERT_DUR)night.on=false;
  moon.x-=dx*0.04;if(moon.x<-40)moon.x=W+40;
  for(var si=0;si<stars.length;si++){stars[si].x-=dx*0.07;if(stars[si].x<-20)stars[si].x=W+Math.random()*60;}
 }

 if(checkCollisions()){gameOver();return false;}
 return true;
}

function loop(){
 if(!isAliveFast()){stopAll();return;}
 if(!VISIBLE||ST==='OVER'){RAF_ID=0;return;}
 var now=nowMs();
 var dt=LAST_T?(now-LAST_T):16.6667;
 LAST_T=now;
 if(stepGame(dt))renderGame();
 if(!VISIBLE||ST==='OVER'){RAF_ID=0;return;}
 RAF_ID=raf(loop);
}

function notifyHost(ev){
 try{
  if(PAGE_TOKEN&&window.engine&&typeof window.engine.trigger==='function'){
   window.engine.trigger('workshopPageEvent',PAGE_TOKEN+'\n'+ev+'\n');
  }
 }catch(e){}
}

function showOverlay(){
 if(!PREVIEW&&!CFG.on)return;
 fitSize();
 if(VISIBLE)return;
 VISIBLE=true;
 wrap.style.display='flex';
 LAST_T=nowMs();
 hint.style.display=(ST==='WAIT')?'block':'none';
 renderGame();
 notifyHost('dino_open');
 try{card.focus();}catch(e){}
 if(FOCUS_TID){clearTimeout(FOCUS_TID);FOCUS_TID=0;}
 FOCUS_TID=setTimeout(function(){
  FOCUS_TID=0;
  if(VISIBLE){try{card.focus();}catch(e){}}
 },50);
 ensureLoop();
}

function hideOverlay(){
 if(!VISIBLE)return;
 VISIBLE=false;
 holdJump=false;holdDuck=false;
 if(FOCUS_TID){clearTimeout(FOCUS_TID);FOCUS_TID=0;}
 wrap.style.display='none';
 if(RAF_ID){caf(RAF_ID);RAF_ID=0;}
 notifyHost('dino_close');
}

function startOrJump(){
 if(ST==='WAIT'){
  if(!trex.jumping)doJump();
 }else if(ST==='PLAY'){
  doJump();
 }else if(ST==='OVER'){
  if(Date.now()-overAt>=250)resetRun();
 }
}

function handleKey(vk,down){
 if(!VISIBLE)return false;
 var isJump=(vk===32||vk===38||vk===87);
 var isDuck=(vk===40||vk===83);
 if(!isJump&&!isDuck)return false;
 if(down){
  if(isJump){
   if(!holdJump)startOrJump();
   holdJump=true;
  }else if(isDuck){
   holdDuck=true;
   if(ST==='PLAY'&&trex.jumping)trex.speedDrop=true;
   else if(ST==='PLAY'&&!trex.jumping)trex.ducking=true;
  }
 }else{
  if(isJump)holdJump=false;
  if(isDuck)holdDuck=false;
 }
 return true;
}

function isWorkshopOpen(){
 try{
  if(window.hassleWorkshopUI&&typeof window.hassleWorkshopUI.isOpen==='function'){
   return !!window.hassleWorkshopUI.isOpen();
  }
  var ws=document.getElementById('hws-root');
  if(!ws)return false;
  if(window.getComputedStyle)return window.getComputedStyle(ws).display!=='none';
  return ws.style.display==='block'||ws.style.display==='flex';
 }catch(e){}
 return false;
}

function canPlay(){
 if(!VISIBLE)return false;
 try{
  if(typeof window.isOpenedChat==='function'&&window.isOpenedChat())return false;
  if(isWorkshopOpen())return false;
  if(!PREVIEW&&window.getInterfaceStatus&&(window.getInterfaceStatus('Authorization')||window.getInterfaceStatus('Loading')))return false;
  var ae=document.activeElement;
  if(ae&&ae.tagName){
   var tn=String(ae.tagName).toUpperCase();
   if(tn==='INPUT'||tn==='TEXTAREA')return false;
  }
 }catch(e){}
 return true;
}

function keyToVk(e){
 var k=e.keyCode||e.which||0;
 if(k===32||k===38||k===40||k===87||k===83)return k;
 var code=e.code||'';
 if(code==='Space')return 32;
 if(code==='ArrowUp')return 38;
 if(code==='ArrowDown')return 40;
 if(code==='KeyW')return 87;
 if(code==='KeyS')return 83;
 var key=e.key||'';
 if(key===' '||key==='Spacebar')return 32;
 if(key==='ArrowUp'||key==='Up')return 38;
 if(key==='ArrowDown'||key==='Down')return 40;
 return 0;
}

function onKeyDown(e){
 var k=keyToVk(e);
 if(!k)return;
 if(!canPlay())return;
 if(e.preventDefault)e.preventDefault();
 if(e.stopPropagation)e.stopPropagation();
 if(e.repeat&&(k===32||k===38||k===87))return;
 handleKey(k,true);
}

function onKeyUp(e){
 var k=keyToVk(e);
 if(!k)return;
 if(!VISIBLE){holdJump=false;holdDuck=false;return;}
 handleKey(k,false);
 if(!canPlay())return;
 if(e.preventDefault)e.preventDefault();
 if(e.stopPropagation)e.stopPropagation();
}

function onCardMouseDown(e){
 if(e.button!==undefined&&e.button!==0)return;
 try{card.focus();}catch(ex){}
 if(!canPlay())return;
 if(e.preventDefault)e.preventDefault();
 startOrJump();
}

function onResize(){if(VISIBLE)fitSize();}

function tickWatch(){
 if(!isAlive()){stopAll();return;}
 try{
  if(!PREVIEW){
   if(window.getInterfaceStatus&&(window.getInterfaceStatus('Authorization')||window.getInterfaceStatus('Loading'))){
    LAST_Q=0;DISMISSED=false;hideOverlay();return;
   }
   var st=window.App&&window.App.$store&&window.App.$store.state&&window.App.$store.state.player;
   if(st&&st.isPlayerConnected){LAST_Q=0;DISMISSED=false;hideOverlay();return;}
   if(window.getInterfaceStatus&&window.getInterfaceStatus('Connect')&&window.getInterface){
    var ci=window.getInterface('Connect');
    var q=(ci&&typeof ci.queue==='number')?ci.queue:0;
    if(q>0)window.sokolovdsDinoSetQueue(q);
    else if(LAST_Q>0&&q<=0){LAST_Q=0;DISMISSED=false;hideOverlay();}
   }else if(LAST_Q>0){
    LAST_Q=0;DISMISSED=false;
   }
  }
 }catch(e){}
}

function stopAll(){
 hideOverlay();
 if(WATCH_IV){clearInterval(WATCH_IV);WATCH_IV=0;}
 if(FOCUS_TID){clearTimeout(FOCUS_TID);FOCUS_TID=0;}
 try{window.removeEventListener('keydown',onKeyDown,true);}catch(e){}
 try{window.removeEventListener('keyup',onKeyUp,true);}catch(e){}
 try{card.removeEventListener('mousedown',onCardMouseDown);}catch(e){}
 try{window.removeEventListener('resize',onResize);}catch(e){}
}

window.addEventListener('keydown',onKeyDown,true);
window.addEventListener('keyup',onKeyUp,true);
card.addEventListener('mousedown',onCardMouseDown);
window.addEventListener('resize',onResize);
WATCH_IV=setInterval(tickWatch,500);

window.__sokolovdsDinoStop=stopAll;
window.sokolovdsDinoSetQueue=function(place){
 if(typeof place!=='number'||place<=0)return;
 LAST_Q=place;
 if(DISMISSED&&!PREVIEW)return;
 if(!CFG.on&&!PREVIEW){hideOverlay();return;}
 if(!VISIBLE&&place>CFG.thr)showOverlay();
};
window.sokolovdsDinoSetCfg=function(onFlag,thrVal){
 CFG.on=!!onFlag;
 CFG.thr=thrc(thrVal);
 if(!CFG.on&&!PREVIEW){hideOverlay();return;}
 if(!VISIBLE&&!DISMISSED&&LAST_Q>0&&LAST_Q>CFG.thr)showOverlay();
};
window.sokolovdsDinoHide=function(){
 DISMISSED=false;LAST_Q=0;PREVIEW=false;hideOverlay();
};
window.sokolovdsDinoPreview=function(onFlag){
 PREVIEW=!!onFlag;
 if(PREVIEW){
  DISMISSED=false;
  try{if(window.hassleWorkshopUI&&window.hassleWorkshopUI.close)window.hassleWorkshopUI.close();}catch(e){}
  showOverlay();
 }else if(LAST_Q<=0||!CFG.on||LAST_Q<=CFG.thr||DISMISSED){
  hideOverlay();
 }
};
})
