// The buddies of the approved mock-up (same capsule, light rule and ink), with faces, poses, kinds and states.
import * as T from 'three';
import {mergeVertices} from '/node_modules/three/examples/jsm/utils/BufferGeometryUtils.js';
export const INK='#0d0d0e',R=.72,H=2.56,CY=1.98;
export const TEAM={blue:['#386eb6','#224282'],brown:['#a8623c','#6e3a24'],grey:['#7c7c8c','#50505f'],green:['#7fae3e','#4c6e26'],orange:['#ee7f1c','#a84c10'],pink:['#ee6f8c','#a83c5c'],purple:['#9238c0','#581e7e'],red:['#de3e20','#961c22'],yellow:['#eccb1c','#a07c0c'],white:['#e9ecee','#9aa2a8']};
export const ink={w:.012};   // the ink's width: a fraction of the picture's height
const hullM=new T.ShaderMaterial({side:T.BackSide,uniforms:{q:{value:new T.Vector2(.02,.02)}},vertexShader:`uniform vec2 q;void main(){vec4 p=projectionMatrix*modelViewMatrix*vec4(position,1.);vec3 n=normalize(normalMatrix*normal);vec2 d=n.xy;float l=length(d);p.xy+=(l>1e-5?d/max(l,.35):vec2(0.))*q*p.w;p.z+=.0004*p.w;gl_Position=p;}`,fragmentShader:`void main(){gl_FragColor=vec4(.05,.05,.055,1.);}`});
export const setInk=(px,w,h)=>hullM.uniforms.q.value.set(px*2/w,px*2/h);
export const canvas=(w,h,f)=>{const c=document.createElement('canvas');c.width=w;c.height=h;f(c.getContext('2d'));const t=new T.CanvasTexture(c);t.colorSpace=T.NoColorSpace;t.anisotropy=8;return t};
export const lit=o=>new T.ShaderMaterial({side:o.side??T.FrontSide,transparent:!!o.o,depthWrite:!o.o,uniforms:{t:{value:o.map||null},c:{value:new T.Color(o.color||'#fff')},a:{value:o.a??.8},o:{value:o.o||1}},vertexShader:`varying vec2 u;varying vec3 wn;void main(){u=uv;wn=mat3(modelMatrix)*normal;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}`,
 fragmentShader:`uniform sampler2D t;uniform vec3 c;uniform float a,o;varying vec2 u;varying vec3 wn;void main(){vec3 k=${o.map?'texture2D(t,u).rgb':'c'};float l=dot(normalize(wn),normalize(vec3(-.45,.75,.62)));gl_FragColor=vec4(k*mix(a,1.03,smoothstep(-.35,.85,l)),o);}`});
const flatten=g=>{const f=g.index?g.toNonIndexed():g.clone();f.computeVertexNormals();return f};
export const part=(geo,mat,{ink=true,facet=false}={})=>{const o=new T.Group();o.add(new T.Mesh(facet?flatten(geo):geo,mat));if(ink){const h=new T.BufferGeometry();h.setAttribute('position',geo.attributes.position.clone());if(geo.index)h.setIndex(geo.index.clone());const w=mergeVertices(h,1e-3),P=w.attributes.position,I=w.index.array,N=[...Array(P.count)].map(()=>[]),a=new T.Vector3,b=new T.Vector3,c=new T.Vector3;
  for(let i=0;i<I.length;i+=3){a.fromBufferAttribute(P,I[i]);b.fromBufferAttribute(P,I[i+1]);c.fromBufferAttribute(P,I[i+2]);const n=b.clone().sub(a).cross(c.clone().sub(a));if(n.length()<1e-9)continue;n.normalize();for(const k of[I[i],I[i+1],I[i+2]])if(!N[k].some(m=>m.dot(n)>.999))N[k].push(n)}
  w.setAttribute('normal',new T.Float32BufferAttribute(N.flatMap(l=>{const s=new T.Vector3;l.forEach(n=>s.add(n));s.normalize();return[s.x,s.y,s.z]}),3));o.add(new T.Mesh(w,hullM))}return o};
export const loft=R=>{const n=R[0].length,v=[],I=[];R.forEach(r=>r.forEach(p=>v.push(...p)));for(let k=0;k+1<R.length;k++)for(let i=0;i<n;i++){const a=k*n+i,b=k*n+(i+1)%n;I.push(a,b,a+n,b,b+n,a+n)}for(const[k,f]of[[0,1],[R.length-1,0]])for(let i=1;i+1<n;i++)I.push(k*n,k*n+(f?i+1:i),k*n+(f?i:i+1));const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(v,3));g.setIndex(I);g.computeVertexNormals();return g};
const ring=(n,r,y,sx=1,sz=1,ox=0,oz=0)=>[...Array(n)].map((_,i)=>{const a=-(i+.5)*2*Math.PI/n;return[ox+r*sx*Math.cos(a),y,oz+r*sz*Math.sin(a)]}),oct=(r,y)=>ring(8,r,y);

