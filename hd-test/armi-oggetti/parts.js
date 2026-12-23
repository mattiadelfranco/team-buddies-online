// everything both pictures share: exact shapes only (planes, cylinders, quarter circles), one ink width
import * as T from 'three';
import {mergeVertices} from '/node_modules/three/examples/jsm/utils/BufferGeometryUtils.js';
export const W=2600,H=window.PH||1900,INK='#0d0d0e',DARK='rgb(0,98,47)',LIGHT='rgb(86,156,48)',EM=[4,166,100];
export const rgb=(r,g,b,f=1)=>`rgb(${Math.min(255,r*f|0)},${Math.min(255,g*f|0)},${Math.min(255,b*f|0)})`;
export const canvas=(w,h,f)=>{const c=document.createElement('canvas');c.width=w;c.height=h;f(c.getContext('2d'));const t=new T.CanvasTexture(c);t.colorSpace=T.NoColorSpace;t.anisotropy=16;return t};
// closed path of straight sides, every corner a quarter circle of radius r (0 = sharp)
export const roundPath=(g,p,r)=>{const n=p.length,m=(a,b)=>[(a[0]+b[0])/2,(a[1]+b[1])/2];g.moveTo(...m(p[n-1],p[0]));for(let i=0;i<n;i++){const q=m(p[i],p[(i+1)%n]);if(r)g.arcTo(...p[i],...q,r);else g.lineTo(...p[i]);g.lineTo(...q)}g.closePath()};
// ink: the shape pushed out along its welded corner directions by a fixed number of pixels
export const INKW=window.INKPX||4.6;
const hullM=new T.ShaderMaterial({side:T.BackSide,vertexShader:`void main(){vec4 p=projectionMatrix*modelViewMatrix*vec4(position,1.);vec3 n=normalMatrix*normal;vec2 d=n.xy;float l=length(d);p.xy+=(l>1e-5?d/max(l,.35):vec2(0.))*${INKW.toFixed(1)}*2./vec2(${W}.,${H}.)*p.w;p.z+=.0004*p.w;gl_Position=p;}`,fragmentShader:`void main(){gl_FragColor=vec4(.05,.05,.055,1.);}`});
export const lit=o=>new T.ShaderMaterial({uniforms:{t:{value:o.map||null},c:{value:new T.Color(o.color||'#fff')},a:{value:o.a??.8}},vertexShader:`varying vec2 u;varying vec3 wn;void main(){u=uv;wn=mat3(modelMatrix)*normal;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}`,
 fragmentShader:`uniform sampler2D t;uniform vec3 c;uniform float a;varying vec2 u;varying vec3 wn;void main(){vec3 k=${o.map?'texture2D(t,u).rgb':'c'};float l=dot(normalize(wn),normalize(vec3(-.45,.75,.62)));gl_FragColor=vec4(k*mix(a,1.03,smoothstep(-.35,.85,l)),1.);}`});
export const flatten=g=>{const f=g.index?g.toNonIndexed():g.clone();f.computeVertexNormals();return f};
export const part=(geo,mat,{ink=true,facet=false}={})=>{const o=new T.Group();o.add(new T.Mesh(facet?flatten(geo):geo,mat));if(ink){const h=new T.BufferGeometry();h.setAttribute('position',geo.attributes.position.clone());if(geo.index)h.setIndex(geo.index.clone());const w=mergeVertices(h,1e-3);
  // corner direction = sum of the distinct face planes, so that a cube's corner moves out on all three sides
  const P=w.attributes.position,I=w.index.array,N=[...Array(P.count)].map(()=>[]);const a=new T.Vector3,b=new T.Vector3,c=new T.Vector3;for(let i=0;i<I.length;i+=3){a.fromBufferAttribute(P,I[i]);b.fromBufferAttribute(P,I[i+1]);c.fromBufferAttribute(P,I[i+2]);const n=b.clone().sub(a).cross(c.clone().sub(a));if(n.length()<1e-9)continue;n.normalize();for(const k of[I[i],I[i+1],I[i+2]])if(!N[k].some(m=>m.dot(n)>.999))N[k].push(n)}
  w.setAttribute('normal',new T.Float32BufferAttribute(N.flatMap(l=>{const s=new T.Vector3;l.forEach(n=>s.add(n));s.normalize();return[s.x,s.y,s.z]}),3));o.add(new T.Mesh(w,hullM))}return o};
