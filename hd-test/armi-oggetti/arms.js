// Weapons and objects of the HD version. Plain colours only (no pictures), flat faces, straight sides and exact circles.
// Every weapon: muzzle towards +z, up = +y, grip at the origin, in the same units as the buddy of parts.js (1 = buddy-local).
import * as T from 'three';
import {toCreasedNormals} from '/node_modules/three/examples/jsm/utils/BufferGeometryUtils.js';
import {part,lit,loft,crate,CR,canvas,rgb,INK,INKW,W,H,TEAM} from './parts.js';
export const C={blue:'#2742b4',blueD:'#1b2c80',steel:'#a9adb2',steelD:'#74797f',light:'#d5d9d6',dark:'#2a2a2f',red:'#de2a1e',redD:'#9a1c1c',yel:'#f6cf12',org:'#f58a16',orgD:'#b8480e',
 green:'#22ac38',greenD:'#14742a',pur:'#8a2a9c',purD:'#5d1b70',mag:'#e64bd0',pink:'#f7a6ea',ice:'#a5def5',iceD:'#5fb0dc',sky:'#4aa3ee',cyan:'#54e0e0',wood:'#d9771c',woodD:'#8a4412',brown:'#7a5220',brownD:'#4a3014',gold:'#e8a01c',white:'#f6f6f2',lime:'#93bf1c',limeD:'#4a6b38'};
const ring=(n,r,y,o=.5)=>[...Array(n)].map((_,i)=>{const a=-(i+o)*2*Math.PI/n;return[r*Math.cos(a),y,r*Math.sin(a)]});
const P=(geo,c,a=.62,o={facet:true})=>{const m=part(geo,lit({color:c,a}),o);m.userData={color:c,a};return m};
const at=(m,x,y,z)=>{m.position.set(x,y,z);return m};
export const kit=()=>{const g=new T.Group(),K={g,
 add:m=>(g.add(m),m),
 // turned solid along z: [[z,r],...], n sides
 zt:(R,c,{n=8,x=0,y=0,a}={})=>{const q=loft(R.map(([z,r])=>ring(n,Math.max(r,.001),z)));q.rotateX(Math.PI/2);return K.add(at(P(q,c,a),x,y,0))},
 yt:(R,c,{n=8,x=0,z=0,a}={})=>K.add(at(P(loft(R.map(([y,r])=>ring(n,Math.max(r,.001),y))),c,a),x,0,z)),
 box:(w,h,l,c,x=0,y=0,z=0,a)=>K.add(at(P(new T.BoxGeometry(w,h,l),c,a),x,y,z)),
 // side outline [[z,y],...] (either way round) given a thickness
 slab:(p,w,c,x=0,a)=>{const s=new T.Shape(p.map(q=>new T.Vector2(...q)));const q=new T.ExtrudeGeometry(s,{depth:w,bevelEnabled:false});q.translate(0,0,-w/2);q.rotateY(-Math.PI/2);return K.add(at(P(q,c,a),x,0,0))},
 // outline facing +z [[x,y],...]
 face:(p,d,c,z=0,a)=>{const q=new T.ExtrudeGeometry(new T.Shape(p.map(v=>new T.Vector2(...v))),{depth:d,bevelEnabled:false});return K.add(at(P(q,c,a),0,0,z))},
 decal:(p,x,c,side)=>{const q=new T.ShapeGeometry(new T.Shape(p.map(([z,y])=>new T.Vector2(side>0?-z:z,y))));q.rotateY(side*Math.PI/2);return K.add(at(P(q,c,.9,{ink:false}),x,0,0))},
 // the game's white arrow, on both sides, towards the muzzle
 arrow:(hw,z,y,s)=>{const f=k=>[[.5,0],[-.02,.52],[-.02,.2],[-.5,.2],[-.5,-.2],[-.02,-.2],[-.02,-.52]].map(([a,b])=>[a,b]);const grow=(p,d)=>{const n=p.length;return p.map((q,i)=>{const a=p[(i+n-1)%n],b=p[(i+1)%n],u=[q[0]-a[0],q[1]-a[1]],v=[b[0]-q[0],b[1]-q[1]],L=Math.hypot(...u),M=Math.hypot(...v),n1=[-u[1]/L,u[0]/L],n2=[-v[1]/M,v[0]/M],k=1+n1[0]*n2[0]+n1[1]*n2[1];return[q[0]+(n1[0]+n2[0])*d/k,q[1]+(n1[1]+n2[1])*d/k]})};
  for(const e of[-1,1]){const m=p=>p.map(([a,b])=>[z+a*s,y+b*s]);K.decal(m(grow(f(),.1)),e*(hw+.012),INK,e);K.decal(m(f()),e*(hw+.024),C.white,e)}},
 bore:(z,r,x=0,y=0,n=8)=>{const q=loft([ring(n,r,0),ring(n,r,.015)]);q.rotateX(Math.PI/2);return K.add(at(P(q,'#141416',.9,{ink:false,facet:true}),x,y,z))},
 grip:(z,c=C.steel,top=-.2,len=.75,w=.24,sl=.12)=>K.slab([[z-.17,top],[z+.17,top],[z+.17-sl,top-len],[z-.17-sl,top-len]],w,c),
 flame:(z,y,s)=>{const f=[[0,-.5],[.3,-.38],[.4,-.05],[.26,.22],[.2,.02],[.1,.62],[-.16,.3],[-.36,.1],[-.42,-.18],[-.28,-.42]];const m=(k,o)=>f.map(([a,b])=>[z+a*s*k,y+(b*k+o)*s]);K.slab(m(1,0),.26*s,C.yel,0,.85);K.slab(m(.58,-.12),.34*s,C.org,0,.8)},
 bolt:(x,y,s,z=0,mir=1)=>{const f=[[.12,.62],[-.34,-.06],[-.04,-.06],[-.2,-.62],[.36,.14],[.06,.14],[.34,.62]].map(([a,b])=>[a*s*mir+x,b*s+y]);return K.face(mir>0?f:f.reverse(),.18*s,C.yel,z-.09*s,.8)}};return K};
