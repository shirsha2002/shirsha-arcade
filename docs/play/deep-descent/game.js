
'use strict';
// Deep Descent: browser arcade edition, including grounded jumping.
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
class Model{
 constructor(){this.scene='menu';this.player={x:300,y:195,vy:0};this.platforms=[{x:200,y:220,w:200,id:0}];this.support=0;this.grounded=true;this.score=0;this.time=0;this.next=1;this.loss='';for(let i=1;i<6;i++)this.add();}
 add(){const last=this.platforms[this.platforms.length-1];this.platforms.push({x:clamp(last.x+(Math.random()-.5)*270,30,390),y:last.y+115,w:180,id:this.next++});}
 jump(){if(this.scene!=='play'||!this.grounded)return false;this.player.vy=-350;this.grounded=false;this.support=null;return true;}
 press(code){if(['Space','ArrowUp','KeyW'].includes(code))this.jump();}
 step(dt,keys=new Set()){if(this.scene!=='play')return;this.time+=dt;const p=this.player,speed=40+Math.min(28,this.score*.35),dx=Number(keys.has('ArrowRight')||keys.has('KeyD'))-Number(keys.has('ArrowLeft')||keys.has('KeyA'));p.x=clamp(p.x+dx*280*dt,22,578);for(const platform of this.platforms)platform.y-=speed*dt;
 const standing=this.platforms.find(b=>b.id===this.support);if(this.grounded&&standing&&p.x+16>standing.x&&p.x-16<standing.x+standing.w){p.y=standing.y-24;p.vy=0;}else{this.grounded=false;this.support=null;const oldBottom=p.y+24;p.vy=Math.min(700,p.vy+900*dt);p.y+=p.vy*dt;if(p.vy>=0){const land=this.platforms.filter(b=>oldBottom<=b.y+speed*dt+.1&&p.y+24>=b.y&&p.x+16>b.x&&p.x-16<b.x+b.w).sort((a,b)=>a.y-b.y)[0];if(land){p.y=land.y-24;p.vy=0;this.grounded=true;this.support=land.id;this.score=Math.max(this.score,land.id);if(this.score>=100)this.scene='win';}}}
 while(this.platforms[0].y<65){this.platforms.shift();this.add();}
 if(p.y-24<95||p.y+24>725){this.scene='lose';this.loss=p.y<300?'The ceiling caught you. Drop to a lower platform sooner.':'You fell too far. Move sideways while you are in the air.';}
 }
}
function draw(ctx,g,{text,rect,glow,C}){ctx.fillStyle='#091422';ctx.fillRect(0,0,600,760);for(let i=0;i<28;i++){const x=(i*107+17)%600,y=(i*167-g.time*20)%760;ctx.globalAlpha=.15+i%3*.1;rect(x,(y+760)%760,2,2,C.cyan);}ctx.globalAlpha=1;for(let x=20;x<600;x+=40){ctx.strokeStyle='#112b3d';ctx.beginPath();ctx.moveTo(x,90);ctx.lineTo(x,730);ctx.stroke();}
 ctx.save();ctx.beginPath();ctx.rect(18,95,564,630);ctx.clip();for(const p of g.platforms){const goal=p.id===100,col=goal?C.gold:C.cyan;rect(p.x,p.y,p.w,14,goal?'#a87e37':'#24566c',5);rect(p.x+5,p.y+1,p.w-10,3,col,2);text(String(p.id).padStart(2,'0'),p.x+p.w/2,p.y+34,12,goal?C.gold:'#59788f','center');}
 const p=g.player;glow(p.x,p.y,60,g.grounded?C.cyan:C.gold);ctx.fillStyle=g.grounded?C.cyan:C.gold;ctx.beginPath();ctx.ellipse(p.x,p.y,17,22,0,0,Math.PI*2);ctx.fill();rect(p.x-12,p.y-9,24,11,'#153b4e',5);rect(p.x-8,p.y-6,5,4,C.ink,2);rect(p.x+3,p.y-6,5,4,C.ink,2);ctx.strokeStyle=g.grounded?C.cyan:C.gold;ctx.lineWidth=4;for(const s of [-1,1]){ctx.beginPath();ctx.moveTo(p.x+s*13,p.y+4);ctx.lineTo(p.x+s*25,p.y+(g.grounded?12:-12));ctx.stroke();}ctx.restore();
 rect(0,0,600,88,'#0b1829');text('DEEP DESCENT',23,32,23,C.cyan);text('KEEP GOING DOWN. THE CEILING IS RISING.',23,57,11,C.muted);text(String(g.score).padStart(3,'0'),575,37,30,C.ink,'right');text('/ 100 LEVELS',575,59,11,C.muted,'right');rect(22,76,556,4,'#26364b',2);rect(22,76,556*Math.min(1,g.score/100),4,C.gold,2);
 ctx.fillStyle='#ff7d99';ctx.beginPath();for(let x=18;x<582;x+=22){ctx.moveTo(x,90);ctx.lineTo(x+11,105);ctx.lineTo(x+22,90);}ctx.fill();ctx.fillStyle='#1c3b50';ctx.fillRect(18,728,564,3);text(g.grounded?'SPACE / UP TO JUMP':'STEER TOWARD THE NEXT PLATFORM',300,752,12,g.grounded?C.cyan:C.gold,'center');}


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
