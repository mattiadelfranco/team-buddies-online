import * as T from 'three';import {W,H,buddy,POSE,crate,shadow} from '/parts.js';import {P3,powerup,E3} from '/m3.js';
T.ColorManagement.enabled=false;const cv=document.createElement('canvas');const R=new T.WebGLRenderer({canvas:cv,antialias:true,preserveDrawingBuffer:true});R.setSize(W,H,false);R.outputColorSpace=T.LinearSRGBColorSpace;
const o=window.out=document.createElement('canvas');document.body.append(o);o.width=1905;o.height=1770;const g=o.getContext('2d');g.fillStyle='#5a9e31';g.fillRect(0,0,1905,1770);
const dir=new T.Vector3(6.3,11.2,12.3).normalize();
const view=(f,w,h,y,ch,dy)=>{const S=new T.Scene();S.background=new T.Color('#5a9e31');f(S);const cam=new T.OrthographicCamera(-w/2,w/2,w/2*H/W,-w/2*H/W,-50,100);cam.position.copy(dir.clone().multiplyScalar(30));cam.lookAt(0,0,0);R.render(S,cam);g.drawImage(cv,0,(H-ch)/2-dy,1905,ch,0,y,1905,ch)};
const rt=new T.Vector3(12.3,0,-6.3).normalize(),yaw=Math.atan2(6.3,12.3);const X=(i,n,w,d=0)=>rt.clone().multiplyScalar((i-(n-1)/2)*w).add(new T.Vector3(6.3,0,12.3).normalize().multiplyScalar(d));
const N=Object.keys(P3);
view(S=>{N.slice(0,12).forEach((n,i)=>powerup(S,n,X(i%6,6,3.1,i<6?-2.75:2.75),.95,{yaw:yaw-.45}))},19,0,10,710,70);
view(S=>{for(let i=0;i<7;i++)E3.explosion(S,X(i,7,3.4),1.25,[.06,.16,.28,.42,.56,.72,.86][i])},25,0,750,300,45);
view(S=>{for(let i=0;i<3;i++)E3.fire(S,X(i+.1,7,2.4),1,i*.3);E3.shield(S,X(3,7,2.7),1.3,0);E3.shield(S,X(4,7,2.7),1.3,0,1);E3.sight(S,X(5.05,7,2.7),1,.1,0);E3.sight(S,X(6.1,7,2.7),1,.1,1)},20,0,1090,320,45);
view(S=>{for(let i=0;i<4;i++)E3.smoke(S,X(i,10,2.2),1,[.1,.3,.55,.8][i]);for(let i=0;i<3;i++)E3.dust(S,X(i+4.2,10,2.2),.9,[.15,.35,.6][i]);['rocket','grenade','bullet'].forEach((n,i)=>powerup(S,n,X(7.3+i,10,2.2),.8,{yaw}))},24,0,1480,225,25);

const T2=(s,x,y,z=24,a='center')=>{g.fillStyle='#fff';g.font=`600 ${z}px Arial`;g.textAlign=a;g.fillText(s,x,y)};
['Speed Up','Gun Frenzy','Pumped Up','Ammo Cache','Shield','Jet Pack','Rocket Boots','Big Slap','Base Repair','Teleporter','Super Vision','Random'].forEach((n,i)=>T2(n,175+i%6*311,(i<6?352:712)));
T2('Esplosione, nel tempo',40,765,30,'left');T2('Fuoco',310,1410+22);T2('Scudo e scudo colpito',1085,1410+22);T2('Mira',1467,1410+22);T2('Agganciato',1750,1410+22);T2('Fumo',400,1745);T2('Polvere di una cassa',1090,1745);T2('Razzo, granata, proiettile',1620,1745);window.done=1;