export const pad=()=>canvas(1024,1024,g=>{const c=256;g.fillStyle=rgb(176,38,42);g.fillRect(0,0,1024,1024);g.lineJoin='miter';
  for(let i=0;i<3;i++)for(let j=0;j<3;j++){const x=i*c+c,y=j*c;g.fillStyle=rgb(22,100,190);g.fillRect(x,y,c,c);g.lineWidth=11;g.strokeStyle=rgb(46,142,226);g.beginPath();g.roundRect(x+58,y+58,c-116,c-116,26);g.stroke();g.fillStyle=INK;g.fillRect(x+90,y+90,c-180,c-180);g.lineWidth=7;g.strokeStyle=rgb(8,40,92);g.strokeRect(x,y,c,c)}
  g.lineWidth=18;g.strokeStyle=INK;g.strokeRect(c,0,3*c-8,3*c);
  const arrow=(x,y,a)=>{g.save();g.translate(x,y);g.rotate(a);g.beginPath();[[0,-86],[82,2],[36,2],[36,84],[-36,84],[-36,2],[-82,2]].forEach((p,i)=>g[i?'lineTo':'moveTo'](...p));g.closePath();g.lineWidth=26;g.strokeStyle=INK;g.stroke();g.fillStyle='#d6d7d3';g.fill();g.restore()};
  for(let i=0;i<3;i++){arrow(c*1.5+i*c,3.5*c,0);arrow(c*.5,c*.5+i*c,Math.PI/2)}arrow(c*.52,3.48*c,Math.PI/4)});
const skin=(col,dk)=>canvas(2048,1024,g=>{const X=d=>1024+d/180*1024,Y=v=>1024*(1-v);g.fillStyle=col;g.fillRect(0,0,2048,1024);g.lineJoin='miter';
  const poly=(p,f,w,s)=>{g.beginPath();p.forEach((q,i)=>g[i?'lineTo':'moveTo'](X(q[0]),Y(q[1])));g.closePath();if(f){g.fillStyle=f;g.fill()}if(w){g.lineWidth=w;g.strokeStyle=s||INK;g.stroke()}};
  g.lineWidth=9;g.strokeStyle=INK;for(const s of[-1,1]){g.beginPath();g.moveTo(X(s*72),Y(.50));g.lineTo(X(s*179),Y(.52));g.stroke()}
  poly([[-68,.675],[0,.655],[68,.675],[72,.45],[0,.435],[-72,.45]],dk,12);
  const w=g.createLinearGradient(0,Y(.665),0,Y(.44));w.addColorStop(0,'#8d9296');w.addColorStop(.22,'#e2e5e6');w.addColorStop(.4,'#fff');poly([[-57,.662],[0,.645],[57,.662],[57,.46],[0,.44],[-57,.46]],w,9);
  for(const s of[-1,1]){const x=X(s*17+1),y=Y(.548);g.fillStyle='#101214';g.beginPath();g.ellipse(x,y,42,88,0,0,7);g.fill();g.fillStyle='#fff';g.beginPath();g.moveTo(x-6,y+2);g.lineTo(x-62,y-52);g.lineTo(x-62,y+16);g.closePath();g.fill()}
  g.fillStyle='#101214';g.beginPath();g.ellipse(X(46),Y(.50),26,22,-.6,0,7);g.fill();
  for(const s of[-1,1])poly([[s*46,.475],[s*66,.475],[s*66,.24],[s*46,.24]],'#1b1b1d',0);
  g.fillStyle='#1b1b1d';g.fillRect(0,Y(.31),2048,Y(.235)-Y(.31));
  poly([[-19,.275],[19,.275],[22,.24],[17,.175],[-17,.175],[-22,.24]],'#f7dc00',10);
  poly([[-17,.835],[-8,.845],[0,.785],[8,.845],[17,.835],[4,.715],[-4,.715]],'#f7dc00',10)});
