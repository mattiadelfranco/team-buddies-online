// Turrets, third drawing: the original's volumes with the edges just taken off, three tones so that they read from above, and a
// barrel that goes on inside the body through a dark opening. Origin on the ground, 1 = 162.9 game units, barrel at rest +z.
import * as T from 'three';
import {ConvexGeometry} from '/node_modules/three/examples/jsm/geometries/ConvexGeometry.js';
import {kit,C,P,at} from './arms.js';
import {loft,INK} from './parts.js';
const BL='#17171a',LA=.52,LM='#8ab21a',LS='#7a9f16',EDGE='#33461a';
const add=(K,g,c,a=LA,ink=true)=>K.add(P(g,c,a,{ink,facet:true}));
// eight equal sides, r = middle of a side; corners cut by c
const oct=(r,y,c=.07)=>{const o=[],R=r/Math.cos(Math.PI/8),t=2*R*Math.sin(Math.PI/8);for(let i=0;i<8;i++){const p=k=>[Math.cos(-(k+.5)*Math.PI/4)*R,Math.sin(-(k+.5)*Math.PI/4)*R],v=p(i);for(const n of[p(i-1),p(i+1)])o.push([v[0]+(n[0]-v[0])*c/t,y,v[1]+(n[1]-v[1])*c/t])}return o};
// convex solid through the given corners, every edge taken off by c; steep faces get the darker tone
const solid=(K,pts,c,top,side,cut=.4)=>{const m=[0,1,2].map(k=>pts.reduce((a,p)=>a+p[k],0)/pts.length),v=[];for(const p of pts){const q=p.map((x,k)=>x-Math.sign(x-m[k])*c);for(let k=0;k<3;k++)for(const e of[-c,c]){const w=[...q];w[k]+=e;v.push(new T.Vector3(...w))}}
 const g=new ConvexGeometry(v);add(K,g,top);if(side){const A=g.attributes.position.array,o=[],a=new T.Vector3,b=new T.Vector3,d=new T.Vector3;for(let i=0;i<A.length;i+=9){a.fromArray(A,i);b.fromArray(A,i+3);d.fromArray(A,i+6);const n=b.clone().sub(a).cross(d.clone().sub(a)).normalize();if(Math.abs(n.y)<cut)for(const p of[a,b,d])o.push(p.x+n.x*.004,p.y+n.y*.004,p.z+n.z*.004)}
  const s=new T.BufferGeometry();s.setAttribute('position',new T.Float32BufferAttribute(o,3));s.computeVertexNormals();add(K,s,side,LA,false)}};
const strip=(K,p,w,c)=>{const g=new T.ExtrudeGeometry(new T.Shape(p.map(q=>new T.Vector2(...q))),{depth:w,bevelEnabled:false});g.translate(0,0,-w/2);g.rotateY(-Math.PI/2);add(K,g,c,LA,false)};
const disc=(K,r,y,h,c,z=0,ink=false,n=28)=>{const R=(q,t)=>[...Array(n)].map((_,i)=>{const a=-(i+.5)*2*Math.PI/n;return[q*Math.cos(a),t,q*Math.sin(a)]});K.add(at(P(loft([R(r,0),R(r-Math.min(.03,h),h)]),c,.6,{ink,facet:true}),0,y,z))};
export const tBase=K=>{const b=(r,y0,y1)=>solid(K,[-r,r].flatMap(x=>[-r,r].flatMap(z=>[[x,y0,z],[x,y1,z]])),.05,C.limeD);b(.86,0,.2);b(.79,.1,1.6)};
// two bands and a flat roof, as in the original; the round black opening follows the two front faces
const FZ=y=>y<2.09?1.22-(y-1.58)*.18:1.128-(y-2.09)*.42;
const mouth=(K,r,yc,off,c)=>{const pt=[],put=(x,y)=>pt.push([x,y,FZ(y)+off]);const half=(y0,y1)=>{const n=24,o=[];for(let i=0;i<=n;i++){const y=y0+(y1-y0)*i/n;o.push([Math.sqrt(Math.max(0,r*r-(y-yc)**2)),y])}for(let i=0;i<n;i++){const[a,b]=[o[i],o[i+1]];put(-a[0],a[1]);put(a[0],a[1]);put(b[0],b[1]);put(-a[0],a[1]);put(b[0],b[1]);put(-b[0],b[1])}};half(yc-r,2.09);half(2.09,yc+r);
 const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(pt.flat(),3));g.computeVertexNormals();K.add(P(g,c,.9,{ink:false}))};
export const bodyC=open=>K=>{const t=(a,c)=>add(K,loft(a.map(([y,r])=>oct(r,y,.05))),c);t([[1.54,1.18],[1.58,1.22],[2.09,1.128]],LS);t([[2.09,1.128],[2.56,.93],[2.60,.88]],LM);
 mouth(K,.47,2.06,.012,C.limeD);mouth(K,.42,2.06,.02,BL);
 if(open){disc(K,.76,2.592,.03,C.limeD);disc(K,.71,2.624,.01,BL)}else disc(K,.60,2.592,.07,C.lime,0,true)};
