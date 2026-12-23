import * as T from 'three';
import {W,H,shadow} from './parts.js';
import {turret} from './arms.js';
T.ColorManagement.enabled=false;const cv=document.createElement('canvas');const R=new T.WebGLRenderer({canvas:cv,antialias:true,preserveDrawingBuffer:true});R.setSize(W,H,false);R.outputColorSpace=T.LinearSRGBColorSpace;
const S=new T.Scene();S.background=new T.Color('rgb(86,156,48)');
[['cannon',1],['cannon',0],['gatling',1],['gatling',0],['homing',0],['flame',1]].forEach(([k,o],i)=>[-.75,2.3].forEach((a,j)=>{const g=turret(k,o);g.position.set(-9.5+i*3.8,0,j*5-2.2);g.rotation.y=a;S.add(g);shadow(S,new T.Vector3(g.position.x+.3,0,g.position.z),3,2.6)}));
const cam=new T.PerspectiveCamera(16.2,W/H,.5,200);cam.position.set(1,22,36);cam.lookAt(.1,1.1,0);R.render(S,cam);document.body.append(cv);window.done=1;
