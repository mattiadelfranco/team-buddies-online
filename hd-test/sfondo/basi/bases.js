// The HD tower (white struts, cabin, wide plate), one version per world: same shape, the world's materials, the team's
// colour always on the walls and the cabin. Plain colours, straight sides and exact arcs only.
import*as T from 'three';import{part,lit,loft,INK,TEAM}from './parts.js';import{kit,P,at,C,arc}from './arms.js';
const sq=(w,y,d=w)=>[[w,y,-d],[w,y,d],[-w,y,d],[-w,y,-d]].reverse();
// square with cut corners
const oc=(w,y,c)=>[[w-c,y,w],[w,y,w-c],[w,y,-w+c],[w-c,y,-w],[-w+c,y,-w],[-w,y,-w+c],[-w,y,w-c],[-w+c,y,w]];
const dim=(c,f)=>'#'+new T.Color(c).multiplyScalar(f).getHexString(T.LinearSRGBColorSpace);
const V=a=>new T.Vector3(...a);
const bar=(K,a,b,w,c,n=0)=>{const p=V(a),q=V(b),d=q.clone().sub(p),l=d.length(),m=P(n?new T.CylinderGeometry(w/2,w/2,l,n):new T.BoxGeometry(w,l,w),c);m.position.copy(p.add(q).multiplyScalar(.5));m.quaternion.setFromUnitVectors(new T.Vector3(0,1,0),d.normalize());K.add(m)};
const sides=(K,f,n=4)=>{for(let i=0;i<n;i++){const Q=kit();f(Q,i);Q.g.rotation.y=i*Math.PI/2;K.add(Q.g)}};
const box4=(x0,y0,x1,y1)=>[[x0,y0],[x1,y0],[x1,y1],[x0,y1]];
// flat drawing on a face, no ink
const flat=(Q,p,c,z)=>{const m=new T.Mesh(new T.ShapeGeometry(new T.Shape(p.map(v=>new T.Vector2(...v)))),lit({color:c,a:.62}));m.position.z=z;Q.g.add(m);return m};
const round=(x,y,r,n=20)=>[...Array(n)].map((_,i)=>[x+r*Math.cos(i*2*Math.PI/n),y+r*Math.sin(i*2*Math.PI/n)]);
// hanging edge: straight drops ending in half circles, lengths from the list
const fringe=(Q,w,y,z,c,L,d=.09)=>{const n=L.length,s=2*w/n,r=s/4,p=[[w,y],[-w,y]];L.forEach((l,i)=>{const x=-w+i*s;p.push([x,y-.1]);for(const q of arc(x+s/2,y-.1-l,r*1.55,180,360,8))p.push(q);p.push([x+s,y-.1])});Q.face(p.reverse(),d,c,z)};
// courses of blocks: only the joints are drawn
const joints=(Q,w,y0,y1,rows,n,z,c=INK,t=.05,skip)=>{const h=(y1-y0)/rows;for(let r=0;r<rows;r++){if(r)flat(Q,box4(-w,y0+r*h-t/2,w,y0+r*h+t/2),c,z);const s=2*w/n;for(let i=r%2?1:.5;i<n;i++){const x=-w+i*s;if(!skip||!skip(x))flat(Q,box4(x-t/2,y0+r*h,x+t/2,y0+(r+1)*h),c,z)}}};
const door=(Q,c,z,trim,k=1)=>{const a=(r,y0)=>[[-r,.22],...arc(0,y0,r,180,0,14),[r,.22]].reverse();if(trim)Q.face(a(.62*k,.86),.08,trim,z);Q.face(a(.42*k,.86),.05,c,z+.07);const h=z+.13;flat(Q,round(0,1.0,.16),'#17171a',h);flat(Q,[[-.07,.98],[.07,.98],[.15,.5],[-.15,.5]].reverse(),'#17171a',h)};
const port=(Q,x,y,r,rim,z)=>{Q.face(round(x,y,r),.05,rim,z);flat(Q,round(x,y,r*.66),'#17171a',z+.06)};
const windows=(Q,z,c='#17171a',shine)=>{for(const x of[-.5,.5]){Q.box(.74,.56,.05,c,x,5.5,z);if(shine)flat(Q,[[x-.2,5.24],[x-.02,5.24],[x+.22,5.76],[x+.04,5.76]],shine,z+.04)}};
const struts=(K,{c,w=.2,w2=.12,n=0,cross=1,y0=2.5,p0=1.2})=>{const lv=[[p0,y0],[(p0+.84)/2,(y0+4.65)/2],[.84,4.65]];for(let f=0;f<4;f++){const a=f*Math.PI/2,R=(x,y,z)=>[x*Math.cos(a)+z*Math.sin(a),y,-x*Math.sin(a)+z*Math.cos(a)];bar(K,R(p0,y0-.1,p0),R(.84,4.7,.84),w,c,n);for(let k=0;k<2;k++){const[p,y]=lv[k],[b,z]=lv[k+1];bar(K,R(-p,y+.08,p),R(b,z,b),w2,c,n);if(cross>1)bar(K,R(p,y+.08,p),R(-b,z,b),w2,c,n);bar(K,R(-b,z,b),R(b,z,b),w2*1.15,c,n)}}};
const body=(K,c,dk,foot=dk)=>{K.add(P(loft([sq(2.1,0),sq(2.1,1.55)]),c));K.add(P(loft([sq(2.22,0),sq(2.22,.22)]),foot))};
const plate=(K,c,edge=c)=>{K.add(P(loft([sq(2.22,1.5),sq(2.22,1.95)]),edge));K.add(P(loft([sq(2.05,1.95),sq(1.45,2.6)]),c))};
const cabin=(K,c,dk,foot=dk)=>{K.add(P(loft([sq(1.3,4.6),sq(1.3,4.95)]),foot));K.add(P(loft([sq(1.15,4.95),sq(1.15,6.0)]),c))};
const roof=(K,c)=>K.add(P(loft([sq(1.4,6),sq(1.4,6.2),sq(1,6.55)]),c));
const bolts=(Q,xs,y,z,c)=>{for(const x of xs)Q.face(round(x,y,.11,8),.07,c,z)};
export const WORLDS={
 boschi:(K,c,dk)=>{const m='#93a3dc';body(K,c,dk);plate(K,m);sides(K,Q=>{for(const x of[-1.95,1.95]){Q.face(box4(x-.27,.1,x+.27,1.5),.07,m,2.1);bolts(Q,[x],.45,2.17,C.light);bolts(Q,[x],1.15,2.17,C.light)}bolts(Q,[-1.76,-.88,0,.88,1.76],1.72,2.22,C.light);door(Q,C.white,2.1,C.light,.9);port(Q,-1.12,.92,.36,C.light,2.1);port(Q,1.12,.92,.36,C.light,2.1);windows(Q,1.16,'#1d2030','#59617c')});struts(K,{c:C.light});cabin(K,c,dk);roof(K,m)},
 pianure:(K,c,dk)=>{const w='#c98a4a',wd='#8f5a2a',th='#d9b24a';body(K,c,dk,wd);plate(K,th,'#c49a36');sides(K,(Q,f)=>{for(let x=-1.75;x<2;x+=.35)flat(Q,box4(x-.022,.22,x+.022,1.5),dim(c,.45),2.106);
   const b=(p,z=2.13)=>Q.face(p,.06,C.white,z);Q.face(box4(-.62,.2,.62,1.42),.05,wd,2.1);for(const p of[box4(-.74,.2,-.6,1.46),box4(.6,.2,.74,1.46),box4(-.74,1.34,.74,1.48)])b(p);for(const s of[1,-1]){const p=[[-.6*s,.22],[-.44*s,.22],[.6*s,1.34],[.44*s,1.34]];b(s>0?p:p.reverse(),2.14+.01*s)}
   for(const x of[-1.35,1.35]){Q.face(box4(x-.32,.62,x+.32,1.22),.05,C.white,2.1);flat(Q,box4(x-.22,.7,x-.04,1.14),'#17171a',2.17);flat(Q,box4(x+.04,.7,x+.22,1.14),'#17171a',2.17)}
   fringe(Q,2.22,1.95,2.2,th,[.2,.34,.24,.38,.2,.32,.26,.36,.22]);fringe(Q,1.4,6.2,1.38,th,[0.05,0.11,0.06,0.12,0.05,0.10]);windows(Q,1.16);for(const x of[-.5,.5])flat(Q,box4(x-.03,5.22,x+.03,5.78),C.white,1.2)});struts(K,{c:w,w:.24,w2:.16,cross:2});cabin(K,c,dk);roof(K,th)},
 deserto:(K,c,dk)=>{const s='#d3bd68',b='#cf8f6c';body(K,c,dk,'#a98c48');plate(K,s);sides(K,Q=>{for(const x of[-1.86,1.86])for(let r=0;r<3;r++){const k=r%2?.2:.3,o=Math.sign(x)*(2.12-k);Q.face(box4(o-k,.24+r*.42,o+k,.64+r*.42),.07,'#bfa554',2.1)}
   joints(Q,1.45,.22,1.5,3,4,2.106,dim(c,.4),.045,x=>Math.abs(x)<.6);door(Q,b,2.1,'#bfa554');fringe(Q,2.22,1.95,2.2,s,[.12,.3,.16,.1,.26,.14,.34,.12]);fringe(Q,1.4,6.2,1.38,s,[0.05,0.11,0.05,0.09,0.05]);windows(Q,1.16)});
   K.add(P(loft([sq(1.42,2.5),sq(1.3,3.1)]),b));sides(K,Q=>{const m=kit();joints(m,1.28,0,.6,2,4,0,'#7a4630',.05);m.g.position.set(0,2.52,1.43);m.g.rotation.x=-.2;Q.g.add(m.g)});struts(K,{c:'#a8773e',w:.24,w2:.15,n:6,y0:3.12,p0:1.1});cabin(K,c,dk);roof(K,s)},
 piramidi:(K,c,dk)=>{const s='#d8c27a',g='#f0b81e';K.add(P(loft([sq(2.3,0),sq(1.98,1.55)]),c));K.add(P(loft([sq(2.4,0),sq(2.36,.24)]),s));K.add(P(loft([sq(2.1,1.5),sq(2.3,1.95)]),s));K.add(P(loft([sq(1.9,1.95),sq(1.9,2.2)]),s));K.add(P(loft([sq(1.55,2.2),sq(1.55,2.6)]),s));
   sides(K,Q=>{const t=kit();for(let i=0;i<9;i++){const x=-1.84+i*.46;t.face(box4(x-.15,1.58,x+.15,1.86),.05,i%2?g:C.white,0)}t.g.position.set(0,0,2.12);t.g.position.y=0;t.g.rotation.x=.42;t.g.position.z=2.12-1.7*Math.sin(.42)+.13;t.g.position.y=1.7*(1-Math.cos(.42));Q.g.add(t.g);
    const w=kit();joints(w,1.95,.24,1.5,3,5,0,dim(c,.4),.045,x=>Math.abs(x)<.7);door(w,g,0,s);for(const e of[-1,1]){const x=e*1.3;w.face([...arc(x,.88,.42,20,160,10),...arc(x,1.16,.42,200,340,10)],.05,C.white,.0);flat(w,round(x,1.02,.13),'#17171a',.07)}w.g.position.set(0,.03,2.3);w.g.rotation.x=-.203;Q.g.add(w.g);
    windows(Q,1.16);for(let i=0;i<5;i++)Q.face(box4(-1.14+i*.5,6.0,-.86+i*.5,6.18),.05,i%2?C.white:g,1.4)});struts(K,{c:'#b5883c',w:.28,w2:.16});cabin(K,c,dk);K.add(P(loft([sq(1.25,6),sq(1.45,6.25)]),s));K.add(P(loft([sq(1.3,6.25),sq(.12,7.15)]),g))},
 neve:(K,c,dk)=>{const s='#eef2f6',i='#7fd6c4',id='#4fae9f';body(K,c,dk,i);plate(K,s);sides(K,Q=>{port(Q,-1.35,.9,.36,s,2.1);port(Q,1.35,.9,.36,s,2.1);door(Q,i,2.1,s);fringe(Q,2.22,1.95,2.2,s,[.14,.42,.2,.12,.3,.5,.16,.34,.12]);fringe(Q,1.4,6.2,1.38,s,[0.05,0.15,0.06,0.12,0.05]);windows(Q,1.16,'#1c2c3a','#bfe8ee');
    const m=kit();joints(m,1.28,0,.6,2,4,0,'#2f7f74',.05);m.g.position.set(0,2.52,1.43);m.g.rotation.x=-.2;Q.g.add(m.g)});K.add(P(loft([sq(1.42,2.5),sq(1.3,3.1)]),i));struts(K,{c:'#c9eef0',w:.24,w2:.14,y0:3.12,p0:1.1});cabin(K,c,dk);K.add(P(loft([oc(1.4,6,.12),oc(1.4,6.25,.12),oc(1.15,6.6,.25),oc(.6,6.78,.2)]),s))},
 montagna:(K,c,dk)=>{const r='#c8141c',t='#39465e',td='#1d2432',cr='#e9e2cf';
   // a tiled roof with raised corners
   const pagoda=(w0,y0,w1,y1,up)=>{const q=(w,y,u)=>{const p=[];for(let f=0;f<4;f++){const a=f*Math.PI/2,R=(x,z,h)=>[x*Math.cos(a)+z*Math.sin(a),h,-x*Math.sin(a)+z*Math.cos(a)];p.push(R(-w,w,y+u),R(-w*.6,w,y),R(w*.6,w,y))}return p};K.add(P(loft([q(w0+.03,y0-.12,up),q(w0+.06,y0+.02,up)]),r));K.add(P(loft([q(w0,y0+.02,up),q((w0+w1)/2,y0+(y1-y0)*.42,0),q(w1,y1,0)]),t));
    sides(K,Q=>{const n=7,wm=(w0+w1)/2,ym=y0+(y1-y0)*.42;for(let i=0;i<n;i++){const u=-1+(i+.5)*2/n,e=v=>Math.max(0,(Math.abs(v)-.6)/.4)*up;bar(Q,[u*w0,y0+.06+e(u),w0],[u*wm,ym+.03,wm],.1,td,6);bar(Q,[u*wm,ym+.03,wm],[u*w1,y1+.03,w1],.1,td,6)}});for(let f=0;f<4;f++){const a=f*Math.PI/2+Math.PI/4,k=Math.SQRT2,R=(w,y)=>[w*k*Math.sin(a),y,w*k*Math.cos(a)];bar(K,R(w0+.05,y0+up+.08),R((w0+w1)/2,y0+(y1-y0)*.42+.05),.16,r);bar(K,R((w0+w1)/2,y0+(y1-y0)*.42+.05),R(w1,y1+.05),.16,r)}};
   body(K,c,dk,'#5b5f6b');sides(K,Q=>{for(const x of[-1.98,-.72,.72,1.98])Q.face(box4(x-.11,.2,x+.11,1.5),.08,r,2.1);for(const x of[-1.35,1.35]){Q.face(box4(x-.42,.5,x+.42,1.3),.04,cr,2.1);for(const k of[-.14,.14])flat(Q,box4(x+k-.025,.5,x+k+.025,1.3),'#17171a',2.16);flat(Q,box4(x-.42,.88,x+.42,.93),'#17171a',2.16)}door(Q,r,2.1,null,1.1);
     for(const x of[-.5,.5]){Q.box(.8,.6,.05,cr,x,5.48,1.16);for(const k of[-.13,.13])flat(Q,box4(x+k-.022,5.18,x+k+.022,5.78),'#17171a',1.2);flat(Q,box4(x-.4,5.46,x+.4,5.5),'#17171a',1.2)}});
   pagoda(2.35,1.62,1.4,2.6,.26);struts(K,{c:r,w:.24,w2:.14});cabin(K,c,dk);pagoda(1.62,6.05,.35,6.95,.24);K.yt([[7.08,.16],[7.22,.2],[7.42,.03]],'#f0b81e')},
 giungla:(K,c,dk)=>{const g='#3fae32',w='#9a6a34',st='#7d8087';body(K,c,dk,st);plate(K,g,'#35962a');sides(K,Q=>{joints(Q,2.1,.22,1.5,3,5,2.106,dim(c,.4),.05,x=>Math.abs(x)<.66);for(const x of[-1,1])for(let r=0;r<3;r++){const k=r%2?.22:.34;Q.face(box4(x*(2.12-k)-k,.24+r*.42,x*(2.12-k)+k,.64+r*.42),.07,st,2.1)}
    door(Q,'#c39a3c',2.1,st);fringe(Q,2.22,1.95,2.2,g,[.16,.36,.2,.3,.14,.4,.22,.32,.16]);fringe(Q,1.4,6.2,1.38,g,[0.05,0.13,0.07,0.11,0.05]);windows(Q,1.16);Q.box(2.2,.1,.08,w,0,5.14,1.18)});
    struts(K,{c:w,w:.32,w2:.2,n:8});cabin(K,c,dk);roof(K,g)},
 spazio:(K,c,dk)=>{const m='#aebfb4',md='#6d7a78',g='#e9c21a';K.add(P(loft([oc(2.12,0,.5),oc(2.12,1.55,.5)]),c));K.add(P(loft([oc(2.28,0,.55),oc(2.28,.26,.55)]),md));K.add(P(loft([oc(2.28,1.5,.55),oc(2.28,1.95,.55)]),m));K.add(P(loft([oc(2.0,1.95,.5),oc(1.45,2.6,.3)]),m));
   sides(K,Q=>{for(let i=0;i<7;i++){const x=-1.5+i*.5;flat(Q,[[x-.2,1.58],[x+.04,1.58],[x+.24,1.87],[x,1.87]],i%2?'#17171a':g,2.29)}Q.face([[-.72,.26],[.72,.26],[.72,.95],[.42,1.4],[-.42,1.4],[-.72,.95]],.07,md,2.12);Q.face([[-.56,.26],[.56,.26],[.56,.9],[.33,1.26],[-.33,1.26],[-.56,.9]],.05,C.white,2.18);flat(Q,round(0,.76,.36),'#17171a',2.24);flat(Q,[[.08,1.06],[-.2,.7],[-.03,.7],[-.1,.46],[.2,.84],[.03,.84]],g,2.25);
     for(const x of[-1.2,1.2]){Q.box(.5,.3,.05,'#1d2a36',x,1.0,2.13);flat(Q,box4(x-.18,.94,x+.18,1.0),'#54d6e8',2.17)}
     Q.box(1.72,.6,.05,'#16323f',0,5.5,1.32);flat(Q,[[-.5,5.22],[-.2,5.22],[.1,5.78],[-.2,5.78]],'#3cc4dc',1.36);flat(Q,[[.2,5.22],[.32,5.22],[.62,5.78],[.5,5.78]],'#3cc4dc',1.36)});
   struts(K,{c:'#d5dcd9',w:.24,w2:.14,n:8});K.add(P(loft([oc(1.42,4.6,.4),oc(1.42,4.95,.4)]),dk));K.add(P(loft([oc(1.3,4.95,.4),oc(1.3,6.0,.4)]),c));K.add(P(loft([oc(1.52,6,.45),oc(1.52,6.22,.45),oc(1.0,6.55,.3)]),m));K.add(P(loft([oc(.8,6.5,.24),oc(.8,6.68,.24)]),c));K.yt([[6.68,.3],[6.8,.22]],md);K.yt([[6.75,.05],[7.35,.05]],C.white);K.yt([[7.35,.13],[7.6,.13]],g)}};
// the team's colour seen from above: a hatch on the roof (the tip on the pyramid, the ridge on the pagoda)
const hatch={boschi:6.5,pianure:6.5,deserto:6.5,neve:6.72,giungla:6.5};
export const base=(w,t)=>{const K=kit(),[c,dk]=TEAM[t];WORLDS[w](K,c,dk);const y=hatch[w];if(y)K.add(P(loft([sq(.66,y),sq(.66,y+.2)]),c));
 if(w=='piramidi')K.add(P(loft([sq(.74,6.72),sq(.1,7.22)]),c));if(w=='montagna')K.add(P(loft([sq(.5,6.85),sq(.5,7.08)]),c));return K.g};