const barrels=(K,z0,z1,R,r,n,c)=>{for(let i=0;i<n;i++){const a=(i+.5)*2*Math.PI/n,x=R*Math.cos(a),y=R*Math.sin(a);K.zt([[z0,r],[z1,r]],c,{n:6,x,y});K.bore(z1,r*.6,x,y,6)}};
const uzi=(K,s=1)=>{K.zt([[.85,.2],[1.5,.2]],C.steel);K.zt([[1.32,.26],[1.5,.26]],C.steelD);K.bore(1.5,.13);K.box(.56,.78,1.5,C.blue,0,.1,.15);K.arrow(.28,.2,.1,.72);K.box(.5,.98,.24,C.light,0,.02,-.74);K.grip(.12,C.steel,-.28,.8,.3,.06);K.box(.16,.14,.2,C.dark,0,.55,.6)};
const shotgun=K=>{K.zt([[1.95,.17],[2.6,.17]],C.steel);K.bore(2.6,.1);K.box(.62,.62,.9,C.blue,0,0,1.55);K.arrow(.31,1.55,0,.62);K.zt([[.55,.16],[1.15,.16]],C.steel);K.slab([[.7,.34],[-.2,.34],[-.62,-.05],[-.3,-.42],[.7,-.34]],.66,C.blue);K.slab([[-.3,.24],[-.72,-.02],[-1.35,-.62],[-.92,-.98],[-.28,-.38]],.42,C.light)};
const bazooka=K=>{K.zt([[-1.1,.42],[1.75,.42]],C.red);K.zt([[1.6,.47],[1.8,.47]],C.redD);K.bore(1.8,.32);K.zt([[-1.75,.68],[-1.62,.68],[-1.05,.43]],C.yel);K.arrow(.392,.55,0,.62);K.grip(.1,C.steelD,-.36,.6,.24,.1);K.box(.14,.24,.3,C.dark,0,.5,.5)};
const gatling=(K,n=6,R=.27,r=.13,L=2.3)=>{K.box(.72,.78,.95,C.blue,0,0,-.1);K.arrow(.36,-.08,0,.62);K.slab([[-.1,.38],[.12,.38],[.12,1.05],[.42,1.05],[.42,1.25],[-.1,1.25]],.22,C.blueD);barrels(K,.35,L,R,r,n,C.steel);K.zt([[.45,R+r+.05],[.62,R+r+.05]],C.steelD);K.zt([[L-.5,R+r+.05],[L-.34,R+r+.05]],C.steelD);K.grip(-.2,C.steelD,-.38,.62,.28,.1)};
const pocket=(K,c,holes,arrows)=>{K.box(.98,.98,1.45,c,0,.3,.05);K.box(1.04,1.04,.38,C.yel,0,.3,.94);if(holes==1)K.bore(1.13,.34,0,.3);else for(const x of[-.24,.24])for(const y of[.06,.54])K.bore(1.13,.17,x,y);if(arrows==1)K.arrow(.49,.05,.3,.8);else for(const y of[.06,.54])K.arrow(.49,.05,y,.46);K.grip(0,C.steel,-.18,.8,.32,.05)};
const fire=K=>{for(const[c,s,l]of[[C.green,0,Math.PI],[C.yel,Math.PI,Math.PI]]){const q=new T.TorusGeometry(.52,.15,8,16,l);q.rotateZ(s);q.rotateY(Math.PI/2);const m=P(q,c);K.add(m)}K.flame(0,.98,1.0)};
const flamer=K=>{K.zt([[.35,.26],[1.45,.26]],C.green);K.zt([[1.25,.32],[1.5,.32]],C.greenD);K.bore(1.5,.2);K.slab([[.5,.36],[-.42,.36],[-.75,-.75],[-.12,-.75],[.02,-.3],[.5,-.3]],.6,C.redD);K.arrow(.3,.02,.05,.5);K.slab([[-.82,-.72],[-.08,-.72],[-.08,-.92],[-.82,-.92]],.66,C.green);K.flame(1.95,.18,.8)};
const timebomb=(K,sup)=>{K.box(1.3,.72,.72,C.org,0,-.36,0);K.box(1.3,.68,.72,C.pur,0,.34,0);K.box(.5,.2,.4,C.org,0,.78,0);for(const e of[1,-1]){const d=(r,o,c,n=24)=>{const q=loft([ring(n,r,0),ring(n,r,.05)]);q.rotateX(e*Math.PI/2);const m=P(q,c,.8,{facet:true,ink:o});return m};K.add(at(d(.5,true,C.dark),0,0,e*.36));K.add(at(d(.41,false,C.white),0,0,e*.4));const h=(p)=>{const q=new T.ExtrudeGeometry(new T.Shape(p.map(v=>new T.Vector2(...v))),{depth:.03,bevelEnabled:false});const m=P(q,'#17171a',.9,{ink:false,facet:true});m.rotation.y=e<0?Math.PI:0;K.add(at(m,0,0,e*.45))};h([[-.035,-.06],[.035,-.06],[.035,.32],[-.035,.32]]);h([[-.03,.03],[.0,-.04],[.23,-.18],[.25,-.11]])}
 if(sup)for(const x of[-.42,0,.42])K.zt([[-.25,.12],[.25,.12]],C.red,{x,y:-.86})};
