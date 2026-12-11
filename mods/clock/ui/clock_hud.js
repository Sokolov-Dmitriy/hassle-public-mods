(function(v,s,st,po,hh){
if(!root)return;
function szc(x){x=Math.round(x)||15;if(x<12)x=12;if(x>30)x=30;return x;}
function stc(x){x=Math.round(x);return(x===1||x===2)?x:0;}
function poc(x){x=Math.round(x);return(x===1)?1:0;}
if(root.__sokolovdsClockReady&&root.querySelector&&root.querySelector('#sokolovds-clock')){
 try{if(window.sokolovdsClockSet)window.sokolovdsClockSet(v,s,st,po,hh);}catch(e){}
 return;
}
if(window.__sokolovdsClockResetLift){try{window.__sokolovdsClockResetLift();}catch(e){}}
if(window.__sokolovdsClockIv){try{clearInterval(window.__sokolovdsClockIv);}catch(e){}window.__sokolovdsClockIv=0;}
root.__sokolovdsClockReady=1;
root.style.cssText='position:fixed;left:0;top:0;width:100%;height:100%;z-index:90000;pointer-events:none;';
var d=root.querySelector?root.querySelector('#sokolovds-clock'):null;
if(!d)return;
var frame=root.querySelector('#sokolovds-clock-frame');
var body=root.querySelector('#sokolovds-clock-body');
var ico=root.querySelector('#sokolovds-clock-ico');
var hmsEl=root.querySelector('#sokolovds-clock-hms');
var msEl=root.querySelector('#sokolovds-clock-ms');
if(!frame||!body||!ico||!hmsEl||!msEl)return;
var SET={on:!!v,sz:szc(s),st:stc(st),pos:poc(po),hh:(hh===undefined?true:!!hh)};
var lastFW=0,lastFH=0,lastMap=null,slowTick=0,needSlow=true,shown=false,lastHms='',liftedEl=null,appliedLift=0,savedMargin='';
var LIFT_ATTR='data-ws-mod-lift';
var SLOW_TICKS=10; // 10*25 ms = 250 ms: HUD visibility, minimap geometry, placement
function resetLift(){
 if(liftedEl){
  try{
   // restore only our own value: if someone else changed marginBottom after us, leave it alone
   if(liftedEl.style.marginBottom===appliedLift+'px')liftedEl.style.marginBottom=savedMargin;
   if(liftedEl.getAttribute&&liftedEl.getAttribute(LIFT_ATTR)==='sokolovds.clock')liftedEl.removeAttribute(LIFT_ATTR);
  }catch(e){}
  liftedEl=null;appliedLift=0;savedMargin='';
 }
}
window.__sokolovdsClockResetLift=resetLift;
function syncFrame(){
 if(SET.st!==1)return;
 var w=d.offsetWidth,h=d.offsetHeight;
 if(w<10||h<10)return;
 var dw=w-lastFW;if(dw<0)dw=-dw;
 var dh=h-lastFH;if(dh<0)dh=-dh;
 if(dw<=1&&dh<=1)return;
 lastFW=w;lastFH=h;
 var c=Math.round(h*0.24);if(c<6)c=6;
 frame.setAttribute('width',String(w));
 frame.setAttribute('height',String(h));
 frame.setAttribute('viewBox','0 0 '+w+' '+h);
 var pts=c+',0.5 '+(w-c)+',0.5 '+(w-0.5)+','+c+' '+(w-0.5)+','+(h-c)+' '+(w-c)+','+(h-0.5)+' '+c+','+(h-0.5)+' 0.5,'+(h-c)+' 0.5,'+c;
 frame.innerHTML='<polygon points="'+pts+'" fill="rgba(11,16,22,0.78)" stroke="rgba(88,185,204,0.58)" stroke-width="1"/>';
}
function measureMap(){
 try{
  var h=interface('Hud'),el=h&&h.$el;
  if(el&&el.querySelector){
   var radWrap=el.querySelector('.hud-radmir-radar');
   var rad=el.querySelector('.hud-radmir-radar__radar');
   if(rad&&rad.getBoundingClientRect){
    var r=rad.getBoundingClientRect();
    if(r&&r.width>20&&r.height>20){
     var curLift=(liftedEl===radWrap&&radWrap&&radWrap.style.marginBottom===appliedLift+'px')?appliedLift:0;
     lastMap={kind:1,wrap:radWrap,cx:r.left+r.width*0.5,natBot:r.bottom+curLift,h:r.height};
     return;
    }
   }
   var hmap=el.querySelector('.hud-hassle-radar__map');
   if(hmap&&hmap.getBoundingClientRect){
    var hr=hmap.getBoundingClientRect();
    if(hr&&hr.width>20&&hr.height>20){
     var inner=hmap.querySelector('.hud-hassle-map');
     var cx=hr.left+hr.width*0.5;
     if(inner&&inner.getBoundingClientRect){
      var ir=inner.getBoundingClientRect();
      if(ir&&ir.width>20)cx=ir.left+ir.width*0.5;
     }
     lastMap={kind:2,wrap:null,cx:cx,natBot:hr.bottom,h:hr.height};
     return;
    }
   }
  }
 }catch(e){}
 if(!lastMap){
  var vh=window.innerHeight||1080;
  lastMap={kind:0,wrap:null,cx:vh*0.1955,natBot:vh*0.9532,h:vh*0.213};
 }
}
function place(forceMeasure){
 if(SET.pos===0){
  resetLift();
  d.style.left='50%';d.style.bottom='16px';d.style.top='auto';d.style.transform='translateX(-50%)';
  return;
 }
 if(forceMeasure||!lastMap)measureMap();
 var cx=lastMap.cx;
 var cw=d.offsetWidth||120;
 var ch=d.offsetHeight||28;
 var vw=window.innerWidth||1920,vh=window.innerHeight||1080;
 var half=Math.round(cw*0.5);
 var minCx=half+8;
 var maxCx=vw-half-8;if(maxCx<minCx)maxCx=minCx;
 if(cx<minCx)cx=minCx;if(cx>maxCx)cx=maxCx;
 cx=Math.round(cx);
 if(lastMap.kind===2){
  resetLift();
  var top=Math.round(lastMap.natBot+8);
  if(top+ch>vh-6){top=Math.round(vh-ch-6);if(top<6)top=6;}
  d.style.left=cx+'px';d.style.top=top+'px';d.style.bottom='auto';d.style.transform='translateX(-50%)';
  return;
 }
 d.style.left=cx+'px';d.style.bottom='14px';d.style.top='auto';d.style.transform='translateX(-50%)';
 if(lastMap.kind===1&&lastMap.wrap){
  var clockTop=vh-14-ch;
  var natVisBot=lastMap.natBot+lastMap.h*0.09;
  var needLift=Math.ceil(natVisBot-(clockTop-10));
  if(needLift<0)needLift=0;
  var wrap=lastMap.wrap;
  if(liftedEl&&liftedEl!==wrap)resetLift();
  if(liftedEl===wrap&&wrap.style.marginBottom!==appliedLift+'px'){
   // marginBottom was changed by the game or another mod: hand it over, never restore over it
   try{if(wrap.getAttribute(LIFT_ATTR)==='sokolovds.clock')wrap.removeAttribute(LIFT_ATTR);}catch(e){}
   liftedEl=null;appliedLift=0;savedMargin='';
  }
  // lift only if marginBottom is ours or free (no foreign inline value)
  if(needLift>0&&(liftedEl===wrap||!wrap.style.marginBottom)){
   var mb=needLift+'px';
   if(liftedEl!==wrap){savedMargin=wrap.style.marginBottom||'';try{wrap.setAttribute(LIFT_ATTR,'sokolovds.clock');}catch(e){}}
   if(wrap.style.marginBottom!==mb)wrap.style.marginBottom=mb;
   liftedEl=wrap;appliedLift=needLift;
  }else if(liftedEl===wrap){
   resetLift();
  }
 }else{
  resetLift();
 }
}
function apply(){
 var sz=SET.sz,st=SET.st;
 d.className=(st===1)?'wsclk-workshop':((st===2)?'wsclk-reseller':'wsclk-hassle');
 if(st===1){
  body.style.padding=Math.round(sz*0.42)+'px '+Math.round(sz*1.00)+'px';
  var icoSz=Math.round(sz*0.96);
  ico.style.cssText='display:flex;align-items:center;justify-content:center;flex-shrink:0;width:'+icoSz+'px;height:'+icoSz+'px;margin-right:'+Math.round(sz*0.44)+'px;';
  ico.innerHTML='<svg width="'+icoSz+'" height="'+icoSz+'" viewBox="0 0 24 24" fill="none" stroke="#00D9E8" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9.5"/><path d="M12 6.5 L12 12 L15.5 14.5"/></svg>';
  hmsEl.style.fontSize=sz+'px';
  hmsEl.style.color='#F4F7FA';
  hmsEl.style.fontWeight='600';
  hmsEl.style.letterSpacing='0.04em';
  hmsEl.style.lineHeight='1';
  hmsEl.style.textShadow='0 0 10px rgba(0,217,232,0.16)';
  var msSz=Math.round(sz*0.72);if(msSz<10)msSz=10;
  msEl.style.fontSize=msSz+'px';
  msEl.style.color='#00D9E8';
  msEl.style.fontWeight='600';
  msEl.style.letterSpacing='0.03em';
  msEl.style.lineHeight='1';
  msEl.style.marginLeft='2px';
  msEl.style.minWidth=Math.round(msSz*1.95)+'px';
  msEl.style.textShadow='0 0 10px rgba(0,217,232,0.35)';
  frame.style.display='block';
  lastFW=0;lastFH=0;
 }else if(st===2){
  frame.style.display='none';
  body.style.padding=Math.round(sz*0.36)+'px '+Math.round(sz*0.92)+'px';
  var dotSz=Math.round(sz*0.38);if(dotSz<6)dotSz=6;
  ico.innerHTML='';
  ico.style.cssText='display:block;flex-shrink:0;width:'+dotSz+'px;height:'+dotSz+'px;border-radius:999px;background-color:#F9572B;box-shadow:0 0 8px rgba(249,87,43,0.75);margin-right:'+Math.round(sz*0.50)+'px;';
  hmsEl.style.fontSize=sz+'px';
  hmsEl.style.color='#FFFFFF';
  hmsEl.style.fontWeight='700';
  hmsEl.style.letterSpacing='0.04em';
  hmsEl.style.lineHeight='1';
  hmsEl.style.textShadow='none';
  var rMs=Math.round(sz*0.78);if(rMs<10)rMs=10;
  msEl.style.fontSize=rMs+'px';
  msEl.style.color='#F9572B';
  msEl.style.fontWeight='600';
  msEl.style.letterSpacing='0.03em';
  msEl.style.lineHeight='1';
  msEl.style.marginLeft='2px';
  msEl.style.minWidth=Math.round(rMs*1.95)+'px';
  msEl.style.textShadow='none';
 }else{
  frame.style.display='none';
  ico.style.display='none';
  ico.innerHTML='';
  body.style.padding=Math.round(sz*0.33)+'px '+Math.round(sz*0.93)+'px';
  hmsEl.style.fontSize=sz+'px';
  hmsEl.style.color='#E8E9ED';
  hmsEl.style.fontWeight='bold';
  hmsEl.style.letterSpacing='1px';
  hmsEl.style.lineHeight='1.15';
  hmsEl.style.textShadow='none';
  msEl.style.fontSize=sz+'px';
  msEl.style.color='#E8E9ED';
  msEl.style.fontWeight='bold';
  msEl.style.letterSpacing='1px';
  msEl.style.lineHeight='1.15';
  msEl.style.marginLeft='0';
  msEl.style.minWidth='0';
  msEl.style.textShadow='none';
 }
 needSlow=true;lastHms='';
 if(d.style.display!=='none'){
  if(SET.st===1)syncFrame();
  place(true);
 }
}
// is the game HUD and minimap visible? no Hud component (game menu, loading), hidden (F7) or hidden minimap - hide the clock
function elVis(node){
 if(!node||node.nodeType!==1)return false;
 for(var n=node;n&&n.nodeType===1;n=n.parentNode){
  var cs=getComputedStyle(n);
  if(cs.display==='none'||cs.visibility==='hidden'||cs.opacity==='0')return false;
 }
 return true;
}
// visibility comes from Vue state (h.radar.show) first; DOM is only read, at most every 250 ms
function hudOn(){
 try{
  var h=interface('Hud'),el=h&&h.$el;
  if(!elVis(el))return false;
  if(h.radar&&h.radar.show===false)return false;
  var m=el.querySelector?el.querySelector('.hud-radmir-radar__map,.hud-hassle-radar__map,.hud-radmir-radar__radar'):null;
  if(!m||!elVis(m))return false;
  return true;
 }catch(e){return false;}
}
function p(n,w){var r=''+n;while(r.length<w)r='0'+r;return r;}
var iv=0;
function stop(){
 resetLift();
 if(window.__sokolovdsClockResetLift===resetLift)window.__sokolovdsClockResetLift=null;
 if(iv){clearInterval(iv);if(window.__sokolovdsClockIv===iv)window.__sokolovdsClockIv=0;iv=0;}
}
function tick(){
 if(!d||d.isConnected===false){stop();return;}
 // heavy checks (getComputedStyle walk, DOM contains, minimap geometry) only every SLOW_TICKS
 var doSlow=needSlow||(++slowTick>=SLOW_TICKS);
 if(doSlow){
  needSlow=false;slowTick=0;
  if(document.body&&!document.body.contains(d)){stop();return;}
  var show=SET.on&&(!SET.hh||hudOn());
  d.style.display=show?'flex':'none';
  if(show&&!shown){lastHms='';lastFW=0;lastFH=0;}
  shown=show;
  if(!show){resetLift();return;}
 }
 if(!shown)return;
 var t=new Date();
 var hms=p(t.getHours(),2)+':'+p(t.getMinutes(),2)+':'+p(t.getSeconds(),2);
 var ms='.'+p(t.getMilliseconds(),3);
 if(msEl.textContent!==ms)msEl.textContent=ms;
 if(hms!==lastHms){
  lastHms=hms;
  if(hmsEl.textContent!==hms)hmsEl.textContent=hms;
  if(SET.st===1)syncFrame();
 }
 if(doSlow&&SET.pos===1)place(true);
}
window.sokolovdsClockSet=function(on,sz,st,po,hh){SET.on=!!on;SET.sz=szc(sz);SET.st=stc(st);SET.pos=poc(po);SET.hh=(hh===undefined?SET.hh:!!hh);apply();tick();};
apply();tick();iv=setInterval(tick,25);window.__sokolovdsClockIv=iv;
})