const L=[[1.10,-.45],[.47,-1.20],[-.47,-1.20],[-1.10,-.45]],F=[[-.84,1.53],[.84,1.53]];
export const bodyH=open=>K=>{
 if(open){solid(K,[...L,...F].flatMap(([x,z])=>[[x,1.54,z],[x,z>1?2.6:3.03,z]]).concat([[.94,3.03,.66],[-.94,3.03,.66]]),.06,C.lime,LS);
  solid(K,[-.86,.86].flatMap(x=>[[x,2.4,.62],[x,2.4,1.53],[x,2.62,1.53],[x,3.2,1.27],[x,3.63,.64+.02],[x,3.63,.62]]),.06,C.lime,LS);
  disc(K,.84,3.02,.05,C.limeD,-.27);disc(K,.75,3.065,.012,BL,-.27)}
 else solid(K,[...L,...F].flatMap(([x,z])=>[[x,1.54,z]]).concat([[1.1,3.05,-.45],[-1.1,3.05,-.45],[.47,3.04,-1.2],[-.47,3.04,-1.2],[.84,2.62,1.53],[-.84,2.62,1.53],[.7,3.2,1.27],[-.7,3.2,1.27],[.48,3.63,.64],[-.48,3.63,.64]]),.06,C.lime,LS);
 strip(K,[[1.1,1.57],[1.542,1.57],[1.542,2.61],[1.335,3.08],[1.1,3.0]],1.38,BL);strip(K,[[1.1,1.63],[1.57,1.63],[1.57,2.60],[1.385,3.02],[1.1,2.95]],1.2,C.limeD)};