const laser=K=>{K.zt([[.3,.17],[.62,.22],[1.35,.56]],C.yel);K.zt([[1.3,.6],[1.62,.44]],C.pink);K.slab([[.5,.38],[-.2,.38],[-.72,-.5],[.0,-.5],[.5,-.2]],.62,C.mag);K.arrow(.31,.0,.04,.5);K.slab([[-.74,-.46],[-.02,-.46],[-.02,-.86],[-.74,-.86]],.56,C.yel)};
const rifle=(K,hull,rod,tip)=>{K.slab([[1.7,.12],[-1.15,.12],[-1.35,.42],[-1.6,.42],[-1.2,-.28],[1.1,-.28]],.6,hull);for(const x of[-.16,.16])K.zt([[-.85,.14],[1.95,.14]],rod,{x,y:.28});for(const z of[.35])K.box(.72,.36,.24,C.white,0,.28,z);for(const x of[-.16,.16])K.bore(1.95,.09,x,.28);K.zt([[1.6,.2],[1.78,.2]],tip,{x:-.16,y:.28});K.zt([[1.6,.2],[1.78,.2]],tip,{x:.16,y:.28});K.grip(-.55,C.steel,-.2,.72,.26,.1);K.grip(.6,C.steel,-.2,.55,.24,0)};
const cask=(K,c,cD,h)=>{const n=12;K.yt([[-.9,.52],[-.45,.68],[.45,.68],[.9,.52]],c,{n});for(const y of[-.78,.78]){K.yt([[y-.13,.6],[y+.13,.6]],h,{n})}for(const y of[-.92,.9])K.yt([[y,.5],[y+.025,.5]],c,{n});for(let i=0;i<n;i++){const a=(i)*2*Math.PI/n;const m=P(new T.BoxGeometry(.035,.92,.05),cD,.8,{ink:false});m.position.set(Math.cos(a)*.685,0,Math.sin(a)*.685);m.rotation.y=-a;K.add(m)}};
export const WEAPONS={
 'Uzi':K=>uzi(K),
 'Shotgun':shotgun,
 'Super shotgun':K=>{K.zt([[2.0,.18],[2.6,.18]],C.steel);K.bore(2.6,.11);K.box(.66,.62,.95,C.yel,0,0,1.6);K.zt([[.6,.17],[1.2,.17]],C.steel);K.box(.7,.7,1.3,C.yel,0,0,.05);K.arrow(.35,.05,0,.6);K.slab([[-.5,-.33],[.05,-.33],[-.1,-.95],[-.72,-.95]],.42,C.red);},
 'Gatling':K=>gatling(K),
 'Gatling cannon':K=>gatling(K,4,.31,.2,2.5),
 'Blunderbuss':K=>{K.zt([[.2,.16],[1.0,.24],[1.75,.62]],C.steelD);K.zt([[1.72,.7],[1.9,.7]],C.steel);K.bore(1.9,.52);K.slab([[.45,.24],[-.3,.2],[-1.35,-.05],[-1.35,-.62],[-.35,-.26],[.45,-.22]],.42,C.pur);K.box(.14,.22,.2,C.steel,0,.3,.1)},
 'Bazooka':bazooka,
 'Pocket missile':K=>pocket(K,C.pur,1,1),
 '4-pack missile':K=>pocket(K,C.pur,4,2),
 'Pocket rocket':K=>pocket(K,C.red,1,1),
 'Flame thrower':flamer,
 'Ice gun':K=>{K.zt([[.3,.17],[.8,.17]],C.steel);K.zt([[.7,.2],[.85,.24],[1.45,.52],[1.75,.3]],C.ice);K.slab([[.45,.4],[-.1,.4],[-.95,-.82],[-.25,-.82],[.45,-.22]],.62,C.ice);K.arrow(.31,.0,.02,.5);K.slab([[-1.0,-.78],[-.22,-.78],[-.22,-.96],[-1.0,-.96]],.66,C.iceD)},
 'Laser':laser,
 'Laser rifle':K=>rifle(K,C.yel,C.mag,C.pink),
 'Pulse rifle':K=>rifle(K,C.sky,C.red,C.org),
 'Power orb gun':K=>{K.slab([[1.25,.12],[.35,.46],[-.75,.46],[-.75,-.22],[1.0,-.22]],.62,C.org);K.arrow(.31,.1,.1,.52);for(const x of[-.36,.36])K.slab([[-.35,.5],[-1.15,.72],[-.85,-.22],[-.35,-.3]],.14,C.blue,x);K.grip(-.1,C.steel,-.2,.68,.26,.06);const q=new T.IcosahedronGeometry(.3,1);K.add(at(P(q,C.sky,.8),0,.08,1.42))},
 'Tazar':K=>{K.yt([[-.95,.36],[-.4,.36]],C.blue);K.yt([[-.4,.4],[-.05,.4]],C.white);K.face([[-.38,-.05],[.38,-.05],[.38,.5],[.14,.12],[-.14,.12],[-.38,.5]],.36,C.steel,-.18);K.bolt(0,.72,.95)},
 'Lightning gun':K=>{K.yt([[-.95,.42],[.25,.42]],C.org,{n:12});K.yt([[.25,.42],[.42,.42]],C.white,{n:12});K.yt([[.42,.44],[.85,.44]],C.blue,{n:12});K.yt([[.85,.17],[1.08,.17]],C.steel);K.bolt(-.86,.1,.95,0,-1);K.bolt(.86,.1,.95)},
 'Grenades':K=>{K.yt([[-.8,.4],[-.02,.72]],C.green);K.yt([[-.02,.76],[.1,.76]],C.dark);K.yt([[.1,.72],[.76,.4]],C.org);K.yt([[.76,.2],[1.05,.2]],C.steel);K.slab([[.16,1.02],[.16,.86],[.62,.6],[.7,.72]],.16,C.steelD)},
 'Napalm grenade':K=>{const q=new T.OctahedronGeometry(.62,0);for(let i=0;i<4;i++){const a=(i+.5)*Math.PI/2,m=P(loft([ring(4,.27,.38),ring(4,.17,.85)]),C.green);m.rotation.z=a;K.add(m);const t=P(loft([ring(4,.2,.82),ring(4,.001,1.42)]),C.yel);t.rotation.z=a;K.add(t)}const m=P(q,C.greenD);m.rotation.z=0;K.add(m);K.add(at(P(new T.OctahedronGeometry(.3,0),C.gold),0,0,.4));K.add(at(P(new T.OctahedronGeometry(.3,0),C.gold),0,0,-.4))},
 'Cluster grenade':K=>{const d=(r,z,c,t)=>K.face([[0,-r],[r,0],[0,r],[-r,0]],t,c,z);d(.95,-.3,'#4a4b50',.6);d(.5,-.38,C.yel,.76)},
 'Fireball':fire,
 'Time bomb':K=>timebomb(K),
 'Time bomb upgrade':K=>timebomb(K,1),
 'Mine machine':K=>{K.yt([[-.75,.3],[.55,.52]],C.sky);K.yt([[.52,.6],[.7,.6],[.92,.34]],C.steel);for(let i=0;i<4;i++){const a=i*Math.PI/2,m=P(new T.BoxGeometry(.72,.18,.24),C.cyan);m.position.set(Math.cos(a)*.62,-.72,Math.sin(a)*.62);m.rotation.y=-a;K.add(m)}},
 'Dam buster':K=>{cask(K,C.wood,C.woodD,C.yel)},
 'Armageddon barrel':K=>{cask(K,C.brown,C.brownD,C.yel);K.yt([[-.09,.72],[.09,.72]],C.yel,{n:12});for(const e of[-1,1])for(const x of[-.2,.2]){const q=loft([ring(16,.13,0),ring(16,.13,.06)]);q.rotateX(e*Math.PI/2);K.add(at(P(q,'#1a120a',.9,{ink:false,facet:true}),x,.38,e*.66))}},
 'Ankh':K=>{const q=new T.TorusGeometry(.36,.14,8,16);q.scale(.85,1.15,1);K.add(at(P(q,C.gold),0,.78,0));K.face([[-.16,.36],[.16,.36],[.22,-1.05],[-.22,-1.05]],.3,C.gold,-.15);K.face([[-.7,.36],[-.7,.0],[.7,.0],[.7,.36]],.34,C.gold,-.17)}};
