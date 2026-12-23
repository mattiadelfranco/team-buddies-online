// Scenery in the mock-up's style: flat faces, plain colours, the fixed light, black ink. Units: 1 = one square.
import*as T from'three';import{lit,part,loft,canvas,shadow,INK}from'/parts.js';
const V=(x,y,z)=>new T.Vector3(x,y,z),F={facet:true};
const rect=(w,d,y,c=0)=>c?[[w,y,d-c],[w,y,-d+c],[w-c,y,-d],[-w+c,y,-d],[-w,y,-d+c],[-w,y,d-c],[-w+c,y,d],[w-c,y,d]]:[[w,y,d],[w,y,-d],[-w,y,-d],[-w,y,d]];
const ring=(n,r,y,o=.5)=>[...Array(n)].map((_,i)=>{const a=-(i+o)*2*Math.PI/n;return[r*Math.cos(a),y,r*Math.sin(a)]});
const add=(g,geo,o,x=0,y=0,z=0,r=[0,0,0],k)=>{const m=part(geo,lit(o),k||F);m.position.set(x,y,z);m.rotation.set(...r);g.add(m);return m};
const group=(S,p,k,yaw)=>{const g=new T.Group();g.position.copy(p);g.scale.setScalar(k);g.rotation.y=yaw||0;S.add(g);return g};
// a wall's picture: panel with a border in several colours, seams, and a round hole or an arched door
const wall=(door)=>canvas(512,512,g=>{const b=(c,i,w)=>{g.lineWidth=w;g.strokeStyle=c;g.strokeRect(i,i,512-2*i,512-2*i)};g.fillStyle='#86a63c';g.fillRect(0,0,512,512);
 g.fillStyle='#9dbb4c';g.fillRect(0,0,512,46);b('#6c8a2c',26,14);b('#a6c455',40,12);g.lineWidth=6;g.strokeStyle='#5d7a25';for(const x of[118,394]){g.beginPath();g.moveTo(x,46);g.lineTo(x,466);g.stroke()}
 const hole=()=>{g.beginPath();if(door){g.moveTo(166,512);g.lineTo(166,220);g.arc(256,220,90,Math.PI,0);g.lineTo(346,512)}else g.arc(256,250,104,0,7)};
 hole();g.lineWidth=56;g.strokeStyle=INK;g.stroke();g.lineWidth=40;g.strokeStyle='#f0c81e';g.stroke();g.lineWidth=14;g.strokeStyle='#ffe566';g.stroke();hole();g.fillStyle='#121314';g.fill();g.lineWidth=10;g.strokeStyle=INK;g.stroke();
 g.lineWidth=10;g.strokeRect(0,0,512,512)});
let W0,W1;
export const house=(S,p,k=1,yaw=0)=>{const g=group(S,p,k,yaw);W0??=wall(0);W1??=wall(1);
 const box=part(new T.BoxGeometry(2,1.55,2),lit({map:W0,a:.6}));box.children[0].material=[W1,W0,W0,W0,W0,W1].map(m=>lit({map:m,a:.6}));box.position.y=.775;g.add(box);
 add(g,loft([rect(1.12,1.12,-.02,.12),rect(1.12,1.12,.14,.12)]),{color:'#6f7f3a',a:.55});
 add(g,loft([rect(1.38,1.38,1.5),rect(1.42,1.42,1.72),rect(1.02,1.02,2.42),rect(.12,.72,2.86)]),{color:'#f2d21c',a:.62});
 add(g,loft([ring(8,.24,2.2),ring(8,.24,2.95)]),{color:'#b9ad86',a:.55},.55,0,-.35);add(g,loft([ring(8,.31,2.95),ring(8,.31,3.1)]),{color:'#dcd2ab',a:.6},.55,0,-.35);
 shadow(S,p.clone().add(V(.45*k,0,-.1*k)),4.1*k,3.9*k)};
