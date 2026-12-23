// m3.js - second drawing of the power-ups and effects: solids in the light of the crates, and effects in the manner of the caramel ground
import * as T from 'three';
import {part,lit,loft,shadow,W,H} from '/parts.js';
const PI=Math.PI,TAU=2*PI,V=(x,y,z)=>new T.Vector3(x,y,z);
export const mix=(a,b,t)=>a+(b-a)*t,cl=(x,a=0,b=1)=>Math.min(b,Math.max(a,x)),ease=t=>1-(1-cl(t))**3;
const shape=p=>{const s=new T.Shape;p.forEach((q,i)=>s[i?'lineTo':'moveTo'](...q));s.closePath();return s};
// flat outline -> solid with cut edges, centred on z
const slab=(s,d,b=.05,cs=10)=>{const g=new T.ExtrudeGeometry(Array.isArray(s)?shape(s):s,{depth:d-2*b,bevelEnabled:true,bevelThickness:b,bevelSize:b,bevelOffset:-b,bevelSegments:1,curveSegments:cs});g.translate(0,0,-d/2+b);g.deleteAttribute('uv');return g};
const lathe=(p,n=40)=>{const g=new T.LatheGeometry(p.map(q=>new T.Vector2(Math.max(1e-4,q[0]),q[1])),n);return g};
const M=(g,geo,c,a=.52,o={},p,r)=>{const m=part(geo,lit({color:c,a}),o);if(p)m.position.set(...p);if(r)m.rotation.set(...r);g.add(m);return m};
const F={facet:true},Y='#ffcc1c',O='#f5801e',RD='#d9332a',BL='#2f78d8',ST='#b4c0cd',DK='#30333a',WH='#f6f7f8',MG='#ea36d2',PU='#8644dc',GR='#2fc13a';
const starPts=(n,R,r,a0=PI/2)=>[...Array(2*n)].map((_,i)=>{const q=i%2?r:R,a=a0+i*PI/n;return[q*Math.cos(a),q*Math.sin(a)]});
const pyr=(pts,h)=>{const v=[],n=pts.length;for(let i=0;i<n;i++){const a=pts[i],b=pts[(i+1)%n];v.push(...a,0,...b,0,0,0,h,...b,0,...a,0,0,0,-h)}const g=new T.BufferGeometry;g.setAttribute('position',new T.Float32BufferAttribute(v,3));g.computeVertexNormals();return g};
const arrowP=(k,x=0,y=0)=>[[0,.62],[.55,.04],[.24,.04],[.24,-.52],[-.24,-.52],[-.24,.04],[-.55,.04]].map(p=>[x+p[0]*k,y+p[1]*k]);
// every model: about 2 units high, centre at the origin, front to +z
export const P3={
 'speed-up':g=>M(g,pyr(starPts(4,1.12,.42),.42),Y,.45,F),
 'gun-frenzy':g=>{M(g,slab(arrowP(1.3,0,.16),.5,.09),Y,.5,F);for(const s of[-1,1])M(g,slab(arrowP(.72,s*.82,-.42),.42,.07),O,.5,F)},
 'pumped-up':g=>{const p=[],R=.74,y=.28,a0=-.72;p.push([.16,-.80]);for(let i=0;i<=30;i++){const a=mix(a0,PI/2,i/30);p.push([R*Math.cos(a),y+R*Math.sin(a)*1.03])}M(g,lathe(p,48),MG,.42);M(g,lathe([[0,-1.06],[.26,-1.04],[.13,-.84],[.13,-.78],[0,-.78]],12),'#b01fa0',.5,F);g.rotation.z=.3},
 'ammo-cache':g=>{for(const[x,z,y]of[[-.44,.12,-.1],[.44,-.12,.16]]){M(g,lathe([[0,-.8],[.40,-.8],[.40,.12],[0,.12]],16),RD,.45,F,[x,y,z]);M(g,lathe([[0,-.94],[.44,-.94],[.44,-.74],[0,-.74]],16),Y,.45,F,[x,y,z]);const p=[[0,.12],[.35,.12],[.35,.42]];for(let i=1;i<=8;i++)p.push([.35*Math.cos(i*PI/16),.42+.42*Math.sin(i*PI/16)]);M(g,lathe(p,16),Y,.45,F,[x,y,z])}},
 'shield':g=>{const o=k=>[[0,1.02],[.84,.74],[.84,-.12],[.52,-.66],[0,-1.06],[-.52,-.66],[-.84,-.12],[-.84,.74]].map(p=>[p[0]*k,p[1]*k]);M(g,slab(o(1),.36,.11),ST,.5,F);M(g,slab(o(.76),.46,.05),'#dfe6ee',.6,F);const c=.17,l=.5;M(g,slab([[c,l],[c,c],[l,c],[l,-c],[c,-c],[c,-l],[-c,-l],[-c,-c],[-l,-c],[-l,c],[-c,c],[-c,l]].map(p=>[p[0],p[1]+.06]),.66,.05),BL,.5,F)},
 'jet-pack':g=>{for(const x of[-.46,.46]){const p=[[0,-.52],[.38,-.52],[.38,.5]];for(let i=1;i<=8;i++)p.push([.38*Math.cos(i*PI/16),.5+.38*Math.sin(i*PI/16)]);M(g,lathe(p,16),Y,.45,F,[x,.1,0]);M(g,lathe([[0,-.16],[.42,-.16],[.42,.04],[0,.04]],16),O,.45,F,[x,.1,0]);M(g,lathe([[0,-.9],[.36,-.9],[.2,-.52],[0,-.52]],12),DK,.45,F,[x,.1,0])}M(g,new T.BoxGeometry(.4,.5,.3),ST,.5,F,[0,.12,0])},
 'rocket-boots':g=>{M(g,slab([[-.42,.62],[.26,.62],[.26,.12],[.92,-.18],[.92,-.42],[-.52,-.42],[-.52,-.1],[-.42,.1]],.74,.12),BL,.48,F);M(g,new T.BoxGeometry(.86,.3,.86),WH,.6,F,[-.08,.7,0]);M(g,new T.BoxGeometry(1.58,.2,.86),DK,.5,F,[.2,-.5,0]);M(g,lathe([[0,-1.02],[.36,-1.02],[.22,-.62],[0,-.62]],12),O,.45,F,[.1,0,0])},
 'big-slap':g=>{M(g,slab(starPts(8,1.12,.80,PI/8),.2,.05),Y,.55,F,[0,0,-.26]);const G=lathe([[0,-.17],...[...Array(7)].map((_,i)=>[.155*Math.cos((i-6)*PI/12),-.02+.155*Math.sin((i-6)*PI/12)]),...[...Array(7)].map((_,i)=>[.155*Math.cos(i*PI/12),.36+.155*Math.sin(i*PI/12)])],10);[[-.40,.12,.88,.10],[-.13,.24,1,.03],[.15,.22,.97,-.04],[.41,.08,.82,-.12]].forEach(([x,y,k,r])=>{const m=M(g,G,WH,.62,F,[x,y,.12],[0,0,r]);m.scale.setScalar(k*1.1)});M(g,G,WH,.62,F,[-.50,-.32,.18],[0,0,1.0]).scale.setScalar(1.1);
   M(g,slab([[-.48,.2],[.52,.2],[.54,-.3],[.34,-.6],[-.32,-.6],[-.52,-.3]],.46,.12),WH,.62,F,[0,0,.12]);M(g,new T.BoxGeometry(.72,.24,.5),BL,.5,F,[0,-.74,.12])},
 'base-repair':g=>{const jaw=()=>{const a=.62,R=.46,s=new T.Shape;s.absarc(0,0,R,PI/2+a,PI/2-a+TAU,false);s.lineTo(.2,.02);s.lineTo(0,-.1);s.lineTo(-.2,.02);s.closePath();return slab(s,.36,.07,7)};M(g,jaw(),ST,.5,F,[0,.72,0]);M(g,jaw(),ST,.5,F,[0,-.72,0],[0,0,PI]);M(g,slab([[-.2,.5],[.2,.5],[.2,-.5],[-.2,-.5]],.28,.06),BL,.5,F);M(g,lathe([[0,-.17],[.29,-.17],[.29,.17],[0,.17]],10),RD,.45,F);g.rotation.z=-.7},
 'teleporter':g=>{M(g,lathe([[0,-.62],[.34,-.62],[.44,0],[.34,.62],[0,.62]],10),'#5fe45a',.55,F);for(const s of[-1,1]){M(g,lathe([[0,-.13],[.86,-.13],[.92,0],[.86,.13],[0,.13]],16),PU,.45,F,[0,s*.7,0]);M(g,lathe([[0,-.12],[.5,-.12],[.44,.12],[0,.12]],16),MG,.5,F,[0,s*.93,0],[s<0?PI:0,0,0])}},
 'super-vision':g=>{for(const x of[-.44,.44]){const q=(p,c,n=14)=>M(g,lathe(p,n),c,.45,F,[x,0,0]);q([[0,-.72],[.24,-.72],[.24,-.1],[.38,.1],[.38,.7],[0,.7]],BL);q([[0,.66],[.45,.66],[.45,.88],[.34,.88],[.34,.80],[0,.80]],Y);q([[0,-.84],[.31,-.84],[.31,-.66],[0,-.66]],Y);const l=M(g,lathe([[0,0],[.33,0],[.33,.02],[0,.02]],14),'#9fe2ff',.8,{ink:false},[x,.81,0])}M(g,new T.BoxGeometry(.5,.34,.3),ST,.5,F);const h=new T.Group;while(g.children.length)h.add(g.children[0]);h.rotation.set(1.05,0,0);const k=new T.Group;k.add(h);k.rotation.y=-.5;g.add(k)},
 'random':g=>{const s=new T.Shape,R=.62,r=.25,y=.38;s.absarc(0,y,R,PI,-PI/2+.38,true);s.lineTo(.19,-.42);s.lineTo(-.19,-.42);s.lineTo(-.19,y-r-.06);s.lineTo(0,y-r);s.absarc(0,y,r,-PI/2,PI,false);s.closePath();M(g,slab(s,.42,.07,9),GR,.46,F);M(g,slab([[-.21,-.62],[.21,-.62],[.21,-1.02],[-.21,-1.02]],.42,.07),GR,.46,F)},
 rocket:g=>{const p=[[0,-.6],[.32,-.6],[.32,.3]];M(g,lathe(p.concat([[0,.3]]),14),RD,.45,F);M(g,lathe([[0,.3],[.32,.3],[.24,.62],[0,.92]],14),WH,.55,F);M(g,lathe([[0,-.12],[.345,-.12],[.345,.04],[0,.04]],14),WH,.55,F);for(let i=0;i<4;i++)M(g,slab([[.26,-.2],[.66,-.62],[.66,-.86],[.26,-.66]],.12,.03),Y,.5,F,null,[0,i*PI/2,0])},
 grenade:g=>{M(g,loft([ring8(.42,-.72),ring8(.74,-.02)]),GR,.45,F);M(g,loft([ring8(.74,-.02),ring8(.36,.6)]),O,.45,F);M(g,lathe([[0,.6],[.2,.6],[.2,.86],[0,.86]],8),ST,.5,F)},
 bullet:g=>M(g,lathe([[0,-.6],[.24,-.6],[.24,.1],[.16,.42],[0,.6]],10),Y,.5,F),
};
function ring8(r,y){return[...Array(8)].map((_,i)=>{const a=-(i+.5)*PI/4;return[r*Math.cos(a),y,r*Math.sin(a)]})}
export const powerup=(S,n,p,k,{yaw=0,sh=true,lift=.5}={})=>{const g=new T.Group,i=new T.Group;P3[n](i);g.add(i);g.position.copy(p);g.position.y+=k*(1.08+lift);g.scale.setScalar(k);g.rotation.y=yaw;S.add(g);if(sh)shadow(S,p.clone().add(V(.25*k,0,-.05*k)),2.6*k,2.3*k);return g};