// upgraded weapons keep the shape and take the second, white outline their icons have in the game
export const UPGRADED={'Uzi 12mm':'Uzi','Shotgun upgrade':'Shotgun','Supazooka':'Bazooka','Super grenades':'Grenades','Flamejet':'Flame thrower','Thunderball':'Fireball','Super pocket rocket':'Pocket rocket','Super napalm grenade':'Napalm grenade'};
const halo=new T.ShaderMaterial({side:T.BackSide,vertexShader:`void main(){vec4 p=projectionMatrix*modelViewMatrix*vec4(position,1.);vec3 n=normalMatrix*normal;vec2 d=n.xy;float l=length(d);p.xy+=(l>1e-5?d/max(l,.35):vec2(0.))*${(INKW*2.3).toFixed(1)}*2./vec2(${W}.,${H}.)*p.w;p.z+=.02*p.w;gl_Position=p;}`,fragmentShader:`void main(){gl_FragColor=vec4(1.,1.,1.,1.);}`});
export const addHalo=g=>{const h=[];g.traverse(o=>{if(o.isMesh&&o.material.side===T.BackSide)h.push(o)});h.forEach(o=>o.parent.add(new T.Mesh(o.geometry,halo)));return g};
export const weapon=n=>{const b=UPGRADED[n]||n,K=kit();WEAPONS[b](K);if(UPGRADED[n])addHalo(K.g);K.g.name=n;return K.g};
// piles: the crates of the approved picture grown into one, a panel for each cell
export const CRX={...CR,black:['rgb(62,64,72)','rgb(26,27,32)','rgb(238,186,30)']};
export const pile=(nx,ny,nz,c,s=1)=>{const f=CRX[c],tex=(u,v)=>canvas(256*u,256*v,g=>{g.fillStyle=f[0];g.fillRect(0,0,256*u,256*v);for(let i=0;i<u;i++)for(let j=0;j<v;j++){const x=i*256,y=j*256;g.fillStyle=f[1];g.fillRect(x+54,y+54,148,148);g.fillStyle=f[2];g.fillRect(x+68,y+68,134,134);g.lineWidth=7;g.strokeStyle=INK;g.strokeRect(x+54,y+54,148,148);g.lineWidth=6;g.strokeStyle=f[1];g.strokeRect(x,y,256,256)}g.lineWidth=7;g.strokeStyle=INK;g.strokeRect(0,0,256*u,256*v)});
 const g=new T.BoxGeometry(nx*s,ny*s,nz*s),A=lit({map:tex(nz,ny),a:.62}),B=lit({map:tex(nx,nz),a:.62}),D=lit({map:tex(nx,ny),a:.62});g.translate(0,ny*s/2,0);const o=part(g,[A,A,B,B,D,D]);return o};
