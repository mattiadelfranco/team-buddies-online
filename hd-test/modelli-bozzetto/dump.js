import * as T from 'three';
import {W,H,buddy,POSE,crate,pad,TEAM,CR} from '/parts.js';
const out={note:'units: buddy-local, y up; light dir world (-.45,.75,.62) normalised; colour = base * mix(a, 1.03, smoothstep(-.35,.85, dot(n,L))); ink: back faces of the same mesh pushed out along the corner direction by 4.4 px of a 1905 px wide picture, colour (13,13,14)',models:{}};
const png=(c,n)=>console.log('PNG '+n+' '+c.toDataURL('image/png'));
const seen=new Map();
const grab=(g,name)=>{g.updateMatrixWorld(true);const inv=g.matrixWorld.clone().invert(),parts=[];g.traverse(m=>{if(!m.isMesh||!m.material.uniforms||!m.material.uniforms.a)return;const ge=m.geometry.index?m.geometry.toNonIndexed():m.geometry,u=m.material.uniforms;let tex=null;if(u.t.value){const c=u.t.value.image;if(!seen.has(c)){seen.set(c,name+'-tex'+seen.size+'.png');png(c,seen.get(c))}tex=seen.get(c)}
 const r=a=>Array.from(a,v=>+v.toFixed(4));parts.push({matrix:r(inv.clone().multiply(m.matrixWorld).elements),a:u.a.value,color:tex?null:r(u.c.value.toArray()),texture:tex,pos:r(ge.attributes.position.array),normal:r(ge.attributes.normal.array),uv:tex?r(ge.attributes.uv.array):null})});out.models[name]=parts};
const S=new T.Scene();
for(const t of['red','blue'])for(const p of['walk','gun']){const before=S.children.length;buddy(S,new T.Vector3(0,0,0),t,1,{yaw:0,...POSE[p]});grab(S.children[S.children.length-1],'buddy-'+t+'-'+p)}
for(const c of['red','blue']){crate(S,new T.Vector3(0,0,0),1,0,c,0);grab(S.children[S.children.length-1],'crate-'+c)}
png(pad().image,'pad.png');
console.log('JSON '+JSON.stringify(out));
// reference views
const cv=document.createElement('canvas');document.body.append(cv);T.ColorManagement.enabled=false;const R=new T.WebGLRenderer({canvas:cv,antialias:true,preserveDrawingBuffer:true});R.setSize(W,H,false);R.outputColorSpace=T.LinearSRGBColorSpace;
const V=new T.Scene();V.background=new T.Color('rgb(86,156,48)');
[0,1,2,3].forEach(i=>{buddy(V,new T.Vector3(-6+i*4,0,-3),'red',1,{yaw:i*Math.PI/2,...POSE.walk});buddy(V,new T.Vector3(-6+i*4,0,1.5),'blue',1,{yaw:i*Math.PI/2+.6,...POSE.gun});crate(V,new T.Vector3(-6+i*4,0,5.5),1.35,0,i%2?'blue':'red',i*.4)});
{const m=new T.Mesh(new T.PlaneGeometry(5.4,5.4),new T.MeshBasicMaterial({map:pad()}));m.rotation.set(-Math.PI/2,0,Math.PI/2);m.position.set(-1,.01,10.5);V.add(m)}
const cam=new T.PerspectiveCamera(31.6,W/H,.5,200);const d=new T.Vector3(22.2-15.9,11.2,59.6-47.3).normalize();cam.position.copy(d.multiplyScalar(30)).add(new T.Vector3(0,0,3));cam.lookAt(0,0,3);
R.render(V,cam);window.done=1;
