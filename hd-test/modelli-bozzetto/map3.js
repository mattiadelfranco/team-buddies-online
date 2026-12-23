import * as T from 'three';
import {W,H,INK,DARK,LIGHT,rgb,canvas,roundPath,pad,buddy,POSE,crate,tree} from '/parts.js';
const cv=document.createElement('canvas');document.body.append(cv);T.ColorManagement.enabled=false;
const R=new T.WebGLRenderer({canvas:cv,antialias:true,preserveDrawingBuffer:true});R.setSize(W,H,false);R.outputColorSpace=T.LinearSRGBColorSpace;
const S=new T.Scene();S.background=new T.Color('#4bbbd0');
const M=await(await fetch('/map2.json')).json(),C0=3,R0=28,C1=31,R1=60;
const V=(i,j)=>{const h=M.H[j*65+i];return h>=2.4?3:h};           // the rounded tops made flat
const at=(x,z)=>V(Math.round(x),Math.round(z));
const flat=(x,z,h=0)=>new T.Vector3(x,h,z);
const cam=new T.PerspectiveCamera(31.6,W/H,.5,200);cam.position.set(...VIEW.eye);cam.lookAt(...VIEW.at);cam.updateMatrixWorld();
const J=await(await fetch('/tris.json')).json();{const n=J.length/6,p=new Float32Array(n*3),c=new Float32Array(n*3);for(let i=0;i<n;i++)for(let k=0;k<3;k++){p[i*3+k]=J[i*6+k];c[i*3+k]=J[i*6+3+k]/255}const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(p,3));g.setAttribute('color',new T.BufferAttribute(c,3));S.add(new T.Mesh(g,new T.MeshBasicMaterial({vertexColors:true,side:2})))}
{const m=new T.Mesh(new T.PlaneGeometry(2,2),new T.MeshBasicMaterial({map:pad(),depthWrite:false}));m.renderOrder=-1;m.rotation.set(-Math.PI/2,0,Math.PI/2);m.position.set(15,.02,48);S.add(m)}
const hAt=(x,z)=>{const i=Math.floor(x),j=Math.floor(z),a=x-i,b=z-j;return(V(i,j)*(1-a)+V(i+1,j)*a)*(1-b)+(V(i,j+1)*(1-a)+V(i+1,j+1)*a)*b};
for(const i of M.inst){const nm=M.names[i[0]],x=i[2]/8,z=64-i[4]/8;if(!nm.includes('tree')||x<C0||x>C1||z<R0||z>R1)continue;tree(S,flat(x,z,hAt(x,z)),.74,.2)}
for(const[x,z,y,c,a]of CRATES)crate(S,flat(x,z,hAt(x,z)),.5,y,c,a||0);
for(const[x,z,t,p,w]of BUD)buddy(S,flat(x,z,hAt(x,z)),t,.37,{yaw:w,...POSE[p]});
for(const c of[...CROSS,[21,43],[18,42]]){const p=flat(c[0],c[1],1).project(cam);console.log(c,V(c[0]|0,c[1]|0),(p.x+1)*W/2|0,(1-p.y)*H/2|0)}
R.render(S,cam);window.done=1;
