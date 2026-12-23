// Turrets, third drawing: the original's volumes (cut drum, hood with its dark front), edges just taken off, and a barrel that is
// visibly held: black opening in the body, joint inside it, collar, tube. Origin on the ground, 1 = 162.9 game units, barrel +z.
import * as T from 'three';
import {kit,C,P,at,arc} from './arms.js';
import {loft} from './parts.js';
const LS='#7fa616',EDGE='#33461a',BL='#17171a',LA=.5;
// eight-sided ring, r = distance of the flat sides, corners cut by c
const oct=(r,y,c=.07)=>{const o=[],t=Math.tan(Math.PI/8);for(let i=0;i<8;i++){const a=-(i+.5)*Math.PI/4,R=r/Math.cos(Math.PI/8),v=[Math.cos(a)*R,Math.sin(a)*R],p=-(i-.5)*Math.PI/4,n=-(i+1.5)*Math.PI/4,k=c/(2*r*t);for(const b of[p,n]){const w=[Math.cos(b)*R,Math.sin(b)*R];o.push([v[0]+(w[0]-v[0])*k,y,v[1]+(w[1]-v[1])*k])}}return o};
const sq=(r,y,c)=>[[-r+c,r],[r-c,r],[r,r-c],[r,-r+c],[r-c,-r],[-r+c,-r],[-r,-r+c],[-r,r-c]].map(([x,z])=>[x,y,z]);
const add=(K,g,c,a=LA,ink=true)=>K.add(P(g,c,a,{ink,facet:true}));
const disc=(K,r,y,h,c,z=0,ink=true,n=20,a=.6)=>K.add(at(P(loft([[...Array(n)].map((_,i)=>{const q=-(i+.5)*2*Math.PI/n;return[r*Math.cos(q),0,r*Math.sin(q)]}),[...Array(n)].map((_,i)=>{const q=-(i+.5)*2*Math.PI/n;return[(r-.03)*Math.cos(q),h,(r-.03)*Math.sin(q)]})]),c,a,{ink,facet:true}),0,y,z));
const prof=(K,p,w,b,c,a=LA,ink=true,side)=>{const g=new T.ExtrudeGeometry(new T.Shape(p.map(q=>new T.Vector2(...q))),{depth:w-2*b,bevelEnabled:b>0,bevelThickness:b,bevelSize:b,bevelOffset:-b,bevelSegments:2});g.translate(0,0,-(w-2*b)/2);g.rotateY(-Math.PI/2);if(side){const e=g.clone(),q=g.groups,A=g.attributes.position.array,cut=k=>{const h=new T.BufferGeometry(),v=[];for(const w of q)if(w.materialIndex==k)v.push(...A.slice(w.start*3,(w.start+w.count)*3));h.setAttribute('position',new T.Float32BufferAttribute(v,3));h.computeVertexNormals();return h};add(K,g,c,a,ink);const s=cut(0);for(let i=0;i<s.attributes.position.count;i++)s.attributes.position.setX(i,s.attributes.position.getX(i)+Math.sign(s.attributes.position.getX(i))*.006);return add(K,s,side,a,false)}return add(K,g,c,a,ink)};
export const tBase=K=>{add(K,loft([sq(.86,0,.16),sq(.86,.14,.16),sq(.78,.22,.14)]),C.limeD);add(K,loft([sq(.76,.2,.12),sq(.76,1.58,.12)]),C.limeD)};
// drum of the cannon
export const bodyC=open=>K=>{const R=[[1.54,1.0],[1.74,1.22],[2.36,1.11],[2.41,1.08],[2.57,.92],[2.6,.88]];add(K,loft(R.slice(0,4).map(([y,r])=>oct(r,y))),LS);add(K,loft(R.slice(3).map(([y,r])=>oct(r,y))),C.lime);add(K,loft([oct(1.125,2.355),oct(1.105,2.40)]),EDGE,LA,false);
 // opening: black, up the front and over the edge
 prof(K,[[.9,1.6],[1.08,1.6],[1.24,1.74],[1.13,2.36],[1.10,2.42],[.99,2.52],[.8,2.52]],.9,0,BL,.95,false);
 if(open){disc(K,.72,2.58,.06,C.limeD);disc(K,.62,2.63,.015,BL,0,false,20,.95)}else{disc(K,.58,2.58,.09,C.limeD);K.box(.34,.06,.1,C.steel,0,2.7,-.2)}};
