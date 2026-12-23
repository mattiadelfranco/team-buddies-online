import*as T from'three';import{W,H,buddy,POSE,tree}from'/parts.js';import*as A from'/props.js';
T.ColorManagement.enabled=false;const cv=document.createElement('canvas');document.body.append(cv);const R=new T.WebGLRenderer({canvas:cv,antialias:true,preserveDrawingBuffer:true});R.setSize(W,H,false);R.outputColorSpace=T.LinearSRGBColorSpace;
const S=new T.Scene();S.background=new T.Color('rgb(84,152,48)');const V=(x,z,y=0)=>new T.Vector3(x,y,z);
A.house(S,V(-3.7,-1.9),1,-.5);A.fence(S,V(-6.2,1.5),4,1,0);A.fence(S,V(-2.2,1.5),2,1,Math.PI/2);A.sign(S,V(-.6,.3),1,.25);A.rock(S,V(-.9,2.9),1,.3);A.rock(S,V(-.1,3.2),.55,1);
tree(S,V(1.3,-3),.9,.2);A.treeHit(S,V(3.7,-1.9),.9,.2);A.stump(S,V(6,-.6),.9,.2);
let s=7;const r=()=>(s=(s*16807)%2147483647)/2147483647;const C=['#0aa444','#22bf5a','#067a33','#7fd44a'];
for(let i=0;i<16;i++){const a=r()*6.28,d=.9+r()*.9;A.leaf(S,V(4.0+d*Math.cos(a),-1.7+d*Math.sin(a),.25+r()*2.6),.42,[.35+r()*.8,r()*1.6-.8,r()*1.2-.6],C[i%4])}
buddy(S,V(1.6,1.9),'blue',.37,{yaw:.3,...POSE.gun});buddy(S,V(-4.4,3.1),'red',.37,{yaw:.2,...POSE.walk});
const cam=new T.PerspectiveCamera(31.6,W/H,.3,300);cam.position.set(0,9.2,13.2);cam.lookAt(0,.2,.6);R.render(S,cam);window.done=1;
