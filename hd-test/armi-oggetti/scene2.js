import * as T from 'three';
import {W,H,buddy,bootOf,handOf,part,lit,crate,shadow,TEAM} from './parts.js';
import {weapon,pile,chute,turret,tower,flag,pieces} from './arms.js';
T.ColorManagement.enabled=false;const M=window.MODE;
const cv=document.createElement('canvas');const R=new T.WebGLRenderer({canvas:cv,antialias:true,preserveDrawingBuffer:true});R.setSize(W,H,false);R.outputColorSpace=T.LinearSRGBColorSpace;
const S=new T.Scene();S.background=new T.Color('rgb(86,156,48)');const V=(x,y,z)=>new T.Vector3(x,y,z);
const put=(g,x,y,z,yaw=0,s=1,sh=0)=>{g.position.set(x,y,z);g.rotation.y=yaw;g.scale.setScalar(s);S.add(g);if(sh)shadow(S,V(x+sh*.1,0,z),sh,sh*.9);return g};
const feet=[[.5,0,.5,0,.1],[-.42,0,-.25,0,-.1]];
const hold=(n,x,z,t,yaw,big)=>{buddy(S,V(x,0,z),t,1,{yaw,feet,hands:big?[[-.88,1.3,1.0,.3],[.88,1.3,1.0,-.3]]:[[-.95,1.12,.62,.2],[-.02,1.02,1.75,-.4]]});const b=S.children[S.children.length-1],g=weapon(n);if(big){g.position.set(0,1.35,1.4);g.scale.setScalar(.72)}else{g.position.set(-.45,1.62,1.0);g.rotation.y=.12;g.scale.setScalar(.72)}b.add(g)};
let cam;
if(M==2){[['Uzi','blue'],['Shotgun','red'],['Bazooka','blue'],['Gatling','red'],['Flame thrower','blue'],['Laser rifle','red']].forEach(([n,t],i)=>hold(n,-12.5+i*5,-5.2,t,-.75));
 [['Blunderbuss','red'],['4-pack missile','blue'],['Ice gun','red'],['Time bomb','blue',1],['Grenades','red',1],['Armageddon barrel','blue',1]].forEach(([n,t,b],i)=>hold(n,-11.5+i*5,.6,t,b?-.25:-.75,b));
 let s=1.2;[[1,1,1,'red'],[2,1,1,'blue'],[1,2,1,'red'],[2,1,2,'red'],[2,2,1,'blue'],[2,2,2,'red'],[2,2,2,'black']].forEach(([a,b,c,k],i)=>{put(i==6?pile(1,1,1,k,s*2.1):pile(a,b,c,k,s),[-12.2,-9.3,-6.1,-2.7,1.2,5.5,10.3][i],0,8.2,.42,1,s*1.8*Math.max(a,c)*(i==6?1.7:1))});
 [[-13,'red',3.2],[-4,'blue',4],[6.5,'red',3.4],[13,'blue',3]].forEach(([x,k,y],i)=>{const q=new T.Group();const c=pile(1,1,1,k,1.35);c.position.y=0;c.rotation.y=.5+i;q.add(c);const p=chute();p.position.y=1.35+2.05;q.add(p);put(q,x,y,-12,0,1);q.rotation.z=[.12,-.1,.08,-.12][i];shadow(S,V(x+1,0,-11),2.4,2)});
 cam=new T.PerspectiveCamera(24.5,W/H,.5,200);cam.position.set(2,31,45);cam.lookAt(.2,1.3,-1.4)}
else{put(tower('blue'),-9.5,0,-5,.5,1,7.5);put(flag('blue'),-4.6,0,-4,-.1,1,1.4);put(tower('red'),4,0,-5,-.45,1,7.5);put(flag('red'),8.8,0,-4,-.1,1,1.4);
 [['cannon',1],['cannon',0],['gatling',1],['gatling',0],['homing',0],['flame',1]].forEach(([k,o],i)=>put(turret(k,o),-11.5+i*4.6,0,2.9,-.75,1.15,3.4));
 ['blue','red'].forEach((t,j)=>{const p=pieces(t),x=-11.5+j*12.5;put(p.top,x,.9,8.8,.3,1,1.8).rotation.z=.5;put(p.vis,x+2.3,.7,9.1,.2,1,1.5).rotation.z=-.25;put(p.low,x+4.5,.7,8.8,-.3,1,1.8).rotation.z=-.4;for(const e of[0,1]){const b=part(bootOf(),lit({color:'#26262a',a:.45}),{facet:true});put(b,x+6.6+e*1.25,.0,8.5+e*.6,-.4+e*.5,1,1.6);const h=part(handOf(),lit({color:'#fff',a:.8}),{facet:true});put(h,x+9.3+e*1.0,.6+e*.5,8.5+e*.3,0,1.15,1).rotation.z=.7-e*1.3}});
 cam=new T.PerspectiveCamera(21.6,W/H,.5,200);cam.position.set(2,24,42);cam.lookAt(.2,1.7,.4)}
R.render(S,cam);document.body.append(cv);window.done=1;