const tube=(K,R,c,y,{x=0,n=12,a=LA}={})=>K.zt(R,c,{n,x,y,a});
const boxz=(K,R,c,y,cut=.08)=>{const g=loft(R.map(([z,w,h])=>[[w-cut,h],[w,h-cut],[w,-h+cut],[w-cut,-h],[-w+cut,-h],[-w,-h+cut],[-w,h-cut],[-w+cut,h]].map(([a,b])=>[a,z,-b]).reverse()));g.rotateX(Math.PI/2);return K.add(at(P(g,c,LA),0,y,0))};
const topArrow=(K,y,z,s,tilt=0)=>{const f=[[0,.5],[.52,-.02],[.2,-.02],[.2,-.5],[-.2,-.5],[-.2,-.02],[-.52,-.02]].reverse();for(const[k,c,e]of[[1.28,INK,0],[1,C.white,.012]]){const q=new T.ShapeGeometry(new T.Shape(f.map(([a,b])=>new T.Vector2(a*s*k,(b-.0)*s*k))));q.rotateX(Math.PI/2);const i=q.index.array;q.computeVertexNormals();if(q.attributes.normal.getY(0)<0){for(let j=0;j<i.length;j+=3)[i[j],i[j+1]]=[i[j+1],i[j]];q.computeVertexNormals()}const m=P(q,c,.9,{ink:false});m.position.set(0,y+e,z);m.rotation.x=tilt;K.add(m)}};
const sideArrow=(K,hw,z,y,s)=>{const q=kit();q.arrow(hw,z,0,s);q.g.position.y=y;K.g.add(q.g)};
// root: dark sleeve from the barrel's pin to the face of the body
const root=(K,y,r,z=1.72)=>{tube(K,[[.2,r],[z-.06,r],[z,r-.05]],C.dark,y,{n:16})};
export const barrels={
 // short and fat: a neck that starts at the pin inside the body, then a drum with light and dark staves
 cannon:K=>{const y=1.93,n=12;tube(K,[[.1,.25],[1.36,.25],[1.5,.44]],C.steelD,y,{n});tube(K,[[1.48,.46],[1.54,.52],[2.02,.52]],C.steel,y,{n});
  for(let i=0;i<n;i+=2){const a=(i+.5)*2*Math.PI/n,b=(i+1.5)*2*Math.PI/n,R=.526/1,p=[];const q=(t,z)=>[R*Math.cos(t),y+R*Math.sin(t),z];for(const v of[q(a,1.56),q(b,1.56),q(b,2.02),q(a,1.56),q(b,2.02),q(a,2.02)])p.push(...v);const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(p,3));g.computeVertexNormals();if(g.attributes.normal.getX(0)*Math.cos(a)+g.attributes.normal.getY(0)*Math.sin(a)<0){for(let k=0;k<p.length;k+=9)for(let e=0;e<3;e++)[p[k+e],p[k+3+e]]=[p[k+3+e],p[k+e]];g.setAttribute('position',new T.Float32BufferAttribute(p,3));g.computeVertexNormals()}K.add(P(g,C.light,LA,{ink:false}))}
  K.bore(2.025,.42,0,y,n)},
 gatling:K=>{const y=2.13;root(K,y,.52);tube(K,[[1.6,.46],[1.9,.46]],C.steelD,y);for(let i=0;i<5;i++){const q=(i+.5)*2*Math.PI/5,x=.26*Math.cos(q),v=y+.26*Math.sin(q);tube(K,[[1.8,.15],[3.25,.15]],C.steel,v,{x,n:8});K.bore(3.255,.09,x,v,8)}tube(K,[[2.75,.46],[2.95,.46]],C.steelD,y)},
 missile:K=>{const y=2.14;root(K,y,.5,1.6);boxz(K,[[1.5,.60,.62],[1.62,.60,.62]],C.dark,y);boxz(K,[[1.6,.57,.61],[1.95,.52,.55]],C.white,y);boxz(K,[[1.93,.545,.575],[2.0,.535,.565]],BL,y);boxz(K,[[1.98,.52,.55],[2.68,.38,.40]],C.lime,y);K.bore(2.685,.3,0,y,12)},
 flame:K=>{const y=2.25;root(K,y,.52);tube(K,[[1.6,.52],[2.25,.80],[2.45,.78],[2.95,.60]],C.lime,y,{n:8});tube(K,[[2.93,.63],[3.0,.62]],BL,y,{n:8});tube(K,[[2.98,.60],[3.31,.48]],C.limeD,y,{n:8});K.bore(3.315,.33,0,y,8);topArrow(K,y+.755,2.3,.5);sideArrow(K,.745,2.3,y,.5)},
 ice:K=>{const y=2.25;root(K,y,.6);tube(K,[[1.6,.66],[2.36,.50]],C.lime,y,{n:8});tube(K,[[2.34,.53],[2.41,.52]],BL,y,{n:8});tube(K,[[2.4,.50],[2.68,.42]],C.limeD,y,{n:8});K.bore(2.685,.32,0,y,8);topArrow(K,y+.565,1.98,.46,.19);sideArrow(K,.55,1.98,y,.42)},
 laser:K=>{const y=2.21;root(K,y,.45);tube(K,[[1.6,.28],[2.0,.30],[2.46,.80]],C.limeD,y);tube(K,[[2.44,.87],[2.52,.87]],BL,y);tube(K,[[2.5,.85],[3.0,.72]],C.lime,y);K.bore(3.005,.55,0,y,12);tube(K,[[2.7,.14],[3.07,.14]],C.pink,y,{n:8})},
 rockets:K=>{const y=2.27;root(K,y,.5);boxz(K,[[1.62,.58,.60],[3.1,.58,.60]],C.lime,y,.06);boxz(K,[[3.08,.60,.62],[3.16,.60,.62]],BL,y,.06);boxz(K,[[3.14,.60,.62],[3.46,.60,.62]],C.limeD,y,.06);for(const x of[-.27,.27])for(const e of[-.29,.29]){tube(K,[[3.4,.24],[3.54,.24]],C.steel,y+e,{x,n:10});K.bore(3.545,.17,x,y+e,10)}topArrow(K,y+.612,2.3,.75);sideArrow(K,.585,2.3,y,.75)},
 // two horns that bend in towards each other
 death:K=>{const y=2.33;root(K,y,.42,1.66);const h=e=>{const p=[[0,1.62],[.40,1.62],[1.02,2.10],[1.10,2.42],[.95,2.75],[.44,3.53],[.60,2.62],[.52,2.34],[.0,2.08]].map(([x,z])=>[e*x,z]);const g=new T.ExtrudeGeometry(new T.Shape(p.map(v=>new T.Vector2(...v))),{depth:.44,bevelEnabled:true,bevelThickness:.08,bevelSize:.05,bevelOffset:-.05,bevelSegments:1});g.translate(0,0,-.22);g.rotateX(Math.PI/2);K.add(at(P(g,C.steel,LA),0,y,0))};h(1);h(-1);boxz(K,[[1.56,.46,.36],[1.98,.46,.36]],C.steelD,y)}};
export const cylinders=K=>{for(const e of[-1,1]){const Q=kit(),b=(y0,y1,r,c)=>Q.yt([[y0,r],[y1,r]],c,{n:6,a:LA});b(.72,1.52,.40,C.lime);b(1.5,1.58,.415,BL);b(1.56,2.6,.40,C.limeD);b(2.58,2.68,.415,BL);b(2.66,2.84,.2,C.steel);Q.g.position.set(e*1.10,0,-.89);K.g.add(Q.g)}};
const mk=(b,h,o)=>({base:tBase,body:h=='c'?bodyC(o):h=='d'?K=>{bodyH(o)(K);cylinders(K)}:bodyH(o),barrel:barrels[b]});
export const TURRETS3={};[['cannon','c',87,88],['gatling','h',89,90],['missile','h',103,92],['flame','h',93,94],['ice','h',95,96],['laser','h',97,98],['rockets','h',99,100],['death','d',101,102]].forEach(([b,h,m,a])=>{TURRETS3[m]=mk(b,h,1);TURRETS3[a]=mk(b,h,0)});