// ---------------------------------------------------------------- the face
// eyes: k pie | up (closed, happy) | down (closed, asleep) | x | swirl | wide | squeeze;  look = where the pie's cut points;
// lid = [height 0..1 cut from the top, slope inwards (+ angry, - sad)]; low = cut from below. brow = [slope, lift]
// mouth: k, x (degrees), v (height), s (size)
const P2=Math.PI*2;
export const slit=f=>f===FACE.scream?slit(FACE.scared):({...f,e:{...f.e,v:.565,ry:f.e.ry*(f.e.k==='wide'?.80:.84),brow:null},m:{k:'none',x:0,v:.5},x:(f.x||[]).filter(x=>x==='sweat')});
export const FACE={
 calm:{e:{ry:92},m:{k:'dot',x:45,v:.50}},
 happy:{e:{ry:80,v:.605,lowlid:.16},m:{k:'open',x:0,v:.462,s:.86}},
 smirk:{e:{ry:88,lid:[.10,.10]},m:{k:'smirk',x:43,v:.505}},
 focus:{e:{ry:86,lid:[.30,.30]},m:{k:'flat',x:43,v:.49,s:.9}},
 angry:{e:{ry:78,v:.60,lid:[.36,.50]},m:{k:'growl',x:0,v:.462,s:1}},
 evil:{e:{ry:74,v:.605,lid:[.34,.42]},m:{k:'grin',x:0,v:.467,s:1.15}},
 worry:{e:{ry:72,v:.592,brow:[-.45,20],look:[.6,-.2]},m:{k:'wavy',x:0,v:.462,s:.8},x:['sweat']},
 scared:{e:{k:'wide',ry:74,v:.60,brow:[-.5,12]},m:{k:'chatter',x:0,v:.458,s:.9},x:['sweat','sweat2']},
 scream:{e:{ry:58,rx:36,v:.638,brow:[-.5,10]},m:{k:'O',x:0,v:.487,s:1.25}},
 pain:{e:{k:'squeeze',ry:62,v:.60},m:{k:'growl',x:0,v:.462,s:.95}},
 sad:{e:{ry:80,v:.59,lid:[.24,-.42]},m:{k:'frown',x:0,v:.452,s:.8},x:['tear']},
 dizzy:{e:{k:'swirl',ry:66,v:.60},m:{k:'tongue',x:4,v:.462,s:.8}},
 sleep:{e:{k:'down',ry:60,v:.575},m:{k:'o',x:0,v:.462,s:.6}},
 surprise:{e:{ry:74,v:.592,brow:[0,10]},m:{k:'o',x:0,v:.455,s:1}},
 laugh:{e:{k:'up',ry:62,v:.61},m:{k:'open',x:0,v:.472,s:1.12}},
 wink:{e:{ry:88,v:.59,one:'up'},m:{k:'smirk',x:40,v:.49,s:1.15}},
 ko:{e:{k:'x',ry:58,v:.60},m:{k:'tongue',x:5,v:.462,s:.8}},
 effort:{e:{k:'squeeze',ry:54,v:.605},m:{k:'grin',x:0,v:.465,s:.85},x:['sweat']},
 cold:{e:{k:'wide',ry:72,v:.60,brow:[-.35,12]},m:{k:'chatter',x:0,v:.46,s:1},tint:'#cfe9f7'},
};
const X=d=>1024+d/180*1024,Y=v=>1024*(1-v);
const poly=(g,p,f,w,s)=>{g.beginPath();p.forEach((q,i)=>g[i?'lineTo':'moveTo'](X(q[0]),Y(q[1])));g.closePath();if(f){g.fillStyle=f;g.fill()}if(w){g.lineWidth=w;g.strokeStyle=s||INK;g.stroke()}};
const WIN=[[-58,.70],[0,.683],[58,.70],[58,.425],[0,.405],[-58,.425]];
const SLIT=[[-60,.655],[0,.628],[60,.655],[60,.478],[0,.457],[-60,.478]];
const eye=(g,f,s,k)=>{const e=f.e,kind=k||e.k||'pie',ry=e.ry*1.12,rx=e.rx||(kind==='pie'?ry*.52:ry*.62),x=X(s*(e.gap||17.5)+(kind==='pie'?1:0)),y=Y(e.v||.565);
  g.save();g.translate(x,y);g.lineCap='round';g.lineJoin='round';g.strokeStyle=g.fillStyle='#101214';
  if(kind==='pie'){const[lx,ly]=e.look||[-1,.55],L=Math.hypot(lx,ly)||1,a=Math.atan2(-ly/L,lx/L);
    g.save();
    if(e.lid){const[h,m]=e.lid,t=-ry+2*ry*h;g.beginPath();g.moveTo(-200,t-(-200)*-1*m*s*-1);g.lineTo(200,t-200*m*s);g.lineTo(200,400);g.lineTo(-200,400);g.closePath();g.clip()}
    if(e.lowlid){g.beginPath();g.rect(-200,-300,400,300+ry-2*ry*e.lowlid);g.clip()}
    const d=ry*1.5;g.beginPath();g.rect(-300,-300,600,600);g.moveTo(lx/L*2,-ly/L*4);g.lineTo(Math.cos(a-.42)*d,Math.sin(a-.42)*d);g.lineTo(Math.cos(a+.42)*d,Math.sin(a+.42)*d);g.closePath();g.clip('evenodd');
    g.beginPath();g.ellipse(0,0,rx,ry,0,0,P2);g.fill();g.restore();
    if(e.lid){const[h,m]=e.lid,t=-ry+2*ry*h,w=rx*1.38;g.lineWidth=21;g.beginPath();g.moveTo(-w,t+w*m*s);g.lineTo(w,t-w*m*s);g.stroke()}
  }else if(kind==='wide'){g.fillStyle='#fff';g.lineWidth=13;g.beginPath();g.ellipse(0,0,rx+10,ry,0,0,P2);g.fill();g.stroke();g.fillStyle='#101214';g.beginPath();g.ellipse(-s*8,8,15,21,0,0,P2);g.fill()}
  else if(kind==='up'||kind==='down'){const u=kind==='up'?1:-1;g.lineWidth=24;g.beginPath();g.moveTo(-ry*.78,u*ry*.32);g.quadraticCurveTo(0,-u*ry*.86,ry*.78,u*ry*.32);g.stroke()}
  else if(kind==='x'){g.lineWidth=25;for(const q of[-1,1]){g.beginPath();g.moveTo(-ry*.62,-q*ry*.72);g.lineTo(ry*.62,q*ry*.72);g.stroke()}}
  else if(kind==='squeeze'){g.lineWidth=24;g.beginPath();g.moveTo(s*ry*.66,-ry*.66);g.lineTo(-s*ry*.6,0);g.lineTo(s*ry*.66,ry*.66);g.stroke()}
  else if(kind==='swirl'){g.lineWidth=13;g.beginPath();for(let i=0;i<=90;i++){const t=i/90*P2*2.35,q=5+t/(P2*2.35)*ry*.86;g[i?'lineTo':'moveTo'](Math.cos(t*s)*q*.92,Math.sin(t*s)*q)}g.stroke()}
  if(e.brow){const[m,l]=e.brow,yy=-ry-l,w=rx*1.05+12;g.lineWidth=20;g.beginPath();g.moveTo(-w,yy+w*m*s*.9);g.lineTo(w,yy-w*m*s*.9);g.stroke()}
  g.restore()};
