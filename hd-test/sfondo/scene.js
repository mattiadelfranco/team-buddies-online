import*as T from'three';import{W,H,buddy,POSE,crate,tree}from'/parts.js';import{paint,UW,UH,SKY}from'/bg.js';
T.ColorManagement.enabled=false;const Q=new URLSearchParams(location.search),v=(Q.get('v')||'').split(',').map(Number),SS=2;
const cv=document.createElement('canvas');document.body.append(cv);const R=new T.WebGLRenderer({canvas:cv,antialias:true,preserveDrawingBuffer:true});R.setSize(W,H,false);R.outputColorSpace=T.LinearSRGBColorSpace;
const S=new T.Scene();S.background=new T.Color(SKY);
const d=new Float32Array(await(await fetch('/tris.bin')).arrayBuffer()),ib=new T.InterleavedBuffer(d,6),g=new T.BufferGeometry();g.setAttribute('position',new T.InterleavedBufferAttribute(ib,3,0));g.setAttribute('color',new T.InterleavedBufferAttribute(ib,3,3));{const m=new T.MeshBasicMaterial({vertexColors:true,side:2});S.add(new T.Mesh(g,m));const u=new T.Mesh(g,m);u.position.set(.012,-.02,.012);S.add(u)}
const M=await(await fetch('/map.json')).json(),hv=(x,z)=>M.H[z*65+x]/8,hAt=(x,z)=>{const i=Math.min(63,x|0),j=Math.min(63,z|0),a=x-i,b=z-j;return(hv(i,j)*(1-a)+hv(i+1,j)*a)*(1-b)+(hv(i,j+1)*(1-a)+hv(i+1,j+1)*a)*b};
const at=(x,z)=>new T.Vector3(x,hAt(x,z),z);
// backdrop: four walls OUT squares beyond the rim, joined at the corners by quarter circles; an apron of land up to them
const PX=64,c=document.createElement('canvas');c.width=UW*PX;c.height=UH*PX;paint(c.getContext('2d'),PX);const t=new T.CanvasTexture(c);t.wrapS=T.RepeatWrapping;t.anisotropy=16;
const OUT=+Q.get('out')||1.3,FOOT=+Q.get('foot')||.6,K=+Q.get('k')||1;
const P=[],IN=[];{const O=OUT,side=(f,g,s)=>{for(let i=0;i<=64;i++){IN.push(f(i));P.push(g(i))}const c=f(64);for(let i=1;i<12;i++){const q=s+Math.PI/2*i/12;IN.push(c);P.push([c[0]+O*Math.cos(q),c[1]+O*Math.sin(q)])}};
 side(i=>[i,0],i=>[i,-O],-Math.PI/2);side(i=>[64,i],i=>[64+O,i],0);side(i=>[64-i,64],i=>[64-i,64+O],Math.PI/2);side(i=>[0,64-i],i=>[-O,64-i],Math.PI);P.push(P[0]);IN.push(IN[0])}
let L=0;const l=P.map((p,i)=>i?(L+=Math.hypot(p[0]-P[i-1][0],p[1]-P[i-1][1])):0),n=Math.round(L/(UW*K));
{const p=[],u=[],I=[];P.forEach((q,i)=>{for(const y of[0,1]){p.push(q[0],FOOT-.05+y*UH*K,q[1]);u.push(l[i]/L*n,y)}if(i)I.push(2*i-2,2*i-1,2*i,2*i,2*i-1,2*i+1)});const w=new T.BufferGeometry();w.setAttribute('position',new T.Float32BufferAttribute(p,3));w.setAttribute('uv',new T.Float32BufferAttribute(u,2));w.setIndex(I);S.add(new T.Mesh(w,new T.MeshBasicMaterial({map:t,side:2})))}
// apron: borders in several colours like the ground's, a deep thin line and a lighter band on each edge
{const D=[2,86,52],B=[40,196,132],E=[4,158,96],F=[4,134,80],ST=[[0,D],[.05,D],[.05,B],[.13,B],[.13,E],[.5,E],[.87,F],[.87,B],[.95,B],[.95,D],[1,D]],p=[],col=[],I=[],n=ST.length;P.forEach((q,i)=>{const[x,z]=IN[i],h=hAt(x,z);for(const[f,c]of ST){const s=f*f*(3-2*f);p.push(x+(q[0]-x)*f,h+(FOOT-h)*s,z+(q[1]-z)*f);for(let m=0;m<3;m++)col.push(c[m]/255)}if(i)for(let k=0;k+1<n;k++){const a=(i-1)*n+k,b=a+n;I.push(a,b,a+1,b,b+1,a+1)}});const w=new T.BufferGeometry();w.setAttribute('position',new T.Float32BufferAttribute(p,3));w.setAttribute('color',new T.Float32BufferAttribute(col,3));w.setIndex(I);S.add(new T.Mesh(w,new T.MeshBasicMaterial({vertexColors:true,side:2})))}
for(const i of M.inst){const nm=M.names[i[0]],x=i[2]/8,z=64-i[4]/8;if(nm.includes('tree'))tree(S,at(x,z),.74,.2)}
const[ex,ey,ez,ax,ay,az]=v;
for(const b of(Q.get('b')||'').split(';').filter(Boolean)){const[x,z,tm,ps,yaw]=b.split(',');buddy(S,at(+x,+z),tm,.37,{yaw:+yaw,...POSE[ps]})}
for(const b of(Q.get('c')||'').split(';').filter(Boolean)){const[x,z,y,cl,a]=b.split(',');crate(S,at(+x,+z),.5,+y,cl,+a)}
const cam=new T.PerspectiveCamera(+Q.get('fov')||31.6,W/H,.3,300);cam.position.set(ex,ey,ez);cam.lookAt(ax,ay,az);R.render(S,cam);window.done=1;
