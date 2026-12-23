import * as T from 'three';import {W,H,buddy,POSE} from '/parts.js';import {E3} from '/m3.js';
T.ColorManagement.enabled=false;const cv=document.createElement('canvas');const R=new T.WebGLRenderer({canvas:cv,antialias:true,preserveDrawingBuffer:true});R.setSize(W,H,false);R.outputColorSpace=T.LinearSRGBColorSpace;
const o=window.out=document.createElement('canvas');document.body.append(o);o.width=1905;o.height=720;const S=new T.Scene();S.background=new T.Color('#5a9e31');const rt=new T.Vector3(12.3,0,-6.3).normalize();
[0,.13,.26].forEach((t,i)=>{const p=rt.clone().multiplyScalar((i-1)*5.6);buddy(S,p,i==1?'blue':'red',1,{yaw:[.1,.5,.9][i],...POSE.walk});E3.burning(S,p,1,t)});
const w=17.5,cam=new T.OrthographicCamera(-w/2,w/2,w/2*H/W,-w/2*H/W,-50,100);cam.position.set(6.3,11.2,12.3).normalize().multiplyScalar(30);cam.lookAt(0,0,0);cam.position.y+=1.6;R.render(S,cam);o.getContext('2d').drawImage(cv,0,(H-720)/2,1905,720,0,0,1905,720);window.done=1;
window.frame=i=>i;