const RED='#d8382a';
const mouth=(g,m)=>{const s=(m.s||1)*1.16;g.save();g.translate(X(m.x),Y(m.v));g.scale(s,s);g.lineCap='round';g.lineJoin='round';g.strokeStyle=g.fillStyle='#101214';g.lineWidth=16;const p=f=>{g.beginPath();f();};
  const shape=(f,teeth,tongue)=>{g.beginPath();f();g.closePath();g.fillStyle='#101214';g.fill();g.save();g.clip();if(tongue){g.fillStyle=RED;g.beginPath();g.ellipse(...tongue,0,0,P2);g.fill()}if(teeth)teeth();g.restore();g.lineWidth=11;g.beginPath();f();g.closePath();g.stroke()};
  switch(m.k){
  case'dot':p(()=>g.ellipse(0,0,24,20,-.6,0,P2));g.fill();break;
  case'flat':p(()=>{g.moveTo(-26,6);g.lineTo(28,-6)});g.stroke();break;
  case'smirk':p(()=>{g.moveTo(-34,20);g.quadraticCurveTo(14,26,36,-26)});g.stroke();p(()=>{g.moveTo(20,-34);g.lineTo(52,-20)});g.lineWidth=12;g.stroke();break;
  case'wavy':p(()=>{g.moveTo(-72,10);for(let i=0;i<6;i++)g.lineTo(-48+i*24,i%2?16:-14);g.lineTo(90,8)});g.stroke();break;
  case'frown':p(()=>{g.moveTo(-54,22);g.quadraticCurveTo(0,-42,54,22)});g.stroke();break;
  case'o':p(()=>g.ellipse(0,0,24,28,0,0,P2));g.fill();break;
  case'O':shape(()=>g.ellipse(0,0,56,68,0,0,P2),null,[0,56,40,36]);break;
  case'open':shape(()=>{g.moveTo(-92,-34);g.quadraticCurveTo(0,-14,92,-34);g.quadraticCurveTo(70,50,0,50);g.quadraticCurveTo(-70,50,-92,-34)},()=>{g.fillStyle='#fff';g.beginPath();g.moveTo(-100,-50);g.lineTo(100,-50);g.lineTo(84,-10);g.quadraticCurveTo(0,8,-84,-10);g.fill()},[6,50,46,28]);break;
  case'grin':shape(()=>{g.moveTo(-104,-40);g.quadraticCurveTo(0,0,104,-40);g.quadraticCurveTo(84,42,0,42);g.quadraticCurveTo(-84,42,-104,-40)},()=>{g.fillStyle='#fff';g.fillRect(-120,-60,240,140);g.strokeStyle='#101214';g.lineWidth=8;g.beginPath();for(let i=-3;i<=3;i++){g.moveTo(i*28,-60);g.lineTo(i*26,60)}g.moveTo(-120,-10);g.quadraticCurveTo(0,30,120,-10);g.stroke()});break;
  case'growl':shape(()=>{g.moveTo(-80,34);g.quadraticCurveTo(-74,-34,0,-34);g.quadraticCurveTo(74,-34,80,34);g.quadraticCurveTo(0,14,-80,34)},()=>{g.fillStyle='#fff';g.fillRect(-120,-60,240,140);g.strokeStyle='#101214';g.lineWidth=8;g.beginPath();for(let i=-2;i<=2;i++){g.moveTo(i*28,-60);g.lineTo(i*30,60)}g.stroke()});break;
  case'chatter':shape(()=>g.roundRect(-74,-30,148,60,18),()=>{g.fillStyle='#fff';g.fillRect(-120,-60,240,140);g.strokeStyle='#101214';g.lineWidth=8;g.beginPath();g.moveTo(-80,0);for(let i=0;i<9;i++)g.lineTo(-64+i*17,i%2?9:-9);for(let i=-2;i<=2;i++){g.moveTo(i*27,-40);g.lineTo(i*27,40)}g.stroke()});break;
  case'tongue':p(()=>{g.moveTo(-58,-16);g.quadraticCurveTo(0,8,58,-20)});g.stroke();g.beginPath();g.moveTo(-6,-3);g.lineTo(-2,28);g.quadraticCurveTo(18,54,38,28);g.lineTo(38,-10);g.closePath();g.fillStyle=RED;g.fill();g.lineWidth=11;g.stroke();break}
  g.restore()};
const drop=(g,x,y,s)=>{g.save();g.translate(X(x),Y(y));g.scale(s,s);g.beginPath();g.moveTo(0,-34);g.quadraticCurveTo(26,2,20,16);g.arc(0,16,20,0,Math.PI);g.quadraticCurveTo(-26,2,0,-34);g.closePath();g.fillStyle='#7cc4f2';g.fill();g.lineWidth=9;g.strokeStyle='#101214';g.stroke();g.restore()};
const drawFace=(g,f,win=WIN,patch)=>{const w=g.createLinearGradient(0,Y(.70),0,Y(.42));if(f.tint){w.addColorStop(0,'#8fb4c8');w.addColorStop(.3,f.tint);w.addColorStop(1,f.tint)}else{w.addColorStop(0,'#8d9296');w.addColorStop(.16,'#e2e5e6');w.addColorStop(.3,'#fff')}
  poly(g,win,w,9);g.save();g.beginPath();win.forEach((q,i)=>g[i?'lineTo':'moveTo'](X(q[0]),Y(q[1])));g.clip();
  eye(g,f,-1);if(!patch)eye(g,f,1,f.e.one);mouth(g,f.m);
  if(patch){g.strokeStyle='#101214';g.lineWidth=17;g.beginPath();g.moveTo(X(-60),Y(.705));g.lineTo(X(17),Y(.60));g.lineTo(X(60),Y(.655));g.stroke();g.fillStyle='#101214';g.beginPath();g.moveTo(X(5),Y(.655));g.lineTo(X(32),Y(.635));g.quadraticCurveTo(X(34),Y(.52),X(20),Y(.505));g.quadraticCurveTo(X(6),Y(.52),X(5),Y(.655));g.fill()}
  for(const x of f.x||[]){if(x==='sweat')drop(g,45,.63,1.1);if(x==='sweat2')drop(g,-47,.60,.85);if(x==='tear')drop(g,-31,.485,.95)}g.restore();
  poly(g,win,null,10)};

