
'use strict';
// Skyline Strike, browser arcade edition. Original game: Shirsha Mitra.
// No downloads or third-party runtime. Coordinates are in a 480 x 700 playfield.
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const dist=(a,b)=>Math.hypot(a.x-b.x,a.y-b.y);
class Model {
 constructor(){this.scene='menu';this.player={x:240,y:580};this.hp=100;this.score=0;this.time=0;this.shot=0;this.spawn=.3;this.inv=0;this.bullets=[];this.foes=[];this.drops=[];this.sparks=[];this.weapon=0;this.weaponTime=0;this.kills=0;this.boss=null;this.wave=1;this.bossStarted=false;this.loss='';}
 press(){}
 burst(x,y,color){for(let i=0;i<14;i++){const a=i*Math.PI*2/14,s=35+Math.random()*100;this.sparks.push({x,y,vx:Math.cos(a)*s,vy:Math.sin(a)*s,t:.45,c:color});}}
 hit(){if(this.inv>0)return;this.hp-=20;this.inv=1.2;this.burst(this.player.x,this.player.y,'#ff7d99');if(this.hp<=0){this.hp=0;this.scene='lose';this.loss='Watch the pink projectiles and keep moving sideways.';}}
 step(dt,keys=new Set(),pointer=null){if(this.scene!=='play')return;this.time+=dt;this.wave=Math.min(4,1+Math.floor(this.time/15));this.inv=Math.max(0,this.inv-dt);this.shot-=dt;this.weaponTime-=dt;if(this.weaponTime<=0)this.weapon=0;
 let dx=Number(keys.has('ArrowRight')||keys.has('KeyD'))-Number(keys.has('ArrowLeft')||keys.has('KeyA')),dy=Number(keys.has('ArrowDown')||keys.has('KeyS'))-Number(keys.has('ArrowUp')||keys.has('KeyW'));if(dx&&dy){dx*=Math.SQRT1_2;dy*=Math.SQRT1_2;}this.player.x=clamp(this.player.x+dx*300*dt,24,456);this.player.y=clamp(this.player.y+dy*300*dt,100,655);if(pointer){this.player.x=clamp(pointer.x,24,456);this.player.y=clamp(pointer.y,100,655);}
 // Keyboard Space or held pointer fires repeated independent projectiles.
 if((keys.has('Space')||keys.has('PointerFire'))&&this.shot<=0){for(const vx of this.weapon?[-100,0,100]:[0])this.bullets.push({x:this.player.x,y:this.player.y-24,vx,vy:-570,enemy:false});this.shot=.14;}
 if(this.time>=48&&!this.bossStarted){this.bossStarted=true;this.boss={x:240,y:115,hp:85,max:85,fire:.8};this.foes=[];this.burst(240,115,'#ffd48a');}
 if(!this.bossStarted){this.spawn-=dt;if(this.spawn<=0){this.spawn=.85-this.wave*.1;this.foes.push({x:35+Math.random()*410,y:-35,hp:this.wave>2?2:1,v:65+this.wave*16,fire:.8+Math.random(),phase:Math.random()*6});}}
 for(const f of this.foes){f.y+=f.v*dt;f.x=clamp(f.x+Math.sin(this.time*2+f.phase)*24*dt,25,455);f.fire-=dt;if(f.fire<=0){const len=Math.max(1,dist(f,this.player));this.bullets.push({x:f.x,y:f.y+18,vx:(this.player.x-f.x)/len*155,vy:(this.player.y-f.y)/len*155,enemy:true});f.fire=1.7;}}
 if(this.boss){const b=this.boss;b.x=240+Math.sin(this.time*1.1)*140;b.fire-=dt;if(b.fire<=0){for(let i=-2;i<=2;i++)this.bullets.push({x:b.x,y:b.y+28,vx:i*70,vy:180-Math.abs(i)*18,enemy:true});b.fire=.8;}}
 for(const b of this.bullets){b.x+=b.vx*dt;b.y+=b.vy*dt;if(b.dead)continue;if(b.enemy){if(dist(b,this.player)<21){b.dead=true;this.hit();}}else{const f=this.foes.find(f=>!f.dead&&dist(b,f)<25);if(f){b.dead=true;f.hp--;if(f.hp<=0){f.dead=true;this.kills++;this.score+=100;this.burst(f.x,f.y,'#79e6dd');if(this.kills%6===0)this.drops.push({x:f.x,y:f.y,type:this.kills%12===0?'heal':'spread'});}}else if(this.boss&&Math.abs(b.x-this.boss.x)<62&&Math.abs(b.y-this.boss.y)<30){b.dead=true;this.boss.hp--;this.score+=10;if(this.boss.hp<=0){this.burst(this.boss.x,this.boss.y,'#ffd48a');this.boss=null;this.score+=2500+this.hp*10;this.scene='win';}}}}
 for(const f of this.foes)if(!f.dead&&dist(f,this.player)<37){f.dead=true;this.hit();}
 for(const d of this.drops){d.y+=75*dt;if(dist(d,this.player)<30){d.dead=true;this.score+=50;if(d.type==='heal')this.hp=Math.min(100,this.hp+25);else{this.weapon=1;this.weaponTime=10;}}}
 this.foes=this.foes.filter(f=>!f.dead&&f.y<745);this.bullets=this.bullets.filter(b=>!b.dead&&b.y>-35&&b.y<740&&b.x>-25&&b.x<505);this.drops=this.drops.filter(d=>!d.dead&&d.y<730);for(const p of this.sparks){p.x+=p.vx*dt;p.y+=p.vy*dt;p.t-=dt;}this.sparks=this.sparks.filter(p=>p.t>0);
 }
}
function draw(ctx,g,{text,rect,glow,C}){
 const bg=ctx.createLinearGradient(0,0,480,700);bg.addColorStop(0,'#0d1b31');bg.addColorStop(1,'#08111f');ctx.fillStyle=bg;ctx.fillRect(0,0,480,700);for(let i=0;i<70;i++){const x=(i*131+29)%480,y=(i*173+g.time*(18+(i%3)*15))%700;ctx.globalAlpha=.3+(i%4)*.12;rect(x,y,i%3===0?2:1,i%3===0?7:3,'#80b0dc');}ctx.globalAlpha=1;
 const plane=(x,y,color,enemy=false,scale=1)=>{ctx.save();ctx.translate(x,y);if(enemy)ctx.rotate(Math.PI);ctx.scale(scale,scale);ctx.shadowColor=color;ctx.shadowBlur=14;ctx.fillStyle=color;ctx.beginPath();ctx.moveTo(0,-26);ctx.lineTo(10,-5);ctx.lineTo(27,18);ctx.lineTo(8,11);ctx.lineTo(0,24);ctx.lineTo(-8,11);ctx.lineTo(-27,18);ctx.lineTo(-10,-5);ctx.closePath();ctx.fill();ctx.shadowBlur=0;rect(-4,-10,8,18,'#10283c',4);ctx.restore();};
 for(const d of g.drops){glow(d.x,d.y,36,d.type==='heal'?C.gold:C.cyan);text(d.type==='heal'?'+':'W',d.x,d.y+6,20,C.ink,'center');}
 for(const b of g.bullets){ctx.shadowColor=b.enemy?C.red:C.cyan;ctx.shadowBlur=10;rect(b.x-2,b.y-7,4,b.enemy?12:19,b.enemy?C.red:C.cyan,3);}ctx.shadowBlur=0;
 for(const f of g.foes)plane(f.x,f.y,C.red,true,.8);if(g.boss){const b=g.boss;plane(b.x,b.y,C.gold,true,2.4);rect(70,93,340,5,'#302f36',2);rect(70,93,340*b.hp/b.max,5,C.gold,2);text('SKY FORTRESS',240,87,11,C.gold,'center');}
 if(!(g.inv>0&&Math.floor(g.inv*12)%2))plane(g.player.x,g.player.y,C.cyan);for(const p of g.sparks){ctx.globalAlpha=p.t/.45;rect(p.x,p.y,3,3,p.c);}ctx.globalAlpha=1;
 rect(0,0,480,65,'#0b1525');text('SKYLINE STRIKE',20,26,18,C.cyan);text(String(g.score).padStart(6,'0'),460,28,23,C.ink,'right');text(`WAVE ${g.wave} / 4`,20,49,11,C.muted);text(g.weapon?'SPREAD ACTIVE':'PULSE CANNON',460,49,11,g.weapon?C.gold:C.muted,'right');rect(20,677,440,6,'#233044',3);rect(20,677,440*g.hp/100,6,g.hp>40?C.cyan:C.red,3);text(`HULL ${g.hp}%`,20,667,11,C.muted);text(g.boss?'DEFEAT THE FORTRESS':`FORTRESS IN ${Math.max(0,Math.ceil(48-g.time))}s`,460,667,11,C.gold,'right');
}