export const fence=(S,p,n,k=1,yaw=0)=>{const g=group(S,p,k,yaw);for(let i=0;i<=n;i++)add(g,loft([rect(.1,.1,0,.03),rect(.1,.1,.72,.03),rect(.02,.02,.86,.005)]),{color:'#c9772c',a:.55},i);
 for(let i=0;i<n;i++)for(const y of[.26,.54])add(g,new T.BoxGeometry(.98,.13,.07),{color:'#e8a548',a:.6},i+.5,y,.0,[0,0,(i%2?1:-1)*.03]);
 for(let i=0;i<=n;i++)shadow(S,p.clone().add(V((i+.06)*k*Math.cos(yaw),0,-(i+.06)*k*Math.sin(yaw))),.5*k,.4*k)};
export const sign=(S,p,k=1,yaw=0)=>{const g=group(S,p,k,yaw);add(g,loft([rect(.08,.08,0,.02),rect(.07,.07,.8,.02)]),{color:'#8a4a24',a:.55});
 const s=new T.Shape([[-.55,-.24],[.3,-.24],[.62,0],[.3,.24],[-.55,.24]].map(q=>new T.Vector2(...q)));add(g,new T.ExtrudeGeometry(s,{depth:.12,bevelEnabled:false}),{color:'#e8a548',a:.6},0,.78,-.02);
 shadow(S,p.clone().add(V(.08*k,0,0)),1*k,.7*k)};
export const rock=(S,p,k=1,yaw=0)=>{const g=group(S,p,k,yaw);add(g,loft([ring(7,.55,0),ring(7,.6,.2),ring(7,.44,.48),ring(7,.2,.62)]),{color:'#9aa1a8',a:.5});shadow(S,p.clone().add(V(.1*k,0,0)),1.6*k,1.4*k)};
// the approved tree (parts.js) in its other states: struck (bent, crown pressed), bare trunk
const TR='#7a3b28',GR='#079038';
export const treeHit=(S,p,k=1,rot=0,b=.16)=>{const g=group(S,p,k,rot);add(g,loft([ring(6,.36,0),ring(6,.25,1.0).map(q=>[q[0]+b*.5,q[1],q[2]])]),{color:TR,a:.55});
 const m=add(g,loft([ring(8,.36,-.95),ring(8,.88,-.62),ring(8,.88,.62),ring(8,.5,1.0)]),{color:GR,a:.5},b*2.2,1.85,0,[0,0,-b]);shadow(S,p.clone().add(V(.35*k,0,0)),2.8*k,2.3*k)};
export const stump=(S,p,k=1,rot=0)=>{const g=group(S,p,k,rot);add(g,loft([ring(6,.38,0),ring(6,.27,.52)]),{color:TR,a:.55});add(g,loft([ring(6,.24,.52),ring(6,.24,.56)]),{color:'#e2b071',a:.8});shadow(S,p.clone().add(V(.1*k,0,0)),1.2*k,1*k)};
// a falling leaf: two flat halves folded along the middle
const leafG=(()=>{const g=new T.BufferGeometry(),q=[[0,0,.5],[.24,.07,.12],[.2,.07,-.22],[0,0,-.5],[-.2,.07,-.22],[-.24,.07,.12]];g.setAttribute('position',new T.Float32BufferAttribute(q.flat(),3));g.setIndex([0,1,2,0,2,3,0,3,4,0,4,5, 2,1,0,3,2,0,4,3,0,5,4,0]);return g})();
export const leaf=(S,p,k,r,c)=>{const g=group(S,p,k);const m=new T.Mesh(leafG.toNonIndexed(),new T.MeshBasicMaterial({color:c}));const h=new T.Mesh(leafG.clone(),new T.MeshBasicMaterial({color:INK,side:2}));h.scale.set(1.35,1,1.18);h.position.y=-.03;const w=new T.Group();w.add(h,m);w.rotation.set(...r);g.add(w)};
// the fruits of the game's apple and lemon trees: an eight-sided ball, plain colour, ink; at the places of the game's own
export const FRUIT={apple:'#de3e20',lemon:'#f7dc00'};
export const fruit=(S,p,r,c)=>{const g=group(S,p,r);add(g,loft([ring(8,.38,-.92),ring(8,.92,-.4),ring(8,.92,.4),ring(8,.38,.92)]),{color:FRUIT[c],a:.6})};