// ---------------------------------------------------------------- the kinds' pictures
const zig=(g,v0,v1,n,col,dn)=>{g.fillStyle=col;g.beginPath();g.moveTo(0,dn?0:1024);for(let i=0;i<=n*2;i++)g.lineTo(i/(n*2)*2048,Y(i%2?v1:v0));g.lineTo(2048,dn?0:1024);g.closePath();g.fill();g.lineWidth=9;g.strokeStyle=INK;g.stroke()};
const vee=(g,c='#f7dc00')=>poly(g,[[-18,.868],[-8.5,.878],[0,.822],[8.5,.878],[18,.868],[4.5,.752],[-4.5,.752]],c,10);
const buckle=(g,c='#f7dc00')=>poly(g,[[-19,.275],[19,.275],[22,.24],[17,.175],[-17,.175],[-22,.24]],c,10);
const base=(g,col,dk,o={})=>{g.fillStyle=col;g.fillRect(0,0,2048,1024);if(o.dome){g.fillStyle=o.dome;g.fillRect(0,0,2048,Y(.51))}
  o.under&&o.under(g);
  g.lineWidth=9;g.strokeStyle=INK;for(const s of[-1,1]){g.beginPath();g.moveTo(X(s*72),Y(.50));g.lineTo(X(s*179.9),Y(.52));g.stroke()}
  if(!o.noframe)poly(g,[[-69,.715],[0,.695],[69,.715],[73,.415],[0,.392],[-73,.415]],o.frame||dk,12);
  if(!o.nostraps)for(const s of[-1,1])poly(g,[[s*46,.45],[s*66,.45],[s*66,.24],[s*46,.24]],'#1b1b1d',0);
  if(!o.nobelt){g.fillStyle=o.belt||'#1b1b1d';g.fillRect(0,Y(.31),2048,Y(.235)-Y(.31));if(o.belt){g.lineWidth=9;g.strokeStyle=INK;g.strokeRect(-20,Y(.31),2100,Y(.235)-Y(.31))}}};
