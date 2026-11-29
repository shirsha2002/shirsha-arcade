
'use strict';
// Prism Breaker: browser arcade edition of Shirsha Mitra's brick-breaker.
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
class Model{
 constructor(){this.scene='menu';this.score=0;this.lives=3;this.level=1;this.paddle={x:450,w:142,y:600};this.ball={x:450,y:579,vx:0,vy:0};this.ready=true;this.bricks=[];this.trail=[];this.sparks=[];this.time=0;this.loss='';this.build();}
 build(){this.bricks=[];for(let y=0;y<5;y++)for(let x=0;x<8;x++)this.bricks.push({x:47+x*102,y:110+y*39,w:92,h:27,hp:y<2&&this.level>1?2:1,row:y});}
 serve(){this.ball={x:this.paddle.x,y:579,vx:160*(Math.random()<.5?-1:1),vy:-340-this.level*25};this.ready=false;}
 press(code){if(this.ready&&['Space','ArrowUp','PointerFire'].includes(code))this.serve();}
 burst(x,y,c){for(let i=0;i<12;i++)this.sparks.push({x,y,vx:(Math.random()-.5)*190,vy:(Math.random()-.5)*190,t:.45,c});}
 step(dt,keys=new Set(),pointer=null){if(this.scene!=='play')return;this.time+=dt;const d=Number(keys.has('ArrowRight')||keys.has('KeyD'))-Number(keys.has('ArrowLeft')||keys.has('KeyA'));this.paddle.x=clamp(pointer?pointer.x:this.paddle.x+d*600*dt,this.paddle.w/2+20,880-this.paddle.w/2);if(this.ready){this.ball.x=this.paddle.x;this.ball.y=579;if(keys.has('Space'))this.serve();return;}
 const b=this.ball,oldX=b.x,oldY=b.y;b.x+=b.vx*dt;b.y+=b.vy*dt;this.trail.push({x:b.x,y:b.y,t:.18});
 if(b.x<29){b.x=29;b.vx=Math.abs(b.vx);}if(b.x>871){b.x=871;b.vx=-Math.abs(b.vx);}if(b.y<80){b.y=80;b.vy=Math.abs(b.vy);}
 if(b.vy>0&&oldY+9<=this.paddle.y+3&&b.y+9>=this.paddle.y&&Math.abs(b.x-this.paddle.x)<this.paddle.w/2+9){b.y=this.paddle.y-9;const t=clamp((b.x-this.paddle.x)/(this.paddle.w/2),-.95,.95),speed=Math.min(630,Math.hypot(b.vx,b.vy)+5);b.vx=t*speed*.9;b.vy=-Math.sqrt(speed*speed-b.vx*b.vx);}
 const hit=this.bricks.find(r=>r.hp>0&&b.x+9>r.x&&b.x-9<r.x+r.w&&b.y+9>r.y&&b.y-9<r.y+r.h);if(hit){hit.hp--;this.score+=hit.hp===0?100:25;this.burst(b.x,b.y,['#9f9bff','#e69add','#ffbb91','#ffe095','#79e6dd'][hit.row]);if(oldY+9<=hit.y||oldY-9>=hit.y+hit.h){b.vy*=-1;b.y=oldY;}else{b.vx*=-1;b.x=oldX;}if(this.bricks.every(r=>r.hp===0)){this.score+=this.lives*200;if(this.level===3)this.scene='win';else{this.level++;this.build();this.ready=true;this.ball={x:this.paddle.x,y:579,vx:0,vy:0};}}}
 if(b.y>665){this.lives--;if(this.lives<=0){this.scene='lose';this.loss='Aim with the paddle edge to open a path through the bricks.';}else{this.ready=true;this.ball={x:this.paddle.x,y:579,vx:0,vy:0};}}
 for(const p of this.sparks){p.x+=p.vx*dt;p.y+=p.vy*dt;p.t-=dt;}this.sparks=this.sparks.filter(p=>p.t>0);for(const p of this.trail)p.t-=dt;this.trail=this.trail.filter(p=>p.t>0);
 }
}
function draw(ctx,g,{text,rect,glow,C}){ctx.fillStyle='#091221';ctx.fillRect(0,0,900,650);for(let x=20;x<900;x+=40){ctx.strokeStyle='#132037';ctx.beginPath();ctx.moveTo(x,70);ctx.lineTo(x,630);ctx.stroke();}for(let y=70;y<640;y+=40){ctx.beginPath();ctx.moveTo(20,y);ctx.lineTo(880,y);ctx.stroke();}rect(18,69,4,562,'#2b405e',2);rect(878,69,4,562,'#2b405e',2);rect(20,69,860,3,'#2b405e',2);
 for(const r of g.bricks){if(r.hp<=0)continue;const color=['#9f9bff','#e69add','#ffbb91','#ffe095','#79e6dd'][r.row];rect(r.x,r.y,r.w,r.h,color,5);rect(r.x+3,r.y+3,r.w-6,3,'#ffffff66',2);if(r.hp===2)rect(r.x+r.w/2-11,r.y+11,22,3,'#1b213c88',1);}
 for(const p of g.trail){ctx.globalAlpha=p.t/.18*.4;glow(p.x,p.y,27,C.cyan);}ctx.globalAlpha=1;for(const p of g.sparks){ctx.globalAlpha=p.t/.45;rect(p.x,p.y,4,4,p.c);}ctx.globalAlpha=1;
 rect(g.paddle.x-g.paddle.w/2,g.paddle.y,g.paddle.w,15,'#79e6dd',7);rect(g.paddle.x-g.paddle.w/2+12,g.paddle.y+2,g.paddle.w-24,3,'#d5fffa',2);glow(g.ball.x,g.ball.y,34,C.ink);ctx.fillStyle=C.ink;ctx.beginPath();ctx.arc(g.ball.x,g.ball.y,8,0,Math.PI*2);ctx.fill();
 rect(0,0,900,65,'#0c1728');text('PRISM BREAKER',27,30,21,C.cyan);text(`STAGE ${g.level} / 3`,27,51,11,C.muted);text(String(g.score).padStart(6,'0'),450,37,29,C.ink,'center');text(`${'\u25cf '.repeat(Math.max(0,g.lives))}`,875,32,21,C.gold,'right');text('LIVES',875,51,10,C.muted,'right');if(g.ready&&g.scene==='play')text('SPACE / TAP TO LAUNCH',450,520,20,C.gold,'center');}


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
