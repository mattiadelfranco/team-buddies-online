import * as T from 'three';
import {WEAPONS,weapon,chute,turret,tower,flag,pieces} from './arms.js';
const out={note:'units: buddy-local of parts.js, y up; weapons: muzzle +z, grip at the origin. light: parts.js rule. ink true = black outline from the back faces pushed out. upgraded weapons = same mesh + second, white outline (see UPGRADED in arms.js)',models:{}};
const f=(a,k)=>Array.from(a,v=>+v.toFixed(k));
const grab=(n,g)=>{g.updateMatrixWorld(true);const parts=[];g.traverse(m=>{if(!m.isMesh||!m.material.uniforms?.a)return;const q=(m.geometry.index?m.geometry.toNonIndexed():m.geometry.clone()).applyMatrix4(m.matrixWorld);parts.push({color:'#'+m.material.uniforms.c.value.getHexString(),a:m.material.uniforms.a.value,ink:m.parent.children.length>1&&m.parent.children[1].material.side===T.BackSide,pos:f(q.attributes.position.array,3),normal:f(q.attributes.normal.array,3)})});out.models[n]=parts};
T.ColorManagement.enabled=false;
for(const n in WEAPONS)grab('weapon/'+n,weapon(n));grab('parachute',chute());
for(const[k,o]of[['cannon',1],['cannon',0],['gatling',1],['gatling',0],['homing',0],['flame',1]])grab(`turret/${k}-${o?'manned':'auto'}`,turret(k,o));
for(const t of['red','blue']){grab('tower/'+t,tower(t));grab('flag/'+t,flag(t));const p=pieces(t);for(const k in p)grab(`piece/${t}-${k}`,p[k])}
let s='';for(const n in out.models){const t=out.models[n].reduce((a,p)=>a+p.pos.length/9,0);s+=n+' '+t+'; '}console.log(s);window.OUT=JSON.stringify(out);document.body.append(document.createElement('canvas'));window.done=1;