// body: a true cylinder between a half sphere and a shallower bowl
const body=(r,h,b=.72)=>{const p=[],k=24;for(let i=0;i<=k;i++){const a=Math.PI/2*i/k;p.push(new T.Vector2(Math.max(1e-4,r*Math.sin(a)),-h/2+r*b*(1-Math.cos(a))))}for(let i=0;i<=k;i++){const a=Math.PI/2*i/k;p.push(new T.Vector2(Math.max(1e-4,r*Math.cos(a)),h/2-r+r*Math.sin(a)))}const g=new T.LatheGeometry(p,64),v=g.attributes.position,u=g.attributes.uv;for(let i=0;i<v.count;i++)u.setY(i,(v.getY(i)+h/2)/h);return g};
// a solid of flat faces from rings of corners
export const loft=R=>{const n=R[0].length,v=[],I=[];R.forEach(r=>r.forEach(p=>v.push(...p)));for(let k=0;k+1<R.length;k++)for(let i=0;i<n;i++){const a=k*n+i,b=k*n+(i+1)%n;I.push(a,b,a+n,b,b+n,a+n)}for(const[k,f]of[[0,1],[R.length-1,0]])for(let i=1;i+1<n;i++)I.push(k*n,k*n+(f?i+1:i),k*n+(f?i:i+1));const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(v,3));g.setIndex(I);const t=new T.Vector3,c=new T.Vector3;g.computeVertexNormals();return g};
const foot=(w,l0,l1,y,c)=>[[-w+c,y,l1],[w-c,y,l1],[w,y,l1-c],[w,y,-l0+c],[w-c,y,-l0],[-w+c,y,-l0],[-w,y,-l0+c],[-w,y,l1-c]];
const bootG=loft([foot(.46,.52,.90,0,.20),foot(.46,.52,.90,.16,.20),foot(.40,.48,.80,.42,.20),foot(.28,.42,.34,.66,.14)]);
const oct=(r,y)=>[...Array(8)].map((_,i)=>{const a=-(i+.5)*Math.PI/4;return[r*Math.cos(a),y,r*Math.sin(a)]});
const handG=loft([oct(.17,-.38),oct(.33,-.20),oct(.35,.10),oct(.20,.36)]);
const shadowT=()=>canvas(128,128,g=>{const q=g.createRadialGradient(64,64,10,64,64,63);q.addColorStop(0,'rgba(14,34,10,.55)');q.addColorStop(.55,'rgba(14,34,10,.36)');q.addColorStop(1,'rgba(14,34,10,0)');g.fillStyle=q;g.fillRect(0,0,128,128)});
export const shadow=(S,p,w,d)=>{const s=new T.Mesh(new T.PlaneGeometry(w,d),new T.MeshBasicMaterial({map:shadowT(),transparent:true,depthWrite:false}));s.rotation.x=-Math.PI/2;s.position.copy(p);s.position.y+=.03;S.add(s)};
export const TEAM={red:['rgb(222,62,32)','rgb(150,28,34)'],blue:['rgb(56,110,182)','rgb(34,66,130)']};
export const skinOf=skin,bodyOf=body,bootOf=()=>bootG,handOf=()=>handG;export const buddy=(S,p,team,k,o)=>{const g=new T.Group();g.position.copy(p);g.scale.setScalar(k);g.rotation.y=o.yaw;
  const b=part(body(.72,2.56),lit({map:skin(...TEAM[team]),a:.84}));b.children.forEach(m=>m.rotation.y=Math.PI);b.position.y=1.98;b.rotation.set(o.pitch||0,0,o.roll||0);g.add(b);
  o.feet.forEach(f=>{const m=part(bootG,lit({color:'#26262a',a:.45}),{facet:true});m.rotation.set(f[3]||0,f[4]||0,0,'YXZ');m.position.set(f[0],f[1],f[2]);g.add(m)});
  o.hands.forEach(f=>{const m=part(handG,lit({color:'#fff',a:.80}),{facet:true});m.position.set(f[0],f[1],f[2]);m.rotation.z=f[3]||0;g.add(m)});
  if(o.gun){const q=new T.Group(),A=(r,l,c,z)=>{const m=part(loft([oct(r,-l/2),oct(r,l/2)]),lit({color:c,a:.6}),{facet:true});m.rotation.x=Math.PI/2;m.position.z=z;q.add(m)};A(.29,1.2,'#26297c',0);A(.13,.5,'#8c8f94',.8);A(.27,.75,'#26297c',1.3);A(.15,.5,'#a3a6aa',1.9);q.scale.set(1.1,1.1,.86);q.position.set(...o.gun);q.rotation.set(...o.gunr);g.add(q)}
  shadow(S,p.clone().add(new T.Vector3(.33*k,0,-.06*k)),2.8*k,2.4*k);S.add(g)};