if (typeof window !== 'undefined') window.__gameTest = {Model};
if (typeof module !== 'undefined') module.exports = {Model};
if (typeof document !== 'undefined') {
const canvas=document.querySelector('canvas'),ctx=canvas.getContext('2d');
const overlay=document.querySelector('.overlay'),title=document.querySelector('#overlay-title'),description=document.querySelector('#overlay-description'),start=document.querySelector('#start'),pause=document.querySelector('#pause');
const keys=new Set();let game=new Model(),last=0,acc=0,pointer=null;
window.__gameTest.model=()=>game;
const originalTitle=title.textContent,originalDescription=description.textContent;
const C={ink:'#edf6ff',muted:'#8da8c0',cyan:'#79e6dd',gold:'#ffd48a',red:'#ff7d99'};
function text(s,x,y,size=18,color=C.ink,align='left'){ctx.fillStyle=color;ctx.font=`600 ${size}px system-ui`;ctx.textAlign=align;ctx.fillText(s,x,y);}
function rect(x,y,w,h,color,r=0){ctx.fillStyle=color;ctx.beginPath();ctx.roundRect(x,y,w,h,r);ctx.fill();}
function glow(x,y,r,color){ctx.save();ctx.shadowBlur=r;ctx.shadowColor=color;ctx.fillStyle=color;ctx.beginPath();ctx.arc(x,y,r/4,0,Math.PI*2);ctx.fill();ctx.restore();}
function showOverlay(){const s=game.scene;overlay.hidden=s==='play';pause.textContent=s==='pause'?'Resume / P':'Pause / P';if(s==='menu'){title.textContent=originalTitle;description.textContent=originalDescription;start.textContent='Start game';}else if(s==='pause'){title.textContent='Take a breather.';description.textContent='Your run is paused. Resume when you are ready.';start.textContent='Resume game';}else if(s==='win'){title.textContent='Mission complete.';description.textContent=`You did it. Final score: ${game.score.toLocaleString()}. Play again and beat your best.`;start.textContent='Play again';}else if(s==='lose'){title.textContent='One more run?';description.textContent=`Final score: ${game.score.toLocaleString()}. ${game.loss||'Press restart and try a different approach.'}`;start.textContent='Try again';}}
function begin(){if(game.scene==='pause')game.scene='play';else{game=new Model();game.scene='play';}keys.clear();pointer=null;showOverlay();canvas.focus();}
function togglePause(){if(game.scene==='play'){game.scene='pause';keys.clear();pointer=null;}else if(game.scene==='pause')game.scene='play';showOverlay();}
start.addEventListener('click',begin);pause.addEventListener('click',togglePause);document.querySelector('#restart').addEventListener('click',()=>{game=new Model();game.scene='play';keys.clear();pointer=null;showOverlay();canvas.focus();});
window.addEventListener('keydown',e=>{if(['ArrowLeft','ArrowRight','ArrowUp','ArrowDown','Space'].includes(e.code))e.preventDefault();if(e.repeat)return;if(e.code==='Enter'&&game.scene!=='play'){begin();return;}if(e.code==='KeyP'||e.code==='Escape'){togglePause();return;}if(e.code==='KeyR'){game=new Model();game.scene='play';showOverlay();}if(game.scene==='play'){if(['ArrowLeft','ArrowRight','ArrowUp','ArrowDown','KeyA','KeyD','KeyW','KeyS'].includes(e.code))pointer=null;keys.add(e.code);game.press?.(e.code);}});
window.addEventListener('keyup',e=>keys.delete(e.code));window.addEventListener('blur',()=>{if(game.scene==='play'){game.scene='pause';showOverlay();}keys.clear();pointer=null;});
function pos(e){const r=canvas.getBoundingClientRect();return{x:(e.clientX-r.left)*canvas.width/r.width,y:(e.clientY-r.top)*canvas.height/r.height};}
canvas.addEventListener('pointerdown',e=>{if(game.scene!=='play')return;pointer=pos(e);keys.add('PointerFire');canvas.setPointerCapture(e.pointerId);game.press?.('PointerFire');});
canvas.addEventListener('pointermove',e=>{if(e.pointerType==='mouse'||e.buttons)pointer=pos(e);});
canvas.addEventListener('pointerup',()=>{keys.delete('PointerFire');pointer=null;});canvas.addEventListener('pointercancel',()=>{keys.delete('PointerFire');pointer=null;});
for(const button of document.querySelectorAll('[data-key]')){const key=button.dataset.key;button.addEventListener('pointerdown',e=>{e.preventDefault();if(game.scene!=='play')return;if(['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(key))pointer=null;keys.add(key);button.classList.add('active');button.setPointerCapture(e.pointerId);game.press?.(key);});const release=()=>{keys.delete(key);button.classList.remove('active');};button.addEventListener('pointerup',release);button.addEventListener('pointercancel',release);}
let priorScene=game.scene;
function frame(now){const dt=Math.min((now-last)/1000||0,0.06);last=now;acc+=dt;while(acc>=1/120){if(game.scene==='play')game.step(1/120,keys,pointer);acc-=1/120;}draw(ctx,game,{text,rect,glow,C});if(priorScene!==game.scene){showOverlay();priorScene=game.scene;}requestAnimationFrame(frame);}
showOverlay();requestAnimationFrame(frame);
}