// parachute: smooth white dome, points at the hem, straight cords
export const chute=()=>{const K=kit(),n=8,k=8,V=[],I=[],R=1.5,N=n*k;const dome=[0,.18,.4,.62,.82,1];dome.forEach((t,j)=>{for(let i=0;i<N;i++){const a=i*2*Math.PI/N,s=(i%k)/k,c=j==5?.34*(1-Math.sin(Math.PI*s)):j==4?.1*(1-Math.sin(Math.PI*s)):0,q=t*Math.PI*.56,r=R*Math.sin(q)*(j==5?.97:1);V.push(r*Math.cos(a),R*1.05*Math.cos(q)-c*1.1,r*Math.sin(a))}});
 for(let j=0;j<5;j++)for(let i=0;i<N;i++){const a=j*N+i,b=j*N+(i+1)%N;I.push(a,b,a+N,b,b+N,a+N)}
 const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(V,3));g.setIndex(I);g.computeVertexNormals();const m=P(g,'#ffffff',.72,{});K.add(m);
 {const v=[],t=[],o=5*N*3;for(const y of[.012,-.05])for(let i=0;i<N;i++)v.push(V[o+i*3]*1.006,V[o+i*3+1]+y,V[o+i*3+2]*1.006);for(let i=0;i<N;i++){const a=i,b=(i+1)%N;t.push(a,b,a+N,b,b+N,a+N,a,a+N,b,b,a+N,b+N)}const h=new T.BufferGeometry();h.setAttribute('position',new T.Float32BufferAttribute(v,3));h.setIndex(t);h.computeVertexNormals();K.add(P(h,INK,1,{ink:false,facet:true}))}
 const inn=g.clone();const J=[];for(let i=0;i<I.length;i+=3)J.push(I[i],I[i+2],I[i+1]);inn.setIndex(J);inn.computeVertexNormals();inn.scale(.985,.985,.985);K.add(P(inn,'#9fb4c8',.7,{ink:false}));
 for(let i=0;i<n;i++){const a=i*2*Math.PI/n,p=new T.Vector3(1.43*Math.cos(a),-.66,1.43*Math.sin(a)),q=new T.Vector3(0,-2.1,0),d=q.clone().sub(p),c=new T.CylinderGeometry(.018,.018,d.length(),5);const w=P(c,'#2b2c30',.9,{ink:false});w.position.copy(p.clone().add(q).multiplyScalar(.5));w.quaternion.setFromUnitVectors(new T.Vector3(0,1,0),d.normalize());K.add(w)}return K.g};