// hood
export const bodyH=open=>K=>{const F=[[1.30,1.54],[1.50,1.86],[1.50,2.35],[1.32,2.90],[.95,3.35],[.45,3.62],[.12,3.65]];
 prof(K,[...F,...(open?[[-.12,3.60],[-.30,2.86],[-1.23,2.80]]:[[-.45,3.55],[-1.23,3.05]]),[-1.20,1.95],[-.98,1.54]],2.2,.1,C.lime,LA,true,LS);
 const strip=(d,w,c,y0,ink)=>{const f=F.filter(q=>q[1]>1.8),o=f.map(([z,y])=>{const l=Math.hypot(z,y-2.3)||1;return[z+z/l*d,y+(y-2.3)/l*d]});o[0]=[1.50+d,y0];return prof(K,[...o,...f.map(([z,y])=>[z-.12,y-.12]).reverse()],w,0,c,LA,ink)};
 strip(.012,1.34,BL,1.80,false);strip(.045,1.14,C.limeD,1.88,false);
 if(open){const z=-.76;disc(K,.42,2.80,.08,C.limeD,z);disc(K,.33,2.87,.015,BL,z,false,20,.95)}else{const g=kit();disc(g,.36,0,.07,C.limeD,0);g.g.position.set(0,3.33,-.82);g.g.rotation.x=-.57;K.g.add(g.g)}
};
const tube=(K,R,c,y,{x=0,n=12,a=.5}={})=>K.zt(R,c,{n,x,y,a});
// joint in the opening: turns about the barrel's own pin, so it never leaves the body
const joint=(K,y,z,r,w)=>{const g=new T.CylinderGeometry(r,r,w,20);g.rotateZ(Math.PI/2);K.add(at(P(g,C.limeD,.5),0,y,z))};
const ballMount=(K,y,z,r)=>{tube(K,[[z-.35,r],[z,r],[z+.08,r-.06]],C.dark,y,{n:16});};
export const barrels={
 cannon:K=>{const y=1.93;joint(K,y,.92,.40,.66);tube(K,[[1.15,.36],[1.42,.36]],C.steelD,y);tube(K,[[1.40,.30],[1.55,.32],[2.0,.56]],C.steel,y);tube(K,[[1.96,.61],[2.12,.61]],C.steelD,y);K.bore(2.125,.46,0,y,12)},
 gatling:K=>{const y=2.13;ballMount(K,y,1.62,.52);tube(K,[[1.6,.44],[1.85,.44]],C.steelD,y);for(let i=0;i<5;i++){const q=(i+.5)*2*Math.PI/5,x=.24*Math.cos(q),v=y+.24*Math.sin(q);tube(K,[[1.8,.14],[3.25,.14]],C.steel,v,{x,n:8});K.bore(3.255,.085,x,v,8)}tube(K,[[2.75,.43],[2.95,.43]],C.steelD,y)},
 missile:K=>{const y=2.15;ballMount(K,y,1.60,.60);tube(K,[[1.58,.52],[1.90,.52]],C.white,y,{n:8,a:.62});tube(K,[[1.88,.50],[2.12,.62],[2.36,.62],[2.68,.42]],C.lime,y,{n:8});K.bore(2.685,.32,0,y,8)},
 flame:K=>{const y=2.2;ballMount(K,y,1.60,.58);tube(K,[[1.58,.50],[1.85,.68],[2.45,.68],[2.86,.50]],C.lime,y,{n:8});tube(K,[[2.84,.53],[3.0,.53],[3.3,.38]],C.limeD,y,{n:8});K.bore(3.305,.26,0,y,8);const q=kit();q.arrow(.632,2.15,0,.5);q.g.position.y=y;K.g.add(q.g)},
 ice:K=>{const y=2.25;ballMount(K,y,1.58,.60);tube(K,[[1.56,.62],[2.34,.46]],C.lime,y,{n:6});tube(K,[[2.32,.50],[2.44,.50],[2.68,.30]],C.limeD,y,{n:6});K.bore(2.685,.2,0,y,6);const q=kit();q.arrow(.525,1.93,0,.42);q.g.position.y=y;K.g.add(q.g)},
 laser:K=>{const y=2.2;ballMount(K,y,1.60,.50);tube(K,[[1.58,.30],[1.86,.30],[2.72,.76]],C.limeD,y);tube(K,[[2.68,.84],[2.94,.84]],C.lime,y);K.bore(2.945,.66,0,y,12);tube(K,[[2.6,.12],[3.02,.12]],C.pink,y,{n:8})},
 rockets:K=>{const y=2.27;ballMount(K,y,1.60,.56);K.box(1.16,1.22,1.5,C.lime,0,y,2.36,LA);K.box(1.24,1.30,.40,C.limeD,0,y,3.18,LA);for(const x of[-.27,.27])for(const e of[-.29,.29]){tube(K,[[3.3,.24],[3.50,.24]],C.steel,y+e,{x,n:10});K.bore(3.505,.17,x,y+e,10)}const q=kit();q.arrow(.58,2.25,0,.8);q.g.position.y=y;K.g.add(q.g)},
 death:K=>{const y=2.3;K.box(1.76,.66,.55,C.dark,0,y,1.62,LA);for(const e of[-1,1]){tube(K,[[1.85,.30],[2.1,.30]],C.steelD,y,{x:e*.6});tube(K,[[2.08,.22],[2.75,.22]],C.steel,y,{x:e*.6});tube(K,[[2.72,.30],[2.86,.30],[3.52,.03]],C.steelD,y,{x:e*.6})}}};
export const batteries=K=>{for(const e of[-1,1]){const Q=kit();Q.yt([[1.0,.3],[2.4,.3]],C.org,{n:12});Q.yt([[2.4,.31],[2.58,.31]],C.white,{n:12});Q.yt([[2.58,.31],[2.92,.31]],C.blue,{n:12});Q.yt([[2.92,.13],[3.06,.13]],C.steel);Q.g.position.set(e*1.32,0,-.3);K.g.add(Q.g);for(const y of[1.3,2.2])K.box(.34,.12,.3,C.dark,e*1.1,y,-.3)}};
const mk=(b,h,o)=>({base:tBase,body:h=='c'?bodyC(o):h=='d'?K=>{bodyH(o)(K);batteries(K)}:bodyH(o),barrel:barrels[b]});
export const TURRETS3={};[['cannon','c',87,88],['gatling','h',89,90],['missile','h',103,92],['flame','h',93,94],['ice','h',95,96],['laser','h',97,98],['rockets','h',99,100],['death','d',101,102]].forEach(([b,h,m,a])=>{TURRETS3[m]=mk(b,h,1);TURRETS3[a]=mk(b,h,0)});
