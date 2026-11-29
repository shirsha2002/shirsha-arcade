"use strict";
fetch('games.json').then(r=>{if(!r.ok)throw Error('Could not load the collection');return r.json()}).then(games=>{
 const browser=document.querySelector('#browser-games'),desktop=document.querySelector('#desktop-games');
 for(const g of games){
  const code=`https://github.com/shirsha2002/shirsha-arcade/tree/main/native/${g.slug}`;
  if(g.browser){const article=document.createElement('article');article.className='game-card';article.innerHTML=`<a href="play/${g.slug}/" aria-label="Play ${g.title}"><div class="game-image"><img src="assets/screenshots/${g.slug}-browser.png" alt="${g.title} browser gameplay" loading="lazy"><span class="tag">${g.tag}</span></div></a><div class="game-line"><h3>${g.title}</h3><span class="genre">${g.genre}</span></div><p>${g.description}</p><div class="actions"><a class="button primary" href="play/${g.slug}/">Play now ↗</a><a class="text-link" href="${code}">Source code →</a></div>`;browser.append(article)}
  else{const article=document.createElement('article');article.className='desktop-row';article.innerHTML=`<img src="assets/screenshots/${g.slug}.png" alt="${g.title} desktop gameplay" loading="lazy"><div><h3>${g.title}</h3><p>${g.description}</p></div><a href="${code}">Desktop · View code ↗</a>`;desktop.append(article)}
 }
}).catch(()=>{document.querySelector('#browser-games').innerHTML='<p>The collection could not load. <a href="https://github.com/shirsha2002/shirsha-arcade">Browse all games on GitHub →</a></p>'});