// ---- base, turrets, pieces. TEAM colours come in as [full, dark]
const sq=(w,d,y,z=0)=>[[w,y,-d+z],[w,y,d+z],[-w,y,d+z],[-w,y,-d+z]].reverse();
const disc=(K,x,y,z,r,c,ink=false,n=16,t=.03)=>{const q=loft([ring(n,r,0),ring(n,r,t)]);q.rotateX(Math.PI/2);return K.add(at(P(q,c,.85,{ink,facet:true}),x,y,z))};
// turrets are round, like the buddies' helmets: exact circles, smooth sides, rounded edges
export const smooth=(g,c,a=.7,ink=true)=>{const m=part(toCreasedNormals(g,.6),lit({color:c,a}),{ink});return m};
export const arc=(x,y,r,a0,a1,n=8)=>[...Array(n+1)].map((_,i)=>{const a=(a0+(a1-a0)*i/n)*Math.PI/180;return[x+r*Math.cos(a),y+r*Math.sin(a)]});
export const turret=(kind,open)=>{const K=kit(),N=48;
 const yt=(R,c,z=0,ink=true)=>K.add(at(smooth(loft(R.map(([r,y])=>ring(N,Math.max(r,.001),y))),c,.7,ink),0,0,z));
 const zt=(R,c,x=0,y=1.25,n=32)=>{const q=loft(R.map(([z,r])=>ring(n,Math.max(r,.001),z)));q.rotateX(Math.PI/2);return K.add(at(smooth(q,c),x,y,0))};
 const hole=(r,y,z)=>K.add(at(P(loft([ring(N,r,0),ring(N,r,.02)]),'#17171a',.9,{ink:false,facet:true}),0,y,z));
 yt([[.98,0],...arc(.9,.1,.08,0,90,5),[.78,.2],[.74,.8]],C.limeD);
 if(kind=='cannon'){const y=1.28;yt(open?[[.98,.7],...arc(.98,.82,.12,-90,0,5),[1.1,1.2],...arc(.78,1.36,.32,0,90,8),[.7,1.68]]:[[.98,.7],...arc(.98,.82,.12,-90,0,5),[1.1,1.05],...arc(0,1.05,1,0,90,14).map(([a,b])=>[a*1.1,1.05+(b-1.05)*.92])],C.lime);if(open)hole(.66,1.675,0);
  zt([[.85,.34],[1.35,.34]],C.steel,0,1.2);zt([[1.32,.34],[1.8,.58],...arc(2.05,.52,.08,90,0,5)],C.steel,0,1.2);K.bore(2.13,.42,0,1.2,N)}
 else{// hood: a quarter circle in front, a smaller one behind, edges rounded all along
  const pr=open?[[.71,1.0],...arc(.12,1.2,.59,0,90,14),...arc(.1,1.69,.1,90,180,4),[0,1.36],...arc(-.56,1.21,.15,90,180,6),[-.71,1.0]]:[[.71,1.0],...arc(.12,1.2,.59,0,90,14),...arc(-.12,1.2,.59,90,180,14),[-.71,1.0]];
  const hood=(p,w,b,c)=>{const g=new T.ExtrudeGeometry(new T.Shape(p.map(q=>new T.Vector2(...q))),{depth:w-2*b,bevelEnabled:true,bevelThickness:b,bevelSize:b,bevelOffset:0,bevelSegments:6,curveSegments:1});g.translate(0,0,-(w-2*b)/2);g.rotateY(-Math.PI/2);return K.add(smooth(g,c))};
  hood(pr,1.75,.28,C.lime);
  hood([[.95,1.0],...arc(.12,1.2,.83,0,88,14),...arc(.12,1.2,.72,88,0,14),[.84,1.0]],.92,.06,C.limeD);
  if(open)hole(.3,1.63,-.52).scale.z=.72;
  if(kind=='gatling'){zt([[.8,.36],...arc(1.12,.3,.08,90,0,4)],C.steelD);for(let i=0;i<5;i++){const a=(i+.5)*2*Math.PI/5,x=.18*Math.cos(a),y=1.25+.18*Math.sin(a);zt([[1.0,.12],[2.75,.12]],C.steel,x,y,20);K.bore(2.75,.075,x,y,20)}zt([[2.35,.34],[2.52,.34]],C.steelD)}
  if(kind=='homing'){zt([[.8,.46],[1.2,.46]],C.white,0,1.27);zt([[1.18,.46],...arc(1.32,.5,.1,120,90,3),...arc(1.85,.45,.15,90,0,6)],C.lime,0,1.27);K.bore(2.0,.35,0,1.27,N)}
  if(kind=='flame'){zt([[.8,.42],[1.72,.42]],C.lime);zt([[1.7,.45],...arc(1.85,.33,.12,90,60,3),[2.1,.27]],C.limeD);K.bore(2.1,.19,0,1.25,N);K.arrow(.425,1.3,1.25,.5)}}return K.g};