const cross=(g,x,v,s)=>{g.save();g.translate(X(x),Y(v));g.fillStyle='#d92b22';g.strokeStyle=INK;g.lineWidth=10;g.beginPath();const a=s*.34;[[-a,-s],[a,-s],[a,-a],[s,-a],[s,a],[a,a],[a,s],[-a,s],[-a,a],[-s,a],[-s,-a],[-a,-a]].forEach((p,i)=>g[i?'lineTo':'moveTo'](...p));g.closePath();g.fill();g.stroke();g.restore()};
const PIC={
 trooper(g,f,c,d){base(g,c,d);drawFace(g,f);buckle(g);vee(g,c===TEAM.yellow[0]?'#f4f4f0':undefined)},
 hurt(g,f,c,d){base(g,c,d);drawFace(g,f);buckle(g);vee(g);   // bandage round the helmet, plaster, dents
  g.save();g.translate(X(0),Y(.79));for(const[r,y]of[[-.10,-6],[.09,14]]){g.save();g.rotate(r);g.fillStyle='#f3f1e6';g.fillRect(-1100,y-30,2200,52);g.lineWidth=8;g.strokeStyle=INK;g.strokeRect(-1100,y-30,2200,52);g.restore()}g.restore();
  g.save();g.translate(X(30),Y(.345));g.rotate(-.5);g.fillStyle='#f0c9a0';g.beginPath();g.roundRect(-46,-17,92,34,14);g.fill();g.lineWidth=8;g.stroke();g.restore()},
 commando(g,f,c,d){base(g,c,d,{frame:'#1b1b1d',under(g){let s=7;const r=()=>(s=s*16807%2147483647)/2147483647;g.fillStyle=d;for(let i=0;i<46;i++){const x=r()*2048,y=r()*1024,a=r()*3;for(let k=0;k<3;k++){g.beginPath();g.ellipse(x+k*30-30,y+(k%2)*22,44+r()*26,24+r()*14,a,0,P2);g.fill()}}}});
  drawFace(g,f);poly(g,[[-40,.402],[40,.402],[0,.285]],'#d92b22',10);buckle(g);
  g.save();g.translate(X(0),Y(.80));g.scale(1.3,1.3);g.lineWidth=9;g.strokeStyle=INK;g.fillStyle='#f4f4f0';g.beginPath();g.roundRect(-26,14,52,40,8);g.fill();g.stroke();g.beginPath();g.ellipse(0,-12,56,44,0,0,P2);g.fill();g.stroke();g.fillStyle=INK;for(const s of[-1,1]){g.beginPath();g.ellipse(s*22,-8,14,16,0,0,P2);g.fill()}g.fillRect(-10,26,6,26);g.fillRect(6,26,6,26);g.restore()},
 ninja(g,f,c,d){base(g,'#232327','#232327',{noframe:1,nostraps:1,nobelt:1});g.lineWidth=9;g.strokeStyle=INK;g.fillStyle=c;g.fillRect(0,Y(.435),2048,Y(.30)-Y(.435));g.strokeRect(-20,Y(.435),2100,Y(.30)-Y(.435));
  g.fillStyle='#e9b81c';g.fillRect(0,Y(.285),2048,46);g.strokeRect(-20,Y(.285),2100,46);
  poly(g,[[-66,.668],[0,.64],[66,.668],[66,.468],[0,.446],[-66,.468]],'#8c9094',10);drawFace(g,slit(f),SLIT)},
 cyborg(g,f,c,d){base(g,c,d,{dome:'#232327',frame:'#232327'});const M='#9aa3ab',m='#6b747c';
  const h=[[0,1.02],[0,.40],[74,.415],[74,.52],[180,.52],[180,1.02]];poly(g,h,M,10);g.strokeStyle=m;g.lineWidth=9;g.beginPath();g.moveTo(X(118),Y(.52));g.lineTo(X(118),Y(1));g.moveTo(X(0),Y(.80));g.lineTo(X(180),Y(.80));g.stroke();
  drawFace(g,f);g.save();g.beginPath();[[0,.72],[60,.72],[60,.40],[0,.38]].forEach((q,i)=>g[i?'lineTo':'moveTo'](X(q[0]),Y(q[1])));g.closePath();g.clip();poly(g,[[2,.683],[58,.70],[58,.425],[2,.405]],M,10);
  // the red eye keeps the lid of the other one, so the metal half has an expression too
  const e=f.e,k=e.k||'pie',y=Y(e.v||.565),x=X(18.5),w=/up|down|x|squeeze|swirl/.test(k);g.fillStyle='#4a5157';g.beginPath();g.ellipse(x,y,66,62,0,0,P2);g.fill();g.lineWidth=10;g.strokeStyle=INK;g.stroke();g.fillStyle=w?'#7c1a14':'#f0321e';g.beginPath();g.ellipse(x,y,k==='wide'?46:38,w?10:k==='wide'?44:36,0,0,P2);g.fill();if(!w){g.fillStyle='#ffd0c0';g.beginPath();g.arc(x-12,y-12,9,0,P2);g.fill()}
  if(e.lid){const[H,S]=e.lid,t=y-62+124*H;g.fillStyle=M;g.beginPath();g.moveTo(x-90,t+90*S);g.lineTo(x+90,t-90*S);g.lineTo(x+90,y-120);g.lineTo(x-90,y-120);g.fill();g.lineWidth=19;g.lineCap='round';g.beginPath();g.moveTo(x-72,t+72*S);g.lineTo(x+72,t-72*S);g.stroke()}
  g.restore();mouth(g,{...f.m,x:f.m.x>20?-42:f.m.x});g.lineWidth=10;g.strokeStyle=INK;g.beginPath();g.moveTo(X(0),Y(.99));g.lineTo(X(0),Y(.69));g.stroke();
  for(const v of[.745,.80,.855,.905])for(const q of[0]){g.beginPath();g.arc(X(q),Y(v),15,0,P2);g.fillStyle='#e9b81c';g.fill();g.lineWidth=8;g.stroke()}
  for(let i=0;i<4;i++){g.beginPath();g.roundRect(X(-15)+i*44,Y(.385),44,34,8);g.fillStyle=i%2?'#b98a12':'#e9b81c';g.fill();g.lineWidth=7;g.stroke()}buckle(g)},
 medic(g,f,c,d){base(g,c,d,{dome:'#eef0f1',frame:'#c4ccd2',under(g){g.fillStyle='#eef0f1';g.fillRect(0,0,2048,Y(.415));g.lineWidth=10;g.strokeStyle=INK;g.strokeRect(-20,-20,2100,Y(.415)+20)}});drawFace(g,f);buckle(g);cross(g,0,.805,66)},
 stealth(g,f,c,d){base(g,c,d,{noframe:1,nostraps:1,nobelt:1});const zz=(v,a,to)=>{g.fillStyle='#1b1b1d';g.beginPath();const n=20;for(let i=0;i<=n;i++)g[i?'lineTo':'moveTo'](i/n*2048,Y(v+(i%2?a:0)));if(to)g.lineTo(2048,1024),g.lineTo(0,1024);else for(let i=n;i>=0;i--)g.lineTo(i/n*2048,Y(v-.045+(i%2?a:0)));g.closePath();g.fill()};zz(.36,.05);zz(.20,.05,1);
  g.lineJoin='round';const o=[...Array(40)].map((_,i)=>{const a=i/40*P2;return[Math.sign(Math.cos(a))*Math.abs(Math.cos(a))**.62*60,.562+Math.sign(Math.sin(a))*Math.abs(Math.sin(a))**.7*.092]});poly(g,o.map(([a,b])=>[a*1.13,.562+(b-.562)*1.28]),d,10);drawFace(g,slit(f),o);buckle(g)},
 superb(g,f,c,d){base(g,c,d,{dome:'#232327',noframe:1,nostraps:1,nobelt:1,under(g){g.fillStyle='#232327';g.fillRect(0,0,2048,Y(.41))}});g.fillStyle='#1b1b1d';g.fillRect(0,Y(.165),2048,34);
  drawFace(g,f,[[-44,.70],[0,.683],[44,.70],[62,.425],[0,.405],[-62,.425]]);poly(g,[[-42,.385],[42,.385],[50,.315],[0,.10],[-50,.315]],'#e9b81c',12);poly(g,[[-17,.345],[17,.345],[21,.31],[0,.215],[-21,.31]],c,9)},
 eskimo(g,f){base(g,'#c8362a','#7c1a1c',{noframe:1,nostraps:1,nobelt:1});g.lineWidth=9;g.strokeStyle=INK;g.beginPath();g.moveTo(X(0),Y(.39));g.lineTo(X(0),Y(.02));g.stroke();for(const v of[.33,.23]){g.save();g.translate(X(0),Y(v));g.fillStyle='#d9a050';g.beginPath();g.roundRect(-46,-15,92,30,14);g.fill();g.stroke();g.restore()}
  g.fillStyle='#dcb988';g.fillRect(0,Y(.15),2048,60);g.strokeRect(-20,Y(.15),2100,60);drawFace(g,f)},
 legion(g,f){base(g,'#2f4f9c','#1c2f66',{nostraps:1,belt:'#8a5a2c'});drawFace(g,f);poly(g,[[-50,.40],[50,.40],[30,.32],[-30,.32]],'#d92b22',9);for(const s of[-1,1])for(const v of[.21,.14]){g.beginPath();g.arc(X(s*14),Y(v),13,0,P2);g.fillStyle='#e9b81c';g.fill();g.lineWidth=7;g.stroke()}for(const s of[-1,1])poly(g,[[s*66,.45],[s*92,.45],[s*20,.24],[s*2,.24]],s>0?'#f0ece0':null,s>0?9:0)},
 yeti(g,f){base(g,'#9fc4dc','#5f8eae',{noframe:1,nostraps:1,nobelt:1,under(g){zig(g,.30,.24,16,'#c4dcea');g.strokeStyle='#5f8eae';g.lineWidth=12;g.lineCap='round';let s=11;const r=()=>(s=s*16807%2147483647)/2147483647;for(let i=0;i<70;i++){const x=r()*2048,y=r()*960;g.beginPath();g.moveTo(x-16,y);g.lineTo(x,y+26);g.lineTo(x+16,y);g.stroke()}}});
  const p=[];for(let i=0;i<=12;i++)p.push([-62+i*124/12,i%2?.735:.690]);for(let i=0;i<=12;i++)p.push([62-i*124/12,i%2?.37:.418]);poly(g,p,'#e8f2f8',10);const q=p.map(([a,b])=>[a*.9,b>.5?Math.min(b,.70)-.006:Math.max(b,.412)+.006]);drawFace(g,f,q)},
 baywatch(g,f){base(g,'#d9301f','#8c1a16',{noframe:1,nostraps:1,nobelt:1,under(g){g.fillStyle='#f0c9a0';g.fillRect(0,Y(.72),2048,1024)}});
  poly(g,[[-70,.40],[-46,.40],[-30,.33],[30,.33],[46,.40],[70,.40],[80,.30],[180,.30],[180,-.1],[-180,-.1],[-180,.30],[-80,.30]],'#d9301f',10);drawFace(g,f);
  g.fillStyle='#f4cf2e';g.beginPath();g.moveTo(0,0);g.lineTo(0,Y(.45));g.lineTo(X(-66),Y(.45));const h=[[-62,.72],[-44,.655],[-34,.725],[-16,.67],[-6,.735],[16,.675],[30,.735],[48,.66],[62,.72],[66,.45]];h.forEach(q=>g.lineTo(X(q[0]),Y(q[1])));g.lineTo(2048,Y(.45));g.lineTo(2048,0);g.fill();g.lineWidth=11;g.strokeStyle=INK;g.stroke();
  cross(g,0,.22,34)},
};
const geo=(()=>{const p=[],k=24,b=.72;for(let i=0;i<=k;i++){const a=Math.PI/2*i/k;p.push(new T.Vector2(Math.max(1e-4,R*Math.sin(a)),-H/2+R*b*(1-Math.cos(a))))}for(let i=0;i<=k;i++){const a=Math.PI/2*i/k;p.push(new T.Vector2(Math.max(1e-4,R*Math.cos(a)),H/2-R+R*Math.sin(a)))}const g=new T.LatheGeometry(p,64),v=g.attributes.position,u=g.attributes.uv;for(let i=0;i<v.count;i++)u.setY(i,(v.getY(i)+H/2)/H);return g})();
const foot=(w,l0,l1,y,c)=>[[-w+c,y,l1],[w-c,y,l1],[w,y,l1-c],[w,y,-l0+c],[w-c,y,-l0],[-w+c,y,-l0],[-w,y,-l0+c],[-w,y,l1-c]];
const bootG=loft([foot(.46,.52,.90,0,.20),foot(.46,.52,.90,.16,.20),foot(.40,.48,.80,.42,.20),foot(.28,.42,.34,.66,.14)]);
// mitten: the mock-up's hand with a thumb; local y = towards the finger tips
const palmG=loft([oct(.19,-.36),oct(.33,-.18),oct(.35,.10),oct(.22,.38)]),thumbG=loft([oct(.07,-.18),oct(.125,-.06),oct(.12,.14),oct(.06,.24)]);
const hand=(col='#fff',side=1)=>{const g=new T.Group();g.add(part(palmG,lit({color:col,a:.80}),{facet:true}));const t=part(thumbG,lit({color:col,a:.80}),{facet:true});t.position.set(.31*side,.06,.08);t.rotation.z=-.62*side;g.add(t);return g};
const put=(m,p)=>{m.position.set(p[0],p[1],p[2]);m.rotation.set(p[3]||0,p[4]||0,p[5]||0,'YXZ');return m};
const surf=(d,v,e=0)=>{const y=(v-.5)*H,t=(y-(H/2-R))/R,r=(t>0?R*Math.sqrt(Math.max(0,1-t*t)):R)+e,a=d*Math.PI/180;return new T.Vector3(r*Math.sin(a),y,r*Math.cos(a))};
export const gun=(c1='#26297c')=>{const q=new T.Group(),A=(r,l,c,z)=>{const m=part(loft([oct(r,-l/2),oct(r,l/2)]),lit({color:c,a:.6}),{facet:true});m.rotation.x=Math.PI/2;m.position.z=z;q.add(m)};A(.29,1.2,c1,0);A(.13,.5,'#8c8f94',.8);A(.27,.75,c1,1.3);A(.15,.5,'#a3a6aa',1.9);q.scale.set(1.1,1.1,.86);return q};
const crateT=canvas(256,256,g=>{g.fillStyle='rgb(206,44,34)';g.fillRect(0,0,256,256);g.fillStyle='rgb(120,24,24)';g.fillRect(54,54,148,148);g.fillStyle='rgb(238,186,30)';g.fillRect(68,68,134,134);g.lineWidth=7;g.strokeStyle=INK;g.strokeRect(54,54,148,148);g.lineWidth=6;g.strokeRect(0,0,256,256)});
export const crate=s=>part(new T.BoxGeometry(s,s,s),lit({map:crateT,a:.62}));
const flame=(s,x,y,z,r=0)=>{const g=new T.Group();const f=(k,c)=>part(loft([ring(6,.12*k,-.32*k),ring(6,.30*k,-.05*k),ring(6,.20*k,.30*k,1,1,.06*k),ring(6,.02*k,.78*k,1,1,-.04*k)]),lit({color:c,a:.94}),{facet:true,ink:c!=='#ffd93a'});g.add(f(1,'#f4701c'));const i=f(.62,'#ffd93a');i.position.set(-.02,-.06,.17);g.add(i);g.scale.setScalar(s);g.position.set(x,y,z);g.rotation.z=r;return g};
export const sprite=(w,h,p,draw)=>{const m=new T.Mesh(new T.PlaneGeometry(w,h),new T.MeshBasicMaterial({map:canvas(256,256*h/w|0,draw),transparent:true,depthWrite:false}));m.position.set(...p);m.renderOrder=5;m.userData.bb=1;return m};
const star=(p,s)=>sprite(s,s,p,g=>{g.beginPath();for(let i=0;i<10;i++){const a=-Math.PI/2+i*Math.PI/5,r=i%2?46:108;g.lineTo(128+r*Math.cos(a),128+r*Math.sin(a))}g.closePath();g.lineJoin='round';g.fillStyle='#ffd93a';g.fill();g.lineWidth=20;g.strokeStyle=INK;g.stroke()});
const zed=(p,s)=>sprite(s,s,p,g=>{g.font='900 220px Arial, sans-serif';g.textAlign='center';g.textBaseline='middle';g.lineJoin='round';g.lineWidth=36;g.strokeStyle=INK;g.strokeText('Z',128,138);g.fillStyle='#fff';g.fillText('Z',128,138)});
const smoke=(p,s)=>sprite(s,s*1.7,p,g=>{g.lineCap='round';for(const[w,c]of[[44,INK],[24,'#b9bcc0']]){g.lineWidth=w;g.strokeStyle=c;g.beginPath();g.moveTo(120,400);g.bezierCurveTo(30,320,220,250,120,170);g.bezierCurveTo(60,110,180,80,140,34);g.stroke()}});
const burst=(p,s,c='#ffd93a')=>sprite(s,s,p,g=>{g.beginPath();for(let i=0;i<18;i++){const a=i*Math.PI/9+.1,r=i%2?62:114;g.lineTo(128+r*Math.cos(a),128+r*Math.sin(a))}g.closePath();g.lineJoin='miter';g.fillStyle=c;g.fill();g.lineWidth=13;g.strokeStyle=INK;g.stroke();g.beginPath();for(let i=0;i<18;i++){const a=i*Math.PI/9+.1,r=i%2?28:58;g.lineTo(128+r*Math.cos(a),128+r*Math.sin(a))}g.closePath();g.fillStyle='#fff';g.fill()});
const anger=(p,s)=>sprite(s,s,p,g=>{g.lineCap='round';for(const[w,c]of[[52,INK],[28,'#e23a26']]){g.lineWidth=w;g.strokeStyle=c;for(let i=0;i<4;i++){g.save();g.translate(128,128);g.rotate(i*Math.PI/2);g.beginPath();g.moveTo(24,-88);g.quadraticCurveTo(26,-26,88,-24);g.stroke();g.restore()}}});
const shT=canvas(128,128,g=>{const q=g.createRadialGradient(64,64,10,64,64,63);q.addColorStop(0,'rgba(14,34,10,.55)');q.addColorStop(.55,'rgba(14,34,10,.36)');q.addColorStop(1,'rgba(14,34,10,0)');g.fillStyle=q;g.fillRect(0,0,128,128)});
const shadow=(w,d,x=.33,z=-.06)=>{const s=new T.Mesh(new T.PlaneGeometry(w,d),new T.MeshBasicMaterial({map:shT,transparent:true,depthWrite:false}));s.rotation.x=-Math.PI/2;s.position.set(x,.02,z);return s};
// things worn: built in the body's own frame
const WEAR={
 ninja(b,c){const k=new T.Group();   // katana across the back, gold belt's knot
   const m=(R,o)=>part(loft(R),lit(o),{facet:true});k.add(m([ring(6,.10,-1.05),ring(6,.12,.45)],{color:'#3a3a44',a:.55}));const t=m([ring(8,.24,.45,1,.7),ring(8,.24,.53,1,.7)],{color:'#e9b81c',a:.7});k.add(t);k.add(m([ring(6,.085,.53),ring(6,.095,1.12)],{color:'#b8322a',a:.6}));k.position.set(.12,.28,-.86);k.rotation.z=-.72;b.add(k);
   for(const[x,r,l]of[[-.02,.35,.62],[.10,-.25,.5]]){const e=m([ring(4,.09,-l,1.1,.45),ring(4,.07,0,1,.45)],{color:'#e9b81c',a:.7});e.position.copy(surf(8,.27,.03));e.position.x+=x;e.rotation.set(-.12,.1,r);b.add(e)}const n=m([oct(.10,-.09),oct(.13,0),oct(.10,.09)],{color:'#e9b81c',a:.74});n.position.copy(surf(9,.265,.05));b.add(n)},
 commando(b){const f=(x0,x1,y0,y1,z0,z1,c)=>part(loft([[[x0+.08,y0,z1],[x1-.08,y0,z1],[x1,y0,z0],[x0,y0,z0]],[[x0+.08,y1,z1],[x1-.08,y1,z1],[x1,y1,z0],[x0,y1,z0]]]),lit({color:c,a:.55}),{facet:true});b.add(f(-.56,.56,-.72,.42,-1.18,-.60,'#2b2b30'));b.add(f(-.60,.60,.20,.50,-1.24,-.60,'#3c3c44'));b.add(f(-.34,.34,-.60,-.12,-1.36,-1.10,'#3c3c44'))},
 cyborg(b){const m=part(loft([oct(.17,-.05),oct(.17,.12)]),lit({color:'#9aa3ab',a:.6}),{facet:true});m.position.copy(surf(90,.60,-.02));m.rotation.z=-Math.PI/2;b.add(m)},
 superb(b,c,d){const n=10,A=[],B=[];const row=(v,r,w,y0)=>[...Array(n+1)].map((_,i)=>{const a=(180-w+2*w*i/n)*Math.PI/180,q=r+(i%2?.05:0)*(v?1:0);return[q*Math.sin(a),y0,q*Math.cos(a)]});const rows=[row(0,.80,88,.02),row(1,1.0,72,-.62),row(1,1.32,60,-1.25),row(1,1.72,52,-1.72)];const v=[],I=[];rows.forEach(r=>r.forEach(p=>v.push(...p)));const m=n+1;for(let k=0;k<3;k++)for(let i=0;i<n;i++){const a=k*m+i;I.push(a,a+m,a+1,a+1,a+m,a+m+1)}
   const N=v.length/3;rows.forEach(r=>r.forEach(p=>v.push(p[0]*.95,p[1]+.01,p[2]*.95)));const J=[...I];for(let i=0;i<J.length;i+=3)I.push(J[i]+N,J[i+2]+N,J[i+1]+N);const rim=[];for(let i=0;i<=n;i++)rim.push(i);for(let k=1;k<4;k++)rim.push(k*m+n);for(let i=n-1;i>=0;i--)rim.push(3*m+i);for(let k=2;k>0;k--)rim.push(k*m);rim.forEach((a,i)=>{const c=rim[(i+1)%rim.length];I.push(a,c,a+N,c,c+N,a+N)});
   const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(v,3));g.setIndex(I);g.computeVertexNormals();b.add(part(g,lit({color:'#d8382a',a:.62}),{facet:true}))},
 eskimo(b){const pts=[];const add=(d,v)=>pts.push(surf(d,v,.02));for(let i=0;i<=8;i++)add(-64+i*16,.725-.018*Math.sin(i/8*Math.PI));for(let i=1;i<5;i++)add(66,.725-i*.066);for(let i=0;i<=8;i++)add(64-i*16,.40-.018*Math.sin(i/8*Math.PI));for(let i=1;i<5;i++)add(-66,.40+i*.066);pts.forEach((p,i)=>{const m=part(new T.IcosahedronGeometry(i%2?.15:.175,0),lit({color:'#dcb988',a:.74}),{facet:true});m.position.copy(p);m.rotation.set(i,i*2,0);b.add(m)})},
 legion(b){const w=lit({color:'#f0ece0',a:.74});const y=(.735-.5)*H;const k=part(loft([ring(16,.775,y),ring(16,.70,y+.62)]),w,{facet:true});b.add(k);const bd=part(loft([ring(16,.80,y-.01),ring(16,.785,y+.15)]),lit({color:'#26262a',a:.6}),{facet:true});b.add(bd);
   const top=part(loft([ring(16,.71,y+.60),ring(16,.70,y+.68)]),lit({color:'#d8382a',a:.7}),{facet:true});b.add(top);
   const sweep=(a0,a1,n,f)=>loft([...Array(n+1)].map((_,i)=>{const a=(a0+(a1-a0)*i/n)*Math.PI/180;return f(a).map(([r,h])=>[r*Math.sin(a),h,r*Math.cos(a)])}));
   b.add(part(sweep(68,-68,12,a=>{const e=.80+.40*Math.cos(a*1.3);return[[.74,y+.06],[e,y-.09],[e,y-.14],[.74,y]]}),lit({color:'#26262a',a:.6}),{facet:true}));
   b.add(part(sweep(282,78,12,()=>[[.76,y+.04],[.81,y+.04],[1.0,y-.95],[.95,y-.95]]),lit({color:'#f0ece0',a:.74}),{facet:true}))},
 yeti(b){for(const[d,v,s,r]of[[0,.985,1,0],[-90,.955,.85,.55],[90,.955,.85,-.55],[180,.93,.8,0],[-120,.62,.7,1.5],[120,.62,.7,-1.5],[-100,.40,.7,1.7],[100,.40,.7,-1.7]]){const m=part(loft([ring(5,.20,-.08),ring(5,.12,.18),ring(5,.01,.42)]),lit({color:'#9fc4dc',a:.74}),{facet:true});m.position.copy(surf(d,v,-.04));m.rotation.z=r;m.scale.setScalar(s);b.add(m)}},
 baywatch(b){for(const[d,v,r]of[[20,.985,-.5],[-20,.985,.1]]){const m=part(loft([ring(5,.22,-.10),ring(5,.15,.18,1,1,.10),ring(5,.02,.40,1,1,.30)]),lit({color:'#f4cf2e',a:.72}),{facet:true});m.position.copy(surf(d,v,-.06));m.rotation.z=r;b.add(m)}},
};
// o: kind, team, face, b {p pitch, r roll, y yaw, sy stretch, up lift}, feet, hands ([x,y,z,rx,ry,rz]), extra(g, body)
export const buddy=(o)=>{const g=new T.Group(),[c,d]=TEAM[o.team||'red'],k=o.kind||'trooper',f=typeof o.face==='string'?FACE[o.face]:o.face,B=o.b||{};
  const b=new T.Group();const m=part(geo,lit({map:canvas(2048,1024,x=>{x.lineJoin='miter';(PIC[o.pic||k])(x,f,c,d)}),a:.84}));m.children.forEach(q=>q.rotation.y=Math.PI);b.add(m);WEAR[k]&&WEAR[k](b,c,d);
  const sy=B.sy||1;b.scale.set(1/Math.sqrt(sy),sy,1/Math.sqrt(sy));b.position.set(B.x||0,CY+(B.up||0)+(sy-1)*H/2,B.z||0);b.rotation.set(B.p||0,B.y||0,B.r||0,'YXZ');g.add(b);
  (o.feet||[[-.5,0,.1,0,-.2],[.5,0,.1,0,.2]]).forEach(p=>g.add(put(part(bootG,lit({color:'#26262a',a:.45}),{facet:true}),p)));
  (o.hands||[[-1.06,1.62,.2,-.15,0,2.95],[1.06,1.62,.2,-.15,0,-2.95]]).forEach((p,i)=>{const[x,y,z,rx=0,ry=0,rz=0]=p,q=Math.abs(ry)>2?ry-Math.PI:ry,w=Math.abs(ry)>2?-rz:rz;g.add(put(hand(o.glove,(i?-1:1)*(Math.cos(w)>0?1:-1)),[x,y,z,rx,q,w]))});
  if(!o.noshadow)g.add(shadow(...(o.sh||[2.8,2.4])));o.extra&&o.extra(g,b);g.rotation.y=o.yaw||0;g.position.set(...(o.at||[0,0,0]));return g};
export const FX={flame,star,zed,smoke,burst,anger,crate,gun,put,part,lit,loft,ring,bootG,hand,shadow,sprite};