// ---- effects as the ground is drawn: no black. A thin line in the dark tone of the same colour, a light band beside it, then wide
// soft gradients. All bodies of one effect share one outline (their lines are drawn first, together)
const col=c=>new T.Color(c);
const hull=(c,px)=>new T.ShaderMaterial({side:T.BackSide,depthWrite:false,uniforms:{c:{value:col(c)}},vertexShader:`void main(){vec4 p=projectionMatrix*modelViewMatrix*vec4(position,1.);vec2 d=(normalMatrix*normal).xy;float l=length(d);p.xy+=(l>1e-5?d/l:vec2(0.))*${px.toFixed(2)}*2./vec2(${W}.,${H}.)*p.w;gl_Position=p;}`,fragmentShader:`uniform vec3 c;void main(){gl_FragColor=vec4(c,1.);}`});
const NOISE='';
const soft=(U,frag,o={})=>new T.ShaderMaterial({uniforms:U,vertexShader:`varying vec3 n,w,e,q;void main(){q=position;w=(modelMatrix*vec4(position,1.)).xyz;n=normalize(mat3(modelMatrix)*normal);e=normalize(cameraPosition-w);gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}`,
 fragmentShader:`varying vec3 n,w,e,q;const vec3 L=vec3(-.42,.70,.58);vec3 ramp(vec3 a,vec3 b,vec3 c,vec3 d,float t){return t<.33?mix(a,b,smoothstep(0.,.33,t)):t<.66?mix(b,c,smoothstep(.33,.66,t)):mix(c,d,smoothstep(.66,1.,t));}
vec3 patchy(vec3 lo0,vec3 lo1,vec3 hi0,vec3 hi1,vec3 line,vec3 band,float t,float at,float w){float px=max(fwidth(t),1e-4)*w;vec3 k=t<at?mix(lo0,lo1,clamp(t/at,0.,1.)):mix(hi0,hi1,clamp((t-at)/(1.-at),0.,1.));float d=(t-at)/px;k=mix(k,band,smoothstep(0.,.35,d)*(1.-smoothstep(1.6,2.0,d)));return mix(k,line,smoothstep(-1.3,-.95,d)*(1.-smoothstep(-.1,.25,d)));}`+frag,...o});
const flat=g=>{const f=g.index?g.toNonIndexed():g.clone();f.computeVertexNormals();return f};
const V4=(l)=>Object.fromEntries('abcd'.split('').map((k,i)=>[k,{value:col(l[i])}]));
const bodies=(S,geos,mat,dark,light,wd=9,wl=5.5,ro=0)=>{const g=new T.Group;for(const[ge,p,s]of geos){for(const[m,o]of[[hull(dark,wd),1],[hull(light,wl),2],[mat,3]]){const x=new T.Mesh(ge,m);x.position.set(...p);x.scale.set(...s);x.renderOrder=o+ro;g.add(x)}}S.add(g);return g};
const ball=new T.SphereGeometry(1,40,28);
const FIREC=['#c22a08','#f4681a','#ffb01e','#fff0a2'],EARTH=['#8a7564','#b9a690','#ddcfb8','#fff5e0'],CLOUD=['#8f8a86','#c3bdb6','#e6e0d6','#fffaf0'],WATERC=['#0b63b8','#1f97e6','#62c6f6','#d8f6ff'];
const rnd=n=>{let s=n*9301+7;return()=>(s=(s*9301+49297)%233280)/233280};
const cloudM=(C,F,c,R,heat,o={})=>soft({...V4(C),f0:{value:col(F[0])},f1:{value:col(F[1])},f2:{value:col(F[2])},f3:{value:col(F[3])},o:{value:c},R:{value:R},h:{value:heat}},`uniform vec3 a,b,c,d,f0,f1,f2,f3,o;uniform float R,h;void main(){float t=.5+.5*dot(normalize(n),normalize(L));vec3 k=ramp(a,b,c,d,t*.92);vec3 r=w-o;float s=length(r-e*dot(r,e))/R;float up=(w.y-o.y)/R;float g=clamp(1.12-s*.92-up*.10+(t-.5)*.30,0.,1.);vec3 f=ramp(f0,f0*1.15,f1,f1*1.12,clamp(t*.85+.12,0.,1.));gl_FragColor=vec4(mix(k,f,clamp(h,0.,1.)),1.);}`,o);
// the hot heart: a patch with its own border, lighter towards its middle
const HOT=['#ffa51c','#ffc22e','#ffdc5c','#fff3b0'];
const inner=(S,L,c,R)=>bodies(S,L,soft({...V4(HOT),o:{value:c},R:{value:R}},`uniform vec3 a,b,c,d,o;uniform float R;void main(){vec3 r=w-o;float s=length(r-e*dot(r,e))/R;gl_FragColor=vec4(ramp(a,b,c,d,clamp(1.02-s*.92,0.,1.)),1.);}`),'#c23c06','#fff0a0',6.6,3.6,4);
const DEF=[[0,0,.46,1.66,0],[-.62,.10,.32,1.0,.35],[.62,.02,.32,1.1,.7]];
export const E3={
 explosion(S,p,k,t){const q=rnd(11),N=8,L=[];const c=p.clone().add(V(0,k*mix(.45,.95,ease(t)),0));for(let i=0;i<N;i++){const a=i*TAU/N+.3+(q()-.5)*.7,low=i%2,s=.66+q()*.62,e=.78+q()*.22,g=t<.18?t/.18:1,r=k*mix(.30,.56,ease(t*2.2))*s*(t<.5?1:cl(1-((t-.5)/.5/e)**2)),d=k*mix(.12,.78,ease(t*1.3))*(low?1:.72);if(r>.02)L.push([ball,[c.x+Math.cos(a)*d,c.y+(low?-.26+q()*.24:.22+q()*.42)*k*ease(t*2)+t*.25*k,c.z+Math.sin(a)*d],[r*g,r*g,r*g]])}
  const r0=k*mix(.45,.72,ease(t*2))*(t<.45?1:cl(1-((t-.45)/.45)**2));if(r0>.02)L.push([ball,[c.x,c.y+.15*k,c.z],[r0,r0,r0]]);const h=cl(1-(t-.44)/.10),EY=V(6.3,11.2,12.3).normalize();
  if(t<.99)E3.scorch(S,p,k*1.15,t);bodies(S,L,cloudM(EARTH,FIREC,c,k*1.25,h),h>.5?'#7a1606':'#5a4636',h>.5?'#ffb23e':'#fff3dc');
  const z=t<.1?.72:mix(.80,0,cl((t-.1)/.55)**1.7);if(z>.06)inner(S,L.map(([g,q,s])=>[g,[mix(c.x,q[0],.86*z)+EY.x*k*1.15,mix(c.y,q[1],.86*z)+EY.y*k*1.15-.04*k,mix(c.z,q[2],.86*z)+EY.z*k*1.15],s.map(v=>v*z)]),c.clone().addScaledVector(EY,k*1.15),k*mix(.4,.95,ease(t*2))*z)},
 // the mark on the ground: a patch with the borders of the ground's own
 scorch(S,p,k,t){const g=new T.Group;[[1.0,'#3a2413'],[.955,'#b98352'],[.89,'#6e4526']].forEach(([r,c],i)=>{const m=new T.Mesh(new T.CircleGeometry(Math.max(.001,r*k*ease(t*4)*(t<.72?1:1-((t-.72)/.28)**2)),48),new T.MeshBasicMaterial({color:c,depthWrite:false}));m.rotation.x=-PI/2;m.position.copy(p);m.position.y+=.012;m.renderOrder=-3+i*.1;g.add(m)});S.add(g)},
 smoke(S,p,k,t,C=CLOUD,dk='#66605c',lt='#ffffff'){const q=rnd(4),L=[];for(let i=0;i<6;i++){const a=i*TAU/6+q(),e=.7+q()*.3,r=k*mix(.2,.44,ease(t*2))*(.8+q()*.4)*(t<.3?1:cl(1-((t-.3)/.7/e)**2)),d=k*mix(.12,.5,ease(t));if(r>.015)L.push([ball,[p.x+Math.cos(a)*d,p.y+k*(.3+t*1.1)+q()*.3*k,p.z+Math.sin(a)*d],[r,r,r]])}return bodies(S,L,cloudM(C,FIREC,p,1,0),dk,lt,7,4)},
 dust(S,p,k,t){const q=rnd(6),L=[];for(let i=0;i<10;i++){const a=i*TAU/10,e=.7+q()*.3,r=k*mix(.12,.26,ease(t*2))*(.8+q()*.4)*(t<.25?1:cl(1-((t-.25)/.75/e)**2)),d=k*mix(.45,1.05,ease(t));if(r>.015)L.push([ball,[p.x+Math.cos(a)*d,p.y+r*.7,p.z+Math.sin(a)*d],[r,r*.85,r]])}return bodies(S,L,cloudM(EARTH.map((c,i)=>['#a8743e','#d2a062','#ecc68c','#fff0cc'][i]),FIREC,p,1,0),'#7a4e24','#fff0cc',6.4,3.6)},
 // flames: a ball and the cone that touches it
 fire(S,p,k,t,ph=0,list){const L=[],top=k*1.75;(list||DEF).forEach(([x,z,r,h,f])=>{const s=1+.16*Math.sin(TAU*(t+f+ph)),H=h*s,al=Math.asin(r/H),pt=[];for(let i=0;i<=14;i++){const a=mix(-PI/2,al,i/14);pt.push([r*Math.cos(a),r+r*Math.sin(a)])}pt.push([r*.42*Math.cos(al),mix(r+r*Math.sin(al),r+H,.58)],[.012,r+H]);const ge=lathe(pt,28);L.push([ge,[p.x+x*k,p.y,p.z+z*k],[k,k,k]])});
  const m=soft({...V4(FIREC),y0:{value:p.y},H:{value:top}},`uniform vec3 a,b,c,d;uniform float y0,H;void main(){float u=(w.y-y0)/H;gl_FragColor=vec4(mix(b*1.05,a,smoothstep(.15,1.05,u)),1.);}`);bodies(S,L,m,'#8a1c06','#ffb23e',8,4.6);
  const EY=V(6.3,11.2,12.3).normalize();L.forEach(([ge,q,s],i)=>{const r=(list||DEF)[i][2]*k;inner(S,[[ge,[q[0]+EY.x*r*.9,q[1]+EY.y*r*.9-r*.12,q[2]+EY.z*r*.9],s.map(v=>v*.60)]],V(q[0]+EY.x*r*.9,q[1]+EY.y*r*.9+r*.35,q[2]+EY.z*r*.9),r*1.1)})},
 // a buddy on fire: one fire that wraps him, its tongues bent, low in front so that he stays in sight, one tongue on his head, smoke above.
 // k = the buddy's scale
 burning(S,p,k,t){const EY=V(6.3,11.2,12.3).normalize(),RT=V(12.3,0,-6.3).normalize(),BK=V(-6.3,0,-12.3).normalize();
  // across, back, foot height, radius, height, bend, phase
  const tongues=(LL,ro)=>{const L=[],I=[],s=k;LL.forEach(([x,b,y0,r,h,bend,f])=>{const w=Math.sin(TAU*(t*2+f)),H=h*(1+.13*w),al=Math.asin(Math.min(.95,r/(H-r))),pt=[];for(let i=0;i<=14;i++){const a=mix(-PI/2,al,i/14);pt.push([r*Math.cos(a),r+r*Math.sin(a)])}const x0=r*Math.cos(al),y1=r+r*Math.sin(al);for(let i=1;i<=10;i++)pt.push([Math.max(.012,x0*(1-i/10)),mix(y1,H,i/10)]);
    const mk=q=>{const g=lathe(pt.map(v=>[v[0]*q,v[1]*q]),24),P=g.attributes.position,bd=(bend+.10*Math.sin(TAU*(t*2+f+.3)))*q;for(let i=0;i<P.count;i++){const u=cl((P.getY(i)/q-r)/(H-r)),d=bd*Math.sin(u*PI*.9)*u*1.6;P.setX(i,P.getX(i)+RT.x*d);P.setZ(i,P.getZ(i)+RT.z*d)}g.computeVertexNormals();return g};
    const c=p.clone().addScaledVector(RT,x*s).addScaledVector(BK,b*s);c.y+=y0*s;L.push([mk(1),[c.x,c.y,c.z],[s,s,s]]);const e=c.clone().addScaledVector(EY,r*s*1.05);e.y-=r*s*.10;I.push([mk(.60),[e.x,e.y,e.z],[s,s,s],r])});
   const m=soft({...V4(FIREC),y0:{value:p.y},H:{value:k*4.4}},`uniform vec3 a,b,c,d;uniform float y0,H;void main(){float u=(w.y-y0)/H;gl_FragColor=vec4(mix(mix(b,c,.25),mix(a,b,.35),smoothstep(.0,.9,u)),1.);}`);bodies(S,L,m,'#8a1c06','#ffb23e',7,4,ro);
   const n=soft({...V4(HOT),y0:{value:p.y},H:{value:k*3.2}},`uniform vec3 a,b,c,d;uniform float y0,H;void main(){gl_FragColor=vec4(ramp(a,b,c,d,clamp(1.-(w.y-y0)/H,0.,1.)),1.);}`);bodies(S,I,n,'#d2500c','#fff0a0',5.4,3,ro+4)};
  tongues([[-.98,.35,0,.62,2.7,-.30,0],[-.48,.95,0,.72,4.0,.34,.35],[.40,.95,0,.76,4.5,-.36,.7],[1.02,.35,0,.62,3.1,.32,.15]],0);
  tongues([[-1.16,-.95,0,.44,1.25,-.22,.5],[-.30,-1.55,0,.40,1.10,.20,.05],[.42,-1.52,0,.44,1.20,-.20,.6],[1.18,-.95,0,.45,1.25,.24,.85]],8);
  tongues([[.04,.0,3.02,.34,1.25,.26,.4]],8)},
 // a dome resting on the ground, with the borders of the ground's patches all round and where it touches
 shield(S,p,k,t,hit=0){const g=new T.Group,prof=[],Y=k*.30,R=k*.88,top=k*1.10;for(let i=0;i<=14;i++){const a=-.34*(1-i/14);prof.push([R*Math.cos(a),Y+Y/Math.sin(.34)*Math.sin(a)])}for(let i=1;i<=40;i++){const a=i/40*PI/2;prof.push([R*Math.cos(a),Y+top*Math.sin(a)])}
  const m=soft({h:{value:hit},y0:{value:p.y},k:{value:k},t:{value:t}},`uniform float h,y0,k,t;void main(){float f=max(dot(normalize(n),e),0.),r=sqrt(1.-f*f),g=(w.y-y0)/k;vec3 deep=vec3(.05,.42,.86),lt=vec3(.62,.90,1.);float px=fwidth(r),s=smoothstep(.50,1.,r);vec3 q=mix(vec3(.30,.74,.97),deep,s);float A=mix(.16,.62,s)+h*.35;A=max(A,mix(.62,.16,smoothstep(.10,.62,g)));q=mix(q,vec3(.75,.95,1.),h*.6);
   float B=smoothstep(.945,.955,r),D=smoothstep(.984,.988,r);q=mix(q,lt,B);A=mix(A,.95,B);q=mix(q,vec3(.03,.22,.56),D);A=mix(A,1.,D);gl_FragColor=vec4(q,clamp(A,0.,1.));}`,{transparent:true,depthWrite:false});
  const x=new T.Mesh(lathe(prof,72),m);x.position.copy(p);x.renderOrder=20;g.add(x);
  [[.30,.86,'#2f9df0',.22],[.83,.90,'#a6e6ff',1],[.90,.94,'#083a8c',1]].forEach(([a,b,c,o],i)=>{const q=new T.Mesh(new T.RingGeometry(a*k,b*k,72),new T.MeshBasicMaterial({color:c,transparent:true,opacity:o,depthWrite:false}));q.rotation.x=-PI/2;q.position.copy(p);q.position.y+=.015;q.renderOrder=-2+i*.1;g.add(q)});S.add(g);return g},
 // the sight: four pieces lying round the target with the pad's kind of arrows between them, and a pointer above it
 sight(S,p,k,t,locked=1){const g=new T.Group;g.position.copy(p);const C=locked?['#9a4204','#f58a14','#ffb01e','#ffeaa0']:['#a05c04','#f5b01c','#ffd22e','#fff3ae'];
  const m=soft({...V4(C)},`uniform vec3 a,b,c,d;void main(){float l=.5+.5*dot(normalize(n),normalize(L));gl_FragColor=vec4(mix(b,c,smoothstep(.45,.95,l))*mix(.72,1.,smoothstep(.2,.7,l)),1.);}`);
  const add=(ge,f)=>{const o=new T.Group,h=part(ge,m,{ink:true}).children[1].geometry;for(const[mm,ord,gg]of[[hull(C[0],6.5),1,h],[hull(C[3],3.4),2,h],[m,3,flat(ge)]]){const x=new T.Mesh(gg,mm);x.renderOrder=ord;o.add(x)}f(o);g.add(o)};
  const A=.52,s=new T.Shape;s.absarc(0,0,1,PI/2-A,PI/2+A,false);s.absarc(0,0,.80,PI/2+A,PI/2-A,true);s.closePath();const arc=slab(s,.12,.03,16),tri=slab([[0,.60],[.19,.92],[-.19,.92]],.12,.03);
  for(let i=0;i<4;i++){const f=a=>o=>{o.rotation.set(-PI/2,0,a+t*PI/2);o.position.y=.08;o.scale.setScalar(k)};add(arc,f(i*PI/2));add(tri,f(i*PI/2+PI/4))}
  if(locked)add(lathe([[0,-.40],[.30,.06],[.30,.20],[0,.20]],4),o=>{o.position.y=1.3+k*(.62+.09*Math.sin(t*TAU*2));o.rotation.y=t*PI/2+.6;o.scale.setScalar(k)});S.add(g);return g},
};