export const tower=t=>{const K=kit(),[c,dk]=TEAM[t];K.add(P(loft([sq(2.1,2.1,0),sq(2.1,2.1,1.55)]),c));K.add(P(loft([sq(2.22,2.22,0),sq(2.22,2.22,.22)]),dk));K.add(P(loft([sq(2.22,2.22,1.5),sq(2.22,2.22,1.95)]),C.light));K.add(P(loft([sq(2.0,2.0,1.95),sq(1.45,1.45,2.6)]),C.light));
 for(let f=0;f<4;f++){const Q=kit();for(let i=0;i<5;i++)disc(Q,-1.76+i*.88,1.72,2.22,.11,C.steelD,true,8,.07);disc(Q,0,1.02,2.1,.34,C.white,true);const p=[[-.2,1.0],[.2,1.0],[.4,.22],[-.4,.22]].reverse();Q.face(p,.05,C.white,2.1);disc(Q,0,1.02,2.13,.2,'#17171a');Q.face([[-.09,1.0],[.09,1.0],[.17,.4],[-.17,.4]].reverse(),.03,'#17171a',2.14).children[1]?.removeFromParent();for(const x of[-1.25,1.25]){disc(Q,x,.95,2.1,.42,C.light,true);disc(Q,x,.95,2.13,.28,'#17171a')}Q.g.rotation.y=f*Math.PI/2;K.add(Q.g)}
 const bar=(a,b,w,c)=>{const p=new T.Vector3(...a),q=new T.Vector3(...b),d=q.clone().sub(p),m=P(new T.BoxGeometry(w,d.length(),w),c);m.position.copy(p.add(q).multiplyScalar(.5));m.quaternion.setFromUnitVectors(new T.Vector3(0,1,0),d.normalize());K.add(m)};
 const lv=[[1.2,2.6],[1.02,3.6],[.84,4.6]];for(let f=0;f<4;f++){const R=(x,y,z)=>{const a=f*Math.PI/2;return[x*Math.cos(a)+z*Math.sin(a),y,-x*Math.sin(a)+z*Math.cos(a)]};bar(R(lv[0][0],2.5,lv[0][0]),R(lv[2][0],4.7,lv[2][0]),.2,C.light);for(let k=0;k<2;k++){const[a,y]=lv[k],[b,z]=lv[k+1];bar(R(-a,y+.08,a),R(b,z,b),.12,C.light);bar(R(-b,z,b),R(b,z,b),.14,C.light)}}
 K.add(P(loft([sq(1.3,1.3,4.6),sq(1.3,1.3,4.95)]),dk));K.add(P(loft([sq(1.15,1.15,4.95),sq(1.15,1.15,6.0)]),c));K.add(P(loft([sq(1.4,1.4,6.0),sq(1.4,1.4,6.2),sq(1.0,1.0,6.55)]),dk));
 for(let f=0;f<4;f++){const Q=kit();for(const x of[-.48,.48])Q.box(.72,.55,.05,'#17171a',x,5.5,1.16);Q.g.rotation.y=f*Math.PI/2;K.add(Q.g)}return K.g};
