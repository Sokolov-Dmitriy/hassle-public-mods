(function(on,sz,st,po,hh){
if(!root||!root.querySelector)return;
var t=root.querySelector('#wsclk-s-tgl');
if(t)t.className='wsclk-tgl'+(on?' wsclk-tgl--on':'');
var ht=root.querySelector('#wsclk-s-hud');
if(ht)ht.className='wsclk-tgl'+(hh?' wsclk-tgl--on':'');
var se=root.querySelector('#wsclk-s-sz');
if(se)se.textContent=sz+' px';
var sts=['hassle','workshop','reseller'];
for(var i=0;i<sts.length;i++){
 var el=root.querySelector('#wsclk-st-'+sts[i]);
 if(el)el.className='wsclk-card'+(st===i?' wsclk-card--on':'');
}
var pos=['bottom_center','under_map'];
for(var j=0;j<pos.length;j++){
 var pel=root.querySelector('#wsclk-pos-'+pos[j]);
 if(pel)pel.className='wsclk-pos'+(j===0?' wsclk-pos-l':'')+(po===j?' wsclk-pos--on':'');
}
}))