export const POSE={gun:{pitch:.02,feet:[[.52,0,.75,0,.1],[-.35,.45,-.8,.7,0]],hands:[[1.14,1.72,.1,.1],[-1.14,1.75,.1,-.1]],gun:[-.86,1.75,.50],gunr:[.70,-.22,0]},walk:{roll:-.03,feet:[[-.62,.10,.2,.12,-.6],[.40,0,.55,0,.15]],hands:[[-1.08,2.15,.1,-.55],[.95,1.55,.75,-1.0]]}};
// crate of the 1999 pictures: red frame, sunken yellow panel. all straight
const crateT=(fr,dk,pn)=>canvas(256,256,g=>{g.fillStyle=fr;g.fillRect(0,0,256,256);g.fillStyle=dk;g.fillRect(54,54,148,148);g.fillStyle=pn;g.fillRect(68,68,134,134);g.lineWidth=7;g.strokeStyle=INK;g.strokeRect(54,54,148,148);g.lineWidth=6;g.strokeRect(0,0,256,256)});
export const CR={red:['rgb(206,44,34)','rgb(120,24,24)','rgb(238,186,30)'],blue:['rgb(36,96,190)','rgb(16,46,110)','rgb(120,190,240)']};
export const crate=(S,p,s,y,c,a=0)=>{const m=part(new T.BoxGeometry(s,s,s),lit({map:crateT(...CR[c]),a:.62}));m.position.copy(p);m.position.y+=s/2+y*s;m.rotation.y=a;if(!y)shadow(S,p.clone().add(new T.Vector3(s*.18,0,-s*.05)),s*1.7,s*1.6);S.add(m)};
// tree: eight-sided column, bevelled below and above, on a flared trunk
const ring=(n,r,y)=>[...Array(n)].map((_,i)=>{const a=-(i+.5)*2*Math.PI/n;return[r*Math.cos(a),y,r*Math.sin(a)]});
export const tree=(S,p,k,rot=0)=>{const g=new T.Group();g.position.copy(p);g.scale.setScalar(k);g.rotation.y=rot;
  g.add(part(loft([ring(6,.36,0),ring(6,.25,1.0)]),lit({color:'#7a3b28',a:.55}),{facet:true}));
  g.add(part(loft([ring(8,.30,.85),ring(8,.78,1.2),ring(8,.78,2.7),ring(8,.45,3.15)]),lit({color:'#079038',a:.50}),{facet:true}));
  shadow(S,p.clone().add(new T.Vector3(.2*k,0,0)),2.5*k,2.2*k);S.add(g)};
