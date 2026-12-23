import * as T from 'three';import {W,H,buddy,POSE,crate} from '/parts.js';import {E3} from '/m3.js';
T.ColorManagement.enabled=false;const cv=document.createElement('canvas');const R=new T.WebGLRenderer({canvas:cv,antialias:true,preserveDrawingBuffer:true});R.setSize(W,H,false);R.outputColorSpace=T.LinearSRGBColorSpace;R.autoClear=true;
const bg=new Image;bg.src='/scene.png';await bg.decode();const tx=new T.CanvasTexture(bg);tx.colorSpace=T.NoColorSpace;
const cam=new T.PerspectiveCamera(31.6,W/H,.5,200);cam.position.set(22.2,11.2,59.6);cam.lookAt(15.9,0,47.3);const V=(x,z)=>new T.Vector3(x,0,z);
const shot=(old,t)=>{const S=new T.Scene();S.background=tx;for(const[x,z,y,c]of[[14.25,47.25,0,'red'],[14.75,47.25,0,'red'],[14.25,47.25,1,'blue'],[14.25,47.75,0,'blue']])crate(S,V(x,z),.5,y,c);buddy(S,V(16.9,50.6),'blue',.37,{yaw:.45,...POSE.gun});buddy(S,V(16.8,46.6),'red',.37,{yaw:0,...POSE.walk});S.traverse(m=>{if(m.material&&m.material.map)m.visible=false});
 const go=(a,d,f)=>{const u=((t-a)%2+2)%2;if(u<d)f(u/d)},X=(n,...a)=>(E3[n+(old?'':'2')])(...a);
 go(.1,1,u=>X('explosion',S,V(14.2,50.9),.95,u));go(1.0,.95,u=>X('explosion',S,V(17.4,48.6),.95,u));go(.6,1.2,u=>X('smoke',S,V(12.4,48.9),.55,u));go(.4,.8,u=>X('wave',S,V(11.9,51.1),.95,u,'electric'));
 R.render(S,cam);S.traverse(m=>{if(m.geometry)m.geometry.dispose()})};
const o=window.out=document.createElement('canvas');document.body.append(o);o.width=1280;o.height=1000;const g=o.getContext('2d');
const both=t=>{g.fillStyle='#f3efe4';g.fillRect(0,0,1280,1000);[1,0].forEach((old,i)=>{shot(old,t);g.drawImage(cv,60,690,1280,496,0,i*504,1280,496);g.fillStyle='#fff';g.font='700 26px Arial';g.fillText(old?'Prima':'Dopo',18,i*504+36)})};
window.frame=i=>{both(i);return o.toDataURL('image/jpeg',.94)};
// a sheet of moments
window.both=both;const sh=document.createElement('canvas');sh.width=1920;sh.height=760;const h=sh.getContext('2d');h.fillStyle='#f3efe4';h.fillRect(0,0,1920,760);
[1,0].forEach((old,i)=>[.14,.24,.40,.60,.80,1.0].forEach((t,j)=>{shot(old,t);h.drawImage(cv,170,690,560,620,j*320,i*380,318,352);h.fillStyle='#fff';h.font='700 22px Arial';if(!j)h.fillText(old?'Prima':'Dopo',12,i*380+30)}));if(!FILM){window.out=sh}window.done=1;
