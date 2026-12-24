'use strict';
// Mode scène : le même écran pour le chef et pour chaque membre du groupe.
function stageHTML(s,p,foot){if(!s||!s.now)return`<div class="stWait"><b>JB ChordPilot</b><span>${esc(s&&s.msg||'En attente du chef')}</span></div>`;
 const now=parse(s.now),nx=s.next?parse(s.next):null,k=s.key;
 const from=Math.max(0,Math.min(s.pos-2,s.chords.length-7)),win=s.chords.slice(from,from+7);
 return`<div class="stTop"><b>${esc(s.song)}</b><span>${esc(s.section)}${s.reps>1?` ${s.rep+1}/${s.reps}`:''}</span><b>${keyName(k,p)}</b>${foot||''}</div>
<div class="stMain"><div class="stNow${s.hit?'':' wait'}"><b class="lab">${s.hit?'Maintenant':'À jouer'}</b><div class="d">${degHTML(now,p)}</div><b class="cn">${cname(now,k,p)}</b></div>
<div class="stNext"><b class="lab">Ensuite${s.nextSection?' : '+esc(s.nextSection):''}</b><div class="d">${nx?degHTML(nx,p):'Fin'}</div><b class="cn">${nx?cname(nx,k,p):''}</b></div></div>
<div class="stRow">${win.map((x,i)=>{const c=parse(x),j=from+i;return`<div class="${j<s.pos?'past':j==s.pos?'cur':j==s.pos+1?'nxt':''}"><b>${degShort(c,p)}</b><span>${cname(c,k,p)}</span></div>`}).join('')}</div>
<div class="stSign">JB ChordPilot, by JB Praise</div>`}