export const flag=t=>{const K=kit(),[c,dk]=TEAM[t];K.yt([[0,.3],[.2,.3]],dk);K.yt([[.2,.11],[5.2,.11]],C.white);K.yt([[5.2,.17],[5.4,.17],[5.52,.08]],dk);
 const x=[.1,.75,1.4,2.05,2.6],z=[0,.22,-.12,.2,0];const p=x.map((v,i)=>[v,z[i]]),q=[...p].reverse().map(([a,b])=>[a,b+.07]);const g=new T.ExtrudeGeometry(new T.Shape([...p,...q].map(v=>new T.Vector2(...v))),{depth:1.6,bevelEnabled:false});g.rotateX(-Math.PI/2);K.add(at(P(g,c),0,3.4,0));return K.g};
export const pieces=t=>{const[c]=TEAM[t],lathe=(p,col,a=.84)=>{const g=new T.LatheGeometry(p.map(v=>new T.Vector2(Math.max(v[0],1e-4),v[1])),32);return part(g,lit({color:col,a}))},A=(n,f)=>[...Array(n+1)].map((_,i)=>f(Math.PI/2*i/n));
 const top=new T.Group();top.add(lathe([[.72,0],...A(12,a=>[.72*Math.cos(a),.35+.72*Math.sin(a)])],c));{const Q=kit();const v=Q.face([[-.24,.3],[-.1,.33],[0,.05],[.1,.33],[.24,.3],[.06,-.2],[-.06,-.2]].reverse(),.06,'#f7dc00',0);v.rotation.x=-.55;v.position.set(0,.72,.6);top.add(Q.g)}
 {const K=kit();K.yt([[-.012,.7],[.0,.7]],'#17171a',{n:32});top.add(K.g)}const low=new T.Group();{const K=kit();K.yt([[.44,.7],[.455,.7]],'#17171a',{n:32});low.add(K.g)}low.add(lathe([...A(10,a=>[.72*Math.sin(a),-.52*Math.cos(a)]),[.72,.45]],c));low.add(lathe([[.725,.05],[.745,.05],[.745,.25],[.725,.25]],'#1b1b1d',.6));{const Q=kit();Q.face([[-.24,.13],[.24,.13],[.28,0],[.2,-.17],[-.2,-.17],[-.28,0]].reverse(),.08,'#f7dc00',.7);Q.g.position.y=.14;low.add(Q.g)}
 const vis=new T.Group();{const s=new T.Shape();s.absarc(0,0,.74,Math.PI*.17,Math.PI*.83);s.absarc(0,0,.62,Math.PI*.83,Math.PI*.17,true);const g=new T.ExtrudeGeometry(s,{depth:.55,bevelEnabled:false,curveSegments:16});g.rotateX(-Math.PI/2);g.rotateY(Math.PI);vis.add(P(g,C.white,.84));for(const e of[-1,1]){const q=new T.SphereGeometry(1,16,12);q.scale(.085,.17,.03);const m=P(q,'#101214',.9,{ink:false});m.position.set(e*.21,.27,.715);m.rotation.y=e*.29;vis.add(m)}}
 return{top,low,vis}};
export {ring as ringOf,P,at,halo};
