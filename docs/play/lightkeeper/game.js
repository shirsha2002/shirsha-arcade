'use strict';
// Lightkeeper browser edition. Original Python design and maps: Shirsha Mitra.
// No downloaded images, engines, network calls, or third-party runtime required.
(() => {
  const TILE=56,COLS=16,ROWS=11,RADIUS=18,SPEED=185,LIGHT=140;
  const center=([x,y])=>({x:(x+.5)*TILE,y:(y+.5)*TILE});
  const cell=p=>[Math.floor(p.x/TILE),Math.floor(p.y/TILE)];
  const key=(x,y)=>`${x},${y}`;
  const dist=(a,b)=>Math.hypot(a.x-b.x,a.y-b.y);
  const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
  const angleDiff=(a,b)=>Math.atan2(Math.sin(a-b),Math.cos(a-b));
  const walls=(extra)=>{
    const w=new Set(extra.map(p=>key(...p)));
    for(let y=0;y<ROWS;y++)for(let x=0;x<COLS;x++)if(!x||!y||x===COLS-1||y===ROWS-1)w.add(key(x,y));
    return w;
  };
  const stages=[
    {name:'Station Courtyard',color:'#14323e',accent:'#3a7c8c',par:45,speed:78,
      walls:walls([[5,2],[6,2],[7,2],[5,3],[10,3],[5,4],[10,4],[11,4],[12,4],[3,6],[4,6],[5,6],[10,6],[10,7],[7,8]]),
      cores:[[3,2],[12,8],[8,4]],pads:[[2,8],[8,7]],beacon:[13,2],sparks:[[8,1],[13,4],[5,8],[1,5]],
      routes:[[[2,3],[4,3],[4,5],[2,5]],[[11,6],[13,6],[13,8],[11,8]],[[7,5],[9,5],[9,7],[7,7]]]},
    {name:'City Gardens',color:'#173b32',accent:'#4c917a',par:40,speed:88,
      walls:walls([[4,2],[5,2],[6,2],[7,2],[8,2],[2,4],[3,4],[4,4],[10,4],[11,4],[12,4],[5,6],[6,6],[7,6],[8,6],[9,6],[8,8],[9,8],[10,8],[11,8]]),
      cores:[[2,2],[13,8],[8,4]],pads:[[2,8],[11,5]],beacon:[13,2],sparks:[[6,3],[1,6],[9,9],[14,5]],
      routes:[[[1,2],[3,2],[3,3],[1,3]],[[11,5],[13,5],[13,7],[11,7]],[[6,7],[7,7],[7,9],[6,9]],[[9,2],[13,2],[13,3],[9,3]]]},
    {name:'Relay Tower',color:'#2a2948',accent:'#7c75a4',par:35,speed:102,
      walls:walls([[4,2],[4,3],[4,5],[4,6],[4,7],[9,3],[9,4],[9,5],[9,7],[9,8],[6,3],[7,3],[11,7],[12,7]]),
      cores:[[2,2],[7,5],[13,8]],pads:[[2,8],[7,8]],beacon:[13,2],sparks:[[6,1],[1,7],[14,6],[11,4]],
      routes:[[[1,2],[3,2],[3,5],[1,5]],[[5,4],[8,4],[8,6],[5,6]],[[10,2],[13,2],[13,5],[10,5]],[[10,8],[13,8],[13,9],[10,9]]]}
  ];
  function pathTo(start,target,w){
    const q=[start],parent=new Map([[key(...start),null]]);let found=false;
    for(let i=0;i<q.length;i++){
      const [x,y]=q[i];if(x===target[0]&&y===target[1]){found=true;break;}
      for(const n of [[x+1,y],[x-1,y],[x,y+1],[x,y-1]]){
        const k=key(...n);if(n[0]<0||n[0]>=COLS||n[1]<0||n[1]>=ROWS||w.has(k)||parent.has(k))continue;
        parent.set(k,[x,y]);q.push(n);
      }
    }
    if(!found)return null;
    const result=[];let p=target;
    while(parent.get(key(...p))!==null){result.push(p);p=parent.get(key(...p));}
    return result.reverse();
  }
  class Game{
    constructor(){this.bank=0;this.load(0);}
    load(level){
      this.level=level;this.stage=stages[level];this.player=center([2,8]);this.facing=-Math.PI/2;
      this.hp=3;this.battery=100;this.time=90;this.elapsed=0;this.damage=1.3;this.damageTaken=0;
      this.light=false;this.charging=false;this.collected=new Set();this.sparks=new Set([0,1,2,3]);
      this.points=0;this.clear=false;this.lost=false;this.won=false;this.lastReward=0;this.stars=0;
      this.drones=this.stage.routes.map((r,i)=>{const route=r.map(center);return {x:route[0].x,y:route[0].y,route,target:1,heading:Math.atan2(route[1].y-route[0].y,route[1].x-route[0].x),speed:this.stage.speed+5*i,state:'patrol',suspicion:0,timer:0,lost:0,frozen:false,path:[],home:0};});
      this.toast='Recover three gold cores. Hold SPACE near a drone to freeze it.';this.toastTime=5;
      this.events=[];
    }
    get score(){return this.clear?this.bank:this.bank+this.points;}
    message(s){this.toast=s;this.toastTime=4;}
    blocked(x,y,r=RADIUS){
      for(let row=Math.floor((y-r)/TILE);row<=Math.floor((y+r)/TILE);row++)for(let col=Math.floor((x-r)/TILE);col<=Math.floor((x+r)/TILE);col++){
        if(col<0||row<0||col>=COLS||row>=ROWS||this.stage.walls.has(key(col,row))){
          const nx=clamp(x,col*TILE,(col+1)*TILE),ny=clamp(y,row*TILE,(row+1)*TILE);
          if((x-nx)**2+(y-ny)**2<r*r)return true;
        }
      }
      return false;
    }
    wallAt(p){return this.stage.walls.has(key(...cell(p)));}
    lineClear(a,b){
      const steps=Math.ceil(dist(a,b)/4);
      for(let i=1;i<steps;i++){const t=i/steps;if(this.wallAt({x:a.x+(b.x-a.x)*t,y:a.y+(b.y-a.y)*t}))return false;}
      return true;
    }
    ray(d,angle,limit=150){
      for(let length=4;length<=limit;length+=4)if(this.wallAt({x:d.x+Math.cos(angle)*length,y:d.y+Math.sin(angle)*length}))return length-4;
      return limit;
    }
    canSee(d){return !d.frozen&&dist(d,this.player)<=150&&Math.abs(angleDiff(Math.atan2(this.player.y-d.y,this.player.x-d.x),d.heading))<=Math.PI/6&&this.lineClear(d,this.player);}
    movePoint(p,target,speed,dt,collision=false){
      const length=dist(p,target),amount=Math.min(length,speed*dt);if(length<.001)return true;
      const dx=(target.x-p.x)/length*amount,dy=(target.y-p.y)/length*amount;
      if(!collision||!this.blocked(p.x+dx,p.y,16))p.x+=dx;
      if(!collision||!this.blocked(p.x,p.y+dy,16))p.y+=dy;
      const wanted=Math.atan2(dy,dx);p.heading+=clamp(angleDiff(wanted,p.heading),-7*dt,7*dt);
      return dist(p,target)<.5;
    }
    home(d){
      const start=cell(d);let best=null;
      d.route.forEach((point,i)=>{const p=pathTo(start,cell(point),this.stage.walls);if(p&&(!best||p.length<best.path.length))best={path:p,home:i};});
      d.state='return';d.suspicion=0;d.lost=0;
      d.home=best?best.home:d.target;d.path=best?[center(start),...best.path.map(center)]:[d.route[d.target]];
    }
    droneStep(d,dt){
      d.frozen=this.light&&dist(d,this.player)<=LIGHT;
      if(d.frozen){d.suspicion=0;if(d.state==='alert'||d.state==='chase'){d.lost+=dt;if(d.lost>=.9)this.home(d);}return;}
      if(d.state==='alert'){
        const bearing=Math.atan2(this.player.y-d.y,this.player.x-d.x);d.heading+=clamp(angleDiff(bearing,d.heading),-14*dt,14*dt);
        d.timer-=dt;if(d.timer<=0){d.state='chase';d.timer=3.2;d.lost=0;}return;
      }
      if(d.state==='chase'){
        this.movePoint(d,this.player,d.speed*1.45,dt,true);d.timer-=dt;
        d.lost=dist(d,this.player)<270&&this.lineClear(d,this.player)?0:d.lost+dt;
        if(d.timer<=0||d.lost>=.9)this.home(d);return;
      }
      if(d.state==='return'){
        if(!d.path.length){d.state='patrol';d.target=(d.home+1)%d.route.length;}
        else if(this.movePoint(d,d.path[0],d.speed*1.2,dt,true))d.path.shift();
      }else if(this.movePoint(d,d.route[d.target],d.speed,dt))d.target=(d.target+1)%d.route.length;
      if(this.canSee(d)){
        d.suspicion+=dt;if(d.suspicion>=.3){d.state='alert';d.timer=.55;d.lost=0;this.message('Spotted! Break line of sight or hold SPACE to freeze the drone.');}
      }else d.suspicion=Math.max(0,d.suspicion-dt*.5);
    }
    hurt(d){
      if(this.damage>0||this.clear||this.lost)return false;
      this.hp--;this.damageTaken++;this.damage=1.35;this.events.push('hit');this.message('Hull hit! You have a brief shield. Find a safe route.');
      if(this.hp<=0){this.lost=true;this.light=false;}
      return true;
    }
    interact(){
      if(this.clear||this.lost)return false;
      if(dist(this.player,center(this.stage.beacon))>53){this.message('The beacon is the tower at the upper right. Press E beside it.');return false;}
      if(this.collected.size<3){this.message(`Beacon locked. Recover ${3-this.collected.size} more gold core${this.collected.size===2?'':'s'}.`);return false;}
      this.clear=true;this.light=false;this.stars=1+(this.damageTaken===0?1:0)+(this.time>=this.stage.par?1:0);
      this.lastReward=this.points+Math.floor(this.time)*10+this.hp*100;this.bank+=this.lastReward;this.won=this.level===2;this.events.push('clear');return true;
    }
    retry(){if(this.clear)this.bank-=this.lastReward;this.load(this.level);}
    step(dt,move={x:0,y:0},light=false,use=false){
      if(this.clear||this.lost)return;
      this.elapsed+=dt;this.time=Math.max(0,this.time-dt);this.damage=Math.max(0,this.damage-dt);this.toastTime=Math.max(0,this.toastTime-dt);
      if(this.time<=0){this.lost=true;this.light=false;return;}
      const length=Math.hypot(move.x,move.y),n=Math.max(1,length);
      const dx=move.x/n*SPEED*dt,dy=move.y/n*SPEED*dt;
      if(length)this.facing=Math.atan2(move.y,move.x);
      if(!this.blocked(this.player.x+dx,this.player.y))this.player.x+=dx;
      if(!this.blocked(this.player.x,this.player.y+dy))this.player.y+=dy;
      this.charging=this.stage.pads.some(p=>dist(this.player,center(p))<28);
      if(this.charging)this.battery=Math.min(100,this.battery+55*dt);
      this.light=light&&this.battery>0;
      if(this.light){this.battery=Math.max(0,this.battery-25*dt);if(this.battery<1e-7){this.light=false;this.battery=0;}}
      for(const d of this.drones){this.droneStep(d,dt);if(!d.frozen&&dist(d,this.player)<33&&this.hurt(d))this.home(d);}
      this.stage.cores.forEach((p,i)=>{if(!this.collected.has(i)&&dist(this.player,center(p))<29){this.collected.add(i);this.points+=100;this.events.push('core');this.message(this.collected.size===3?'All cores recovered. Return to the upper-right beacon and press E.':`Core recovered: ${this.collected.size} / 3.`);}});
      for(const i of [...this.sparks])if(dist(this.player,center(this.stage.sparks[i]))<27){this.sparks.delete(i);this.battery=Math.min(100,this.battery+20);this.points+=25;this.events.push('spark');}
      if(use&&!this.lost)this.interact();
    }
  }

  // A small test surface; pure model can also be required directly from Node.
  const testApi={Game,stages,center,pathTo,TILE,SPEED,LIGHT};
  if(typeof module!=='undefined'&&module.exports)module.exports=testApi;
  if(typeof document==='undefined')return;
  window.__gameTest=testApi;
  const $=id=>document.getElementById(id),canvas=$('game'),ctx=canvas.getContext('2d');
  const g=new Game();let scene='menu',back='menu',showHints=true,accumulator=0,previous=0,phase=0,pendingUse=false;
  const held=new Set();let unlocked=1,best=0;
  try{unlocked=clamp(Number(localStorage.getItem('shirsha-lightkeeper-unlocked'))||1,1,3);best=Math.max(0,Number(localStorage.getItem('shirsha-lightkeeper-best'))||0);}catch{}
  function save(){try{localStorage.setItem('shirsha-lightkeeper-unlocked',String(unlocked));localStorage.setItem('shirsha-lightkeeper-best',String(best));}catch{}}
  const guide='<div class="guide"><div><strong>1 / Recover</strong><br>Touch all three gold diamonds.</div><div><strong>2 / Freeze</strong><br>Hold Space near red drones. Cyan drones are safe.</div><div><strong>3 / Recharge</strong><br>Stand on blue pads. Cyan sparks add 20% battery.</div><div><strong>4 / Restore</strong><br>At the upper-right tower, press E.</div></div>';
  function overlay(kicker,title,copy,primary,secondary,extra=''){
    $('overlay-kicker').textContent=kicker;$('overlay-title').innerHTML=title;$('overlay-copy').textContent=copy;
    $('primary').textContent=primary;$('secondary').textContent=secondary;$('overlay-extra').innerHTML=extra;
  }
  function changeScene(next){
    scene=next;held.clear();pendingUse=false;accumulator=0;$('overlay').hidden=next==='play';$('pause').textContent=next==='pause'?'Resume':'Pause';
    canvas.parentElement.classList.toggle('overlay-open',next!=='play');
    if(next==='menu'){
      overlay('AN ADVENTURE BY SHIRSHA MITRA','Bring the city<br>back to light.','Recover three gold cores, avoid the red patrols, and restore each beacon. Your battery is small. Your light is powerful.','Begin adventure','Field guide',`<div class="stage-select">${stages.map((s,i)=>`<button class="quiet" data-stage="${i}" ${i>=unlocked?'disabled':''}>${i+1}. ${s.name}${i>=unlocked?' · locked':''}</button>`).join('')}</div>`);
      for(const b of document.querySelectorAll('[data-stage]'))b.addEventListener('click',()=>start(Number(b.dataset.stage)));
    }else if(next==='pause')overlay('MISSION ON HOLD','A moment<br>to plan.','Your time and battery are safe while paused. Read the field guide whenever you need it.','Resume mission','Main menu');
    else if(next==='help')overlay('FIELD GUIDE','Your light<br>buys time.','You have 90 seconds and 3 hull points per chapter. Four seconds of light uses a full battery. Red vision cones warn where drones can see you; walls hide you. A spotted drone briefly chases you.','Back to game','Main menu',guide);
    else if(next==='clear')overlay(`CHAPTER ${g.level+1} / RESTORED`,`${'★'.repeat(g.stars)}${'☆'.repeat(3-g.stars)}<br>Another light returns.`,`Score ${g.score.toLocaleString()} · ${Math.ceil(g.time)} seconds left · ${g.hp} hull. Stars: restore the beacon, take no damage, and beat the par time.`,'Next chapter','Main menu');
    else if(next==='win')overlay('ALL THREE BEACONS RESTORED','The city<br>shines again.',`Final score ${g.score.toLocaleString()}. You brought light back to every district. Best browser score: ${best.toLocaleString()}.`,'New adventure','Main menu');
    else if(next==='lose')overlay('MISSION INTERRUPTED',g.hp<=0?'Your hull<br>needs a reset.':'The night<br>ran out of time.','Try a different route, recharge before a risky crossing, and freeze patrols only when you need to.','Retry chapter','Main menu');
    if(next==='play')canvas.focus({preventScroll:true});
  }
  function start(level=0){g.bank=0;g.load(level);changeScene('play');}
  function pause(){if(scene==='play')changeScene('pause');else if(scene==='pause')changeScene('play');}
  function help(){if(scene==='help'){changeScene(back==='play'?'pause':back);return;}back=scene;changeScene('help');}
  $('primary').addEventListener('click',()=>{
    if(scene==='menu'||scene==='win')start();else if(scene==='clear'){g.load(g.level+1);changeScene('play');}
    else if(scene==='lose'){g.retry();changeScene('play');}else if(scene==='pause')changeScene('play');else if(scene==='help')changeScene(back==='play'?'pause':back);
  });
  $('secondary').addEventListener('click',()=>scene==='menu'?help():changeScene('menu'));
  $('help').addEventListener('click',help);$('pause').addEventListener('click',pause);
  $('activate').addEventListener('click',()=>{if(scene==='play')pendingUse=true;});
  $('hints').addEventListener('click',()=>{showHints=!showHints;$('hints').textContent=`Hints ${showHints?'on':'off'}`;$('hints').setAttribute('aria-pressed',String(showHints));});
  document.addEventListener('keydown',e=>{
    if(e.target.matches('button,a,input,textarea')&&['Enter',' '].includes(e.key))return;
    const k=e.key.toLowerCase();if(['arrowup','arrowdown','arrowleft','arrowright',' ','enter','escape'].includes(k))e.preventDefault();
    if(e.repeat){held.add(k);return;}
    if(k==='p'||k==='escape'){if(scene==='help')help();else if(scene==='play'||scene==='pause')pause();else if(k==='escape')changeScene('menu');}
    else if(k==='h')help();else if(k==='r'&&scene!=='menu'){g.retry();changeScene('play');}
    else if(k==='e'&&scene==='play')pendingUse=true;
    else if(k==='enter'&&scene!=='play')$('primary').click();
    held.add(k);
  });
  document.addEventListener('keyup',e=>held.delete(e.key.toLowerCase()));
  for(const button of document.querySelectorAll('[data-hold]')){
    button.addEventListener('pointerdown',e=>{e.preventDefault();button.setPointerCapture(e.pointerId);held.add(button.dataset.hold);button.classList.add('held');});
    for(const name of ['pointerup','pointercancel','lostpointercapture'])button.addEventListener(name,()=>{held.delete(button.dataset.hold);button.classList.remove('held');});
  }
  function loseFocus(){held.clear();document.querySelectorAll('.held').forEach(e=>e.classList.remove('held'));if(scene==='play')changeScene('pause');}
  window.addEventListener('blur',loseFocus);document.addEventListener('visibilitychange',()=>{if(document.hidden)loseFocus();});
  function rr(x,y,w,h,r=8){ctx.beginPath();ctx.roundRect(x,y,w,h,r);}
  function line(x1,y1,x2,y2,color,width=1){ctx.strokeStyle=color;ctx.lineWidth=width;ctx.beginPath();ctx.moveTo(x1,y1);ctx.lineTo(x2,y2);ctx.stroke();}
  function label(text,x,y,color,size=12){ctx.fillStyle=color;ctx.font=`600 ${size}px system-ui`;ctx.textAlign='center';ctx.fillText(text,x,y);}
  function glow(x,y,r,color){const gradient=ctx.createRadialGradient(x,y,2,x,y,r);gradient.addColorStop(0,color);gradient.addColorStop(1,'transparent');ctx.fillStyle=gradient;ctx.fillRect(x-r,y-r,r*2,r*2);}
  function draw(){
    const s=g.stage;ctx.fillStyle='#08131d';ctx.fillRect(0,0,896,616);
    for(let y=0;y<ROWS;y++)for(let x=0;x<COLS;x++){
      const wall=s.walls.has(key(x,y)),xx=x*TILE,yy=y*TILE;
      if(wall){ctx.fillStyle='#0c1b27';ctx.fillRect(xx+1,yy+1,54,54);ctx.strokeStyle='#284454';ctx.lineWidth=1;rr(xx+5,yy+5,46,46,5);ctx.stroke();ctx.fillStyle=s.accent+'50';ctx.fillRect(xx+9,yy+6,38,3);ctx.fillStyle='#030a1155';ctx.fillRect(xx+4,yy+45,48,8);}
      else{ctx.fillStyle=(x+y)%2?s.color:'#102630';ctx.globalAlpha=.37;ctx.fillRect(xx,yy,56,56);ctx.globalAlpha=1;ctx.strokeStyle='#21435425';ctx.strokeRect(xx+.5,yy+.5,55,55);}
    }
    for(const p of s.pads){const {x,y}=center(p);glow(x,y,42,'#47d4e323');ctx.fillStyle='#153947';rr(x-21,y-21,42,42,8);ctx.fill();ctx.strokeStyle='#64dcd080';ctx.stroke();ctx.beginPath();ctx.strokeStyle='#70e7dc';ctx.lineWidth=2;ctx.moveTo(x+2,y-13);ctx.lineTo(x-7,y+1);ctx.lineTo(x+2,y+1);ctx.lineTo(x-2,y+13);ctx.lineTo(x+8,y-3);ctx.lineTo(x,y-3);ctx.stroke();label('CHARGE',x,y+35,'#5f9baf',8);}
    for(const i of g.sparks){const {x,y}=center(s.sparks[i]);glow(x,y,23,'#60ecea22');ctx.save();ctx.translate(x,y);ctx.rotate(Math.PI/4);ctx.fillStyle='#90f4ea';ctx.fillRect(-3,-3,6,6);ctx.restore();}
    const beacon=center(s.beacon),open=g.collected.size===3;
    glow(beacon.x,beacon.y,65,open?'#ffd17b36':'#75dadd15');ctx.fillStyle='#203845';rr(beacon.x-19,beacon.y-12,38,32,7);ctx.fill();ctx.strokeStyle=open?'#ffd17b':'#4b8495';ctx.stroke();line(beacon.x,beacon.y-29,beacon.x,beacon.y+2,open?'#ffd17b':'#5692a6',5);ctx.fillStyle=open?'#ffd17b':'#4b8495';ctx.beginPath();ctx.arc(beacon.x,beacon.y-27,8,0,Math.PI*2);ctx.fill();label(open?'E · RESTORE':'BEACON',beacon.x,beacon.y+35,open?'#ffd17b':'#6ca0b1',10);
    s.cores.forEach((p,i)=>{if(g.collected.has(i))return;const {x,y}=center(p);const bob=Math.sin(phase*2.6+i)*3;glow(x,y,33,'#ffd17b2e');ctx.save();ctx.translate(x,y+bob);ctx.rotate(Math.PI/4);ctx.fillStyle='#ffce83';ctx.fillRect(-8,-8,16,16);ctx.strokeStyle='#fff0c8';ctx.strokeRect(-5,-5,10,10);ctx.restore();});
    for(const d of g.drones){
      if(showHints&&!d.frozen){ctx.beginPath();ctx.moveTo(d.x,d.y);for(let i=0;i<=20;i++){const a=d.heading-Math.PI/6+i*Math.PI/60,r=g.ray(d,a);ctx.lineTo(d.x+Math.cos(a)*r,d.y+Math.sin(a)*r);}ctx.closePath();ctx.fillStyle=d.state==='chase'?'#ff785c23':'#ff6a7920';ctx.fill();}
      if(showHints&&d.state==='patrol'){ctx.strokeStyle='#ff6f8420';ctx.lineWidth=1;ctx.setLineDash([3,5]);ctx.beginPath();d.route.forEach((p,i)=>i?ctx.lineTo(p.x,p.y):ctx.moveTo(p.x,p.y));ctx.closePath();ctx.stroke();ctx.setLineDash([]);}
      const color=d.frozen?'#70e7dc':d.state==='chase'||d.state==='alert'?'#ffad6f':'#ff6f84';glow(d.x,d.y,27,color+'20');ctx.strokeStyle=color;ctx.lineWidth=1.5;ctx.beginPath();ctx.arc(d.x,d.y,16,0,Math.PI*2);ctx.stroke();ctx.fillStyle='#101b2b';ctx.beginPath();ctx.arc(d.x,d.y,12,0,Math.PI*2);ctx.fill();ctx.save();ctx.translate(d.x,d.y);ctx.rotate(d.heading);ctx.fillStyle=color;ctx.beginPath();ctx.moveTo(9,0);ctx.lineTo(-2,6);ctx.lineTo(-6,0);ctx.lineTo(-2,-6);ctx.closePath();ctx.fill();ctx.restore();if(d.state==='alert')label('!',d.x,d.y-23,color,19);if(d.frozen){ctx.strokeStyle='#70e7dc55';ctx.beginPath();ctx.arc(d.x,d.y,23,0,Math.PI*2);ctx.stroke();}
    }
    const p=g.player;
    if(g.light){glow(p.x,p.y,LIGHT+8,'#ffd17b19');ctx.strokeStyle='#ffce8370';ctx.lineWidth=1.5;ctx.setLineDash([9,5]);ctx.beginPath();ctx.arc(p.x,p.y,LIGHT,0,Math.PI*2);ctx.stroke();ctx.setLineDash([]);}
    glow(p.x,p.y,39,'#70e7dc22');ctx.save();ctx.translate(p.x,p.y);ctx.rotate(g.facing+Math.PI/2);if(g.damage>0&&Math.floor(phase*12)%2)ctx.globalAlpha=.5;
    ctx.fillStyle='#152c3c';rr(-17,-20,34,40,10);ctx.fill();ctx.strokeStyle='#81ede2';ctx.lineWidth=1.5;ctx.stroke();ctx.fillStyle='#8fd6d6';rr(-12,-16,24,19,6);ctx.fill();ctx.fillStyle='#123040';rr(-9,-11,18,7,3);ctx.fill();ctx.fillStyle='#ffd17b';ctx.fillRect(-5,-9,10,3);ctx.fillStyle='#427482';rr(-19,5,5,13,2);ctx.fill();rr(14,5,5,13,2);ctx.fill();ctx.fillStyle='#d3eee9';ctx.fillRect(-9,13,5,7);ctx.fillRect(4,13,5,7);ctx.restore();
    if(showHints&&scene==='play'){
      const objectives=s.cores.filter((_,i)=>!g.collected.has(i)).map(center);if(!objectives.length)objectives.push(beacon);objectives.sort((a,b)=>dist(a,p)-dist(b,p));const target=objectives[0],a=Math.atan2(target.y-p.y,target.x-p.x);ctx.save();ctx.translate(p.x+Math.cos(a)*37,p.y+Math.sin(a)*37);ctx.rotate(a);ctx.fillStyle='#ffd17b';ctx.beginPath();ctx.moveTo(6,0);ctx.lineTo(-4,-4);ctx.lineTo(-4,4);ctx.closePath();ctx.fill();ctx.restore();
    }
  }
  let lastMessage='';
  function ui(){
    $('chapter').textContent=`0${g.level+1} / ${g.stage.name}`;$('cores').textContent=`${g.collected.size} / 3`;$('hull').textContent='● '.repeat(g.hp)+'○ '.repeat(3-g.hp);
    $('battery').value=g.battery;$('battery-text').textContent=`${Math.ceil(g.battery)}%`;$('time').textContent=`${Math.ceil(g.time)}s`;$('score').textContent=g.score.toLocaleString();
    const message=g.toastTime>0?g.toast:g.collected.size===3?'All cores found. Go to the upper-right beacon and press E.':g.charging?'Charging. Blue pads refill your light battery.':'Gold cores → blue charging pads → upper-right beacon.';
    if(message!==lastMessage){$('message').textContent=message;lastMessage=message;}
  }
  function frame(now){
    const dt=Math.min(.08,(now-(previous||now))/1000);previous=now;phase+=dt;
    if(scene==='play'){
      accumulator+=dt;const move={x:Number(held.has('d')||held.has('arrowright')||held.has('right'))-Number(held.has('a')||held.has('arrowleft')||held.has('left')),y:Number(held.has('s')||held.has('arrowdown')||held.has('down'))-Number(held.has('w')||held.has('arrowup')||held.has('up'))};
      while(accumulator>=1/120&&scene==='play'){
        g.step(1/120,move,held.has(' ')||held.has('light'),pendingUse);pendingUse=false;accumulator-=1/120;
        if(g.clear){unlocked=Math.max(unlocked,Math.min(3,g.level+2));best=Math.max(best,g.score);save();changeScene(g.won?'win':'clear');}
        else if(g.lost)changeScene('lose');
      }
    }
    draw();ui();requestAnimationFrame(frame);
  }
  window.__gameTest.live={game:g,get scene(){return scene;},start,changeScene,held};
  changeScene('menu');requestAnimationFrame(frame);
})();
