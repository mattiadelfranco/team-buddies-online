// fx.js - the HD effects and power-ups, drawn by code. Every picture is a function of time (0..1), 256 x 256 units, so the same
// source gives frames at any size and rate. Shapes: straight sides and arcs of a circle only; every solid has a black outline,
// a dark edge of its own colour, a lighter band beside it, then the full colour. No gloss.
const INK='#0d0d0e',PI=Math.PI,TAU=2*PI;
const mix=(a,b,t)=>a+(b-a)*t,cl=(x,a=0,b=1)=>Math.min(b,Math.max(a,x)),ease=t=>1-(1-cl(t))**3;
const C={ // dark edge, light band, body, body lower
 yel:['#b06a00','#fff08a','#ffd21e','#f7ae10'],ora:['#a33a06','#ffc25a','#ff8f1c','#ee6a10'],red:['#7c1414','#ff7a5a','#e0382a','#bf2424'],
 mag:['#7a0a72','#ff96f2','#ee3ad8','#c81eb4'],grn:['#06621f','#a2f27a','#35c93c','#189e35'],blu:['#123a86','#8cc8ff','#3a86ea','#2462c4'],
 ste:['#4a5564','#f2f6fa','#b9c4d0','#92a0b0'],whi:['#8d99a6','#ffffff','#f4f6f7','#d5dce2'],pur:['#43167e','#c79bff','#8d4be0','#6a2cbc'],
 cya:['#0a6a9c','#d8fbff','#6fd8f6','#38b4e4'],brn:['#4c2410','#d79a62','#a5622e','#824620'],dar:['#17181c','#70767f','#3f434b','#2b2e34'],
 smo:['#7f7a78','#ffffff','#e4e0dc','#c4bebb'],dus:['#8a5a2c','#ffe6b4','#e6bd80','#cd9a5c']};
const poly=(p,r=0)=>{const P=new Path2D,n=p.length,m=(a,b)=>[(a[0]+b[0])/2,(a[1]+b[1])/2];P.moveTo(...m(p[n-1],p[0]));
 for(let i=0;i<n;i++){const q=m(p[i],p[(i+1)%n]);const R=Array.isArray(r)?r[i]:r;R?P.arcTo(...p[i],...q,R):P.lineTo(...p[i]);P.lineTo(...q)}P.closePath();return P};
const circ=(x,y,r)=>{const P=new Path2D;P.arc(x,y,Math.max(0,r),0,TAU);return P};
const rect=(x,y,w,h,r=0)=>{const P=new Path2D;P.roundRect(x,y,w,h,r);return P};
const ring=(n,r,a0=0,x=128,y=128)=>[...Array(n)].map((_,i)=>[x+r*Math.cos(a0+i*TAU/n),y+r*Math.sin(a0+i*TAU/n)]);
const star=(n,R,r,a0=-PI/2,x=128,y=128)=>[...Array(2*n)].flatMap((_,i)=>{const q=i%2?r:R,a=a0+i*PI/n;return[[x+q*Math.cos(a),y+q*Math.sin(a)]]});
// one solid
const candy=(g,P,c,o={})=>{const {w=7,d=5,l=7,y0=40,y1=216,ink=INK}=o,[dk,lt,b,b2]=C[c]||c;g.save();g.lineJoin='round';
 if(w){g.strokeStyle=ink;g.lineWidth=2*w;g.stroke(P)}
 const k=g.createLinearGradient(0,y0,0,y1);k.addColorStop(0,b);k.addColorStop(1,b2);g.fillStyle=k;g.fill(P);g.clip(P);
 if(l){g.strokeStyle=lt;g.lineWidth=2*(d+l);g.stroke(P)}if(d){g.strokeStyle=dk;g.lineWidth=2*d;g.stroke(P)}g.restore()};
// several solids that share one outline
const inkAll=(g,Ps,w=7)=>{g.save();g.lineJoin='round';g.strokeStyle=INK;g.lineWidth=2*w;Ps.forEach(P=>g.stroke(P));g.restore()};
const group=(g,L,w=7)=>{inkAll(g,L.map(q=>q[0]),w);L.forEach(([P,c,o])=>candy(g,P,c,{w:3,...o}))};
// a cloud of balls: each layer drawn for all of them, so that they melt into one body. b = [x,y,r]; bands = [colour, share of r, shift up]
const blob=(g,b,bands,w=7)=>{const all=(c,k,add,s)=>{g.fillStyle=c;for(const[x,y,r]of b){const R=r*k+add;if(r<=0||R<=.5)continue;g.beginPath();g.arc(x-r*s*.45,y-r*s,R,0,TAU);g.fill()}};
 if(w)all(INK,1,w,0);for(const[c,k,s=0]of bands)all(c,k,0,s)};
const FIRE=[['#8f1f0a',1],['#f0521a',.86,.02],['#ff941f',.68,.08],['#ffd22a',.47,.13],['#fff6bf',.25,.15]];
const SMOKE=[['#77706e',1],['#b9b2af',.88,.03],['#d9d4d0',.70,.12],['#f3f1ee',.44,.22]];
const DUST=[['#8a5a2c',1],['#d3a263',.87,.03],['#ecc88e',.68,.12],['#fff0cf',.40,.22]];
const WATER=[['#0a5a9c',1],['#2ea0e6',.86,.03],['#7fd2fa',.62,.12],['#eafbff',.32,.2]];

// ---- power-ups on the ground
const at=(g,x,y,a,s,f)=>{g.save();g.translate(x,y);g.rotate(a);g.scale(s,s);g.translate(-128,-128);f();g.restore()};
const arrow=(x,y,k)=>poly([[0,-62],[54,-4],[24,-4],[24,52],[-24,52],[-24,-4],[-54,-4]].map(p=>[x+p[0]*k,y+p[1]*k]),4*k);
const stand=(g)=>{group(g,[[rect(116,164,24,48,2),'ste',{l:4,d:4}],[poly([[74,232],[88,208],[168,208],[182,232]],4),'ste',{y0:200,y1:236,l:5,d:4}]])};
const PU={
 'speed-up':g=>{candy(g,poly(star(4,116,44),3),'ora',{w:8,l:0,d:6});candy(g,poly(star(4,92,34),2),'yel',{w:0,d:0,l:0});candy(g,poly(star(4,56,20)),['#fff','#fff','#fffbe0','#fff3b0'],{w:0,d:0,l:0})},
 'gun-frenzy':g=>{candy(g,arrow(60,170,.78),'ora');candy(g,arrow(196,170,.78),'ora');candy(g,arrow(128,112,1.42),'yel',{l:9,d:6})},
 'pumped-up':g=>at(g,128,128,-.42,1,()=>{group(g,[[rect(112,196,32,18,2),'ste',{l:3,d:3,y0:190,y1:216}],[rect(120,214,16,26,2),'dar',{l:3,d:3}]]);
   const P=new Path2D;P.arc(128,92,76,PI*.86,PI*2.14);P.lineTo(150,186);P.arcTo(146,196,128,196,8);P.arcTo(110,196,106,186,8);P.closePath();candy(g,P,'mag',{w:8,d:7,l:10,y0:20,y1:200})}),
 'ammo-cache':g=>{const S=(x,y)=>{const T=new Path2D;T.moveTo(x-34,y);T.lineTo(x-34,y-26);T.arc(x,y-26,34,PI,0);T.lineTo(x+34,y);T.closePath();group(g,[[T,'yel',{d:5,l:7,y0:y-60,y1:y}],[rect(x-38,y,76,84,3),'red',{d:5,l:7,y0:y,y1:y+84}],[rect(x-42,y+70,84,22,3),'yel',{d:4,l:4,y0:y+70,y1:y+95}]],7)};S(172,98);S(86,120)},
 'shield':g=>{const s=(k)=>{const q=(x,y)=>[128+(x-128)*k,120+(y-120)*k];return poly([q(128,14),q(222,46),q(222,130),q(128,240),q(34,130),q(34,46)],[8*k,14*k,60*k,10*k,60*k,14*k])};
   candy(g,s(1),'ste',{w:8,d:7,l:10});g.save();g.clip(s(.8));g.fillStyle='rgba(74,85,100,.28)';g.fillRect(128,0,128,256);g.restore();
   candy(g,poly([[108,64],[148,64],[148,98],[182,98],[182,138],[148,138],[148,176],[108,176],[108,138],[74,138],[74,98],[108,98]],3),'blu',{w:5,d:4,l:6,y0:60,y1:180})},
 'jet-pack':g=>{stand(g);const T=x=>{group(g,[[poly([[x-22,146],[x+22,146],[x+34,178],[x-34,178]],2),'dar',{l:5,d:3,y0:140,y1:180}],[rect(x-38,28,76,122,[34,34,6,6]),'yel',{d:6,l:9,y0:28,y1:150}],[rect(x-38,104,76,20),'ora',{d:3,l:4,w:0,y0:100,y1:126}]])};candy(g,rect(110,70,36,44,2),'ste',{l:5,d:4});T(76);T(180)},
 'rocket-boots':g=>{stand(g);const B=poly([[92,20],[164,20],[164,84],[226,104],[236,150],[70,150],[84,96]],[8,8,20,30,8,8,20]);
   group(g,[[poly([[98,158],[158,158],[172,190],[84,190]],2),'ora',{y0:158,y1:190,l:5,d:4}],[B,'blu',{d:6,l:9,y0:20,y1:150}],[rect(64,136,176,24,6),'dar',{l:5,d:3,y0:132,y1:164}],[rect(84,18,88,26,6),'whi',{l:5,d:4,y0:18,y1:44}]])},
 'big-slap':g=>{candy(g,poly(star(8,118,84,PI/8),3),'yel',{w:7,d:6,l:8});
   const F=(x,y,h,w=27)=>rect(x-w/2,y-h,w,h+30,w/2),t=poly([[74,142],[52,112],[66,98],[104,132],[104,176]],[12,12,12,6,6]);
   const L=[F(92,120,44),F(118,116,60),F(144,116,56),F(169,122,42,25),t,rect(78,112,104,84,30)];inkAll(g,L,7);
   L.forEach(P=>{g.fillStyle='#fff';g.fill(P)});g.save();g.clip(rect(78,112,104,84,30));g.fillStyle='#d5dce2';g.fillRect(78,172,104,40);g.restore();
   g.strokeStyle=INK;g.lineWidth=5;g.lineCap='round';for(const x of[105,131,157]){g.beginPath();g.moveTo(x,96);g.lineTo(x,128);g.stroke()}
   candy(g,rect(92,196,76,22,4),'blu',{w:7,d:4,l:4,y0:196,y1:218})},
 'base-repair':g=>at(g,128,128,PI/4,1.02,()=>{const J=(y,s)=>{const P=new Path2D,R=46,a=.52;P.arc(128,y,R,s*PI/2+a+(s>0?0:0),s*PI/2-a+TAU);const h=18;P.lineTo(128+(s>0?1:-1)*h*1,y+s*4);P.lineTo(128-(s>0?1:-1)*h,y+s*4);P.closePath();return P};
   group(g,[[rect(106,60,44,136,4),'blu',{y0:60,y1:196,d:6,l:7}],[J(40,-1),'ste',{y0:0,y1:90,d:6,l:7}],[J(216,1),'ste',{y0:170,y1:260,d:6,l:7}],[rect(100,112,56,32,4),'red',{y0:110,y1:146,d:5,l:6}]],8)}),
 'teleporter':g=>{candy(g,poly([[86,70],[170,70],[158,186],[98,186]]),['#0c7a26','#d6ffb0','#7df26a','#35c93c'],{w:7,d:6,l:9});
   for(const[x,y,r]of[[116,104,12],[142,140,15],[118,164,9]]){g.fillStyle='#fff';g.fill(poly(star(4,r,r*.3,-PI/2,x,y)))}
   const D=(y,f)=>group(g,[[rect(32,y,192,34,17),'pur',{y0:y,y1:y+34,d:5,l:7}],[f?rect(74,y-22,108,26,[13,13,2,2]):rect(74,y+32,108,22,[2,2,11,11]),'mag',{y0:y-22,y1:y+54,d:4,l:5}]]);D(42,1);D(180,0)},
 'super-vision':g=>at(g,128,128,-.6,1,()=>{const T=y=>group(g,[[rect(40,y-28,64,56,4),'blu',{y0:y-28,y1:y+28,d:5,l:7}],[rect(92,y-36,92,72,6),'blu',{y0:y-36,y1:y+36,d:6,l:8}],[rect(178,y-42,30,84,8),'yel',{y0:y-42,y1:y+42,d:5,l:6}],[rect(26,y-32,24,64,6),'yel',{y0:y-32,y1:y+32,d:4,l:5}]]);candy(g,rect(104,100,44,60,4),'ste',{l:6,d:4});T(78);T(178)}),
 'random':g=>{const P=new Path2D,x=128,y=88,R=68,r=26;P.arc(x,y,R,PI,PI*.5+.34+0,false);const ex=x+R*Math.cos(PI*.5+.34),ey=y+R*Math.sin(PI*.5+.34);P.lineTo(150,ey);P.lineTo(150,174);P.lineTo(106,174);P.lineTo(106,132);P.arcTo(106,114,128,114,10);P.arc(x,y,r,PI/2,PI,true);P.closePath();
   group(g,[[P,'grn',{d:6,l:8,y0:20,y1:180}],[rect(104,192,48,46,10),'grn',{d:6,l:8,y0:150,y1:240}]],8)},
};
// ---- effects; t = 0..1 over the effect's life
const seed=n=>{let s=n*2654435761>>>0;return()=>((s=Math.imul(s^s>>>15,2246822519)+0x9e3779b9>>>0)/2**32)};
const flame=(x,y,r,h,lean=0)=>{const L=Math.max(h,r*1.05),a=Math.asin(r/L),P=new Path2D;/* circle and its two tangents from the tip */P.moveTo(x+lean,y-L);P.arc(x,y,r,-a,PI+a);P.closePath();return P};
const flames=(g,L,w=6)=>{inkAll(g,L.map(f=>flame(...f)),w);for(const[c,k,dy]of[['#a52a0a',1,0],['#f4601a',.86,.02],['#ff9f1f',.64,.12],['#ffd83a',.42,.2],['#fff7c8',.22,.24]])for(const[x,y,r,h,l]of L){g.fillStyle=c;g.fill(flame(x,y+r*dy,r*k,h*k,l*k))}};
const FX={
 explosion:(g,t)=>{const q=seed(7),N=9;
  if(t<.14){const k=t/.14;candy(g,poly(star(8,mix(52,122,k),mix(26,64,k),.2),2),['#f0521a','#ffd22a','#fff6bf','#ffe88a'],{w:7,d:8,l:12});return}
  const u=(t-.14)/.86,b=[];for(let i=0;i<N;i++){const a=i*TAU/N+q()*.5,s=.75+q()*.5,e=.72+q()*.28;b.push([128+Math.cos(a)*mix(26,88,ease(u))*s*.86,128+Math.sin(a)*mix(24,74,ease(u))*s*.8-u*26,mix(42,30,u)*s*(u<.45?1:cl(1-((u-.45)/.55/e)**1.8))])}
  const c=[128,122-u*22,mix(78,46,u)*(u<.35?1:cl(1-(u-.35)/.5))];
  if(u<.38){blob(g,[...b,c],FIRE.slice(0,3));blob(g,[...b.map(([x,y,r])=>[mix(x,128,.35),mix(y,122,.35),r*.62*(1-u)]),[c[0],c[1],c[2]*.78*(1-u*.8)]],[['#ffd22a',1],['#ffe676',.8,.05],['#fff6bf',.55,.08]],0)}
  else{const hot=cl(1-(u-.38)/.28);blob(g,[...b,c],[...SMOKE.slice(0,3).map(([k,r,s],i)=>[['#4a4341','#8a817d','#b3aba6'][i],r,s])]);if(hot>0){blob(g,[...b.map(([x,y,r])=>[mix(x,128,.3),mix(y,126,.3),r*.7*hot]),[c[0],c[1]+6,c[2]*.8*hot]],[['#c93a12',1],['#f0521a',.86],['#ff941f',.66,.05],['#ffd22a',.4,.1]],0)}}
  for(let i=0;i<9;i++){const a=(i+.5+(q()-.5)*.5)*TAU/9,d=mix(70,116,ease(u))*(.92+q()*.14),s=10*(1-u);if(u>.12&&u<.7)candy(g,poly(star(4,s*1.7,s*.6,a,128+Math.cos(a)*d,128+Math.sin(a)*d*.9)),'yel',{w:4,d:0,l:0})}},
 smoke:(g,t)=>{const q=seed(3),b=[];for(let i=0;i<6;i++){const a=i*TAU/6+q(),k=1-cl((t-.3)/.7/(.65+q()*.35))**2;b.push([128+Math.cos(a)*mix(14,58,ease(t)),mix(168,104,ease(t))+Math.sin(a)*mix(12,42,ease(t)),mix(22,44,ease(t*2))*(.7+q()*.45)*k])}blob(g,b,SMOKE)},
 dust:(g,t)=>{const q=seed(5),b=[];for(let i=0;i<10;i++){const a=i*TAU/10+q()*.3,k=1-cl((t-.2)/.8/(.65+q()*.35))**2;b.push([128+Math.cos(a)*mix(36,100,ease(t)),158+Math.sin(a)*mix(14,40,ease(t)),mix(16,27,ease(t*2))*(.7+q()*.5)*k])}b.sort((a,b)=>a[1]-b[1]);blob(g,b,DUST,6)},
 fire:(g,t)=>{const s=(p,a=1)=>Math.sin(TAU*(t+p))*a;flames(g,[[76,186,28,mix(74,96,.5+s(.1,.5)),s(.2,9)],[180,186,28,mix(70,98,.5+s(.6,.5)),s(.5,9)],[128,172,46,mix(128,154,.5+s(.35,.5)),s(0,12)]],7)},
 muzzle:(g,t)=>{const k=[.75,1,.6][Math.min(2,t*3|0)];const L=148*k,h=46*k,P=poly([[60,128-h*.35],[60+L*.42,128-h],[60+L*.40,128-h*.42],[60+L,128],[60+L*.40,128+h*.42],[60+L*.42,128+h],[60,128+h*.35]],2);candy(g,P,'ora',{w:7,d:0,l:0});g.save();g.translate(60,128);g.scale(.72,.62);g.translate(-60,-128);candy(g,P,'yel',{w:0,d:0,l:0});g.scale(1,1);g.restore();g.fillStyle='#fffbe0';g.fill(circ(76,128,17*k))},
 shield:(g,t,hit=0)=>{const R=112,c=circ(128,128,R);g.save();const k=g.createRadialGradient(128,128,R*.35,128,128,R);k.addColorStop(0,`rgba(120,215,255,${.14+hit*.3})`);k.addColorStop(.7,`rgba(90,190,255,${.34+hit*.3})`);k.addColorStop(1,`rgba(40,140,240,${.58+hit*.3})`);g.fillStyle=k;g.fill(c);g.clip(c);
  // a slow turning cage of straight panes, strongest near the rim
  const V=[],f=(1+5**.5)/2,n=Math.hypot(1,f);for(const s of[-1,1])for(const u of[-f,f])V.push([0,s,u],[s,u,0],[u,0,s]);const A=t*TAU/5,rot=p=>{let[x,y,z]=p.map(v=>v/n);[x,z]=[x*Math.cos(A)-z*Math.sin(A),x*Math.sin(A)+z*Math.cos(A)];const B=.42;[y,z]=[y*Math.cos(B)-z*Math.sin(B),y*Math.sin(B)+z*Math.cos(B)];return[x,y,z]};const Q=V.map(rot);
  for(let i=0;i<12;i++)for(let j=i+1;j<12;j++){const d=Math.hypot(...V[i].map((v,k)=>v-V[j][k]));if(d>2.1)continue;const z=(Q[i][2]+Q[j][2])/2;if(z<0)continue;const m=[0,1].map(k=>(Q[i][k]+Q[j][k])/2);g.strokeStyle=`rgba(225,248,255,${.20+.55*Math.hypot(...m)**2+hit*.3})`;g.lineWidth=4;g.beginPath();g.moveTo(128+Q[i][0]*R,128+Q[i][1]*R);g.lineTo(128+Q[j][0]*R,128+Q[j][1]*R);g.stroke()}
  g.strokeStyle='rgba(214,247,255,.95)';g.lineWidth=26;g.stroke(c);g.strokeStyle='#3aa2f2';g.lineWidth=16;g.stroke(c);g.restore();g.strokeStyle='#0f3f8e';g.lineWidth=6;g.stroke(circ(128,128,R+1))},
 ice:(g,t)=>{const O=poly([[92,14],[170,20],[214,84],[206,196],[168,242],[84,242],[46,190],[42,76]],3);g.save();g.lineJoin='round';g.strokeStyle='#0c4a78';g.lineWidth=13;g.stroke(O);const F=(p,c)=>{g.fillStyle=c;g.fill(poly(p))};g.clip(O);
  F([[92,14],[170,20],[150,70],[84,66]],'rgba(240,253,255,.86)');F([[92,14],[84,66],[70,190],[46,190],[42,76]],'rgba(196,240,255,.72)');F([[84,66],[150,70],[158,196],[70,190]],'rgba(140,215,250,.42)');F([[170,20],[214,84],[206,196],[158,196],[150,70]],'rgba(58,150,214,.66)');F([[70,190],[158,196],[168,242],[84,242],[46,190]],'rgba(86,180,232,.70)');F([[158,196],[206,196],[168,242]],'rgba(30,110,180,.75)');
  g.strokeStyle='rgba(236,252,255,.95)';g.lineWidth=5;for(const l of[[[92,14],[84,66],[150,70],[170,20]],[[84,66],[70,190],[158,196],[150,70]],[[70,190],[46,190]],[[158,196],[206,196]],[[158,196],[168,242]],[[70,190],[84,242]]]){g.beginPath();l.forEach((p,i)=>g[i?'lineTo':'moveTo'](...p));g.stroke()}g.restore()},
 lock:(g,t)=>{g.save();g.translate(128,128);g.rotate(t*PI/2);for(const[w,c]of[[30,INK],[20,'#d08a00'],[14,'#ffd21e'],[5,'#fff6bf']]){const e=(w-20)/2/96;g.strokeStyle=c;g.lineWidth=w;for(let i=0;i<4;i++){g.beginPath();g.arc(0,0,96,i*PI/2+.22-e*1,i*PI/2+PI/2-.22+e*1);g.stroke()}}g.restore();},
 lockon:(g,t)=>{FX.lock(g,t);for(let i=0;i<4;i++)at(g,128,128,i*PI/2+t*PI/2,1,()=>candy(g,poly([[128,62],[108,26],[148,26]],2),'red',{w:6,d:4,l:5,y0:20,y1:64}))},
 splash:(g,t)=>{const q=seed(9),b=[];for(let i=0;i<8;i++){const a=i*TAU/8,k=1-t**2;b.push([128+Math.cos(a)*mix(20,84,ease(t)),184+Math.sin(a)*mix(6,24,ease(t))-Math.sin(PI*cl(t))*70*(.6+q()*.8),mix(24,15,t)*k*(.7+q()*.5)])}if(t<.55)b.push([128,184-Math.sin(PI*t)*30,34*(1-t*1.4)]);blob(g,b,WATER,6)},
 spark:(g,t)=>{const k=[.6,1,.7,.35][Math.min(3,t*4|0)];candy(g,poly(star(6,96*k,30*k,t),1),'yel',{w:7,d:0,l:0});g.fillStyle='#fffbe0';g.fill(poly(star(6,56*k,20*k,t)))},
 heal:(g,t)=>{for(const[x,p,s]of[[72,0,.8],[132,.35,1.1],[190,.7,.7]]){const u=(t+p)%1,y=mix(210,56,u),k=s*Math.sin(PI*u)**.5*30,c=k/2.6;if(k>4)candy(g,poly([[x-c,y-k],[x+c,y-k],[x+c,y-c],[x+k,y-c],[x+k,y+c],[x+c,y+c],[x+c,y+k],[x-c,y+k],[x-c,y+c],[x-k,y+c],[x-k,y-c],[x-c,y-c]],1),'grn',{w:5,d:3,l:4,y0:y-k,y1:y+k})}},
 shock:(g,t)=>{const q=seed(1+(t*4|0));for(let j=0;j<3;j++){const x=64+j*64,p=[];for(let i=0;i<=5;i++)p.push([x+(i%2?1:-1)*(10+q()*16),36+i*37]);for(const[w,c]of[[22,INK],[13,'#1f7be6'],[7,'#a8f0ff'],[3,'#fff']]){g.strokeStyle=c;g.lineWidth=w;g.lineJoin='miter';g.beginPath();p.forEach((v,i)=>g[i?'lineTo':'moveTo'](...v));g.stroke()}}},
};
// ---- shots, pointing right
const SH={
 bullet:g=>{candy(g,poly([[30,128],[150,108],[150,148]]),['#f7ae10','#ffd21e','#ffe470','#ffc61e'],{w:0,d:0,l:0});candy(g,rect(136,104,78,48,[6,24,24,6]),'yel',{w:7,y0:104,y1:152})},
 rocket:(g,t=0)=>{g.save();g.translate(128,128);g.rotate(-PI/2);g.translate(-128,-128);flames(g,[[128,86,24,86+Math.sin(t*TAU)*14,0]],6);g.restore();group(g,[[poly([[82,96],[112,96],[128,60],[92,60]],2),'yel',{l:5}],[poly([[82,160],[112,160],[128,196],[92,196]],2),'yel',{l:5}],[rect(84,94,96,68,6),'red',{y0:94,y1:162}],[poly([[180,94],[236,128],[180,162]],[2,14,2]),'whi',{y0:94,y1:162}],[rect(118,94,18,68),'whi',{w:0,l:0,d:0}]])},
 grenade:g=>group(g,[[rect(108,36,40,34,4),'ste',{y0:36,y1:70}],[poly([[92,66],[164,66],[204,132],[52,132]],8),'ora',{y0:60,y1:132}],[poly([[52,132],[204,132],[172,212],[84,212]],[2,2,22,22]),'grn',{y0:130,y1:214}]]),
 fireball:(g,t=0)=>{g.save();g.translate(128,128);g.rotate(-PI/2);g.translate(-128,-128);flames(g,[[104,150,30,110+Math.sin(t*TAU)*10,-4],[152,150,30,110-Math.sin(t*TAU)*10,4],[128,166,50,150,0]],7);g.restore()},
 laser:g=>{for(const[h,c]of[[27,INK],[20,'#8a0a78'],[14,'#ff3ae0'],[6,'#ffe6fb']]){g.fillStyle=c;g.fill(rect(24-h*.2+4,128-h,204+h*.2,2*h,h))}},
 pulse:g=>{for(const[h,c]of[[27,INK],[20,'#0f3f8e'],[14,'#2fa0ff'],[6,'#e6f8ff']]){g.fillStyle=c;g.fill(rect(24-h*.2+4,128-h,204+h*.2,2*h,h))}},
 iceball:(g,t=0)=>at(g,128,128,t*PI/3,1,()=>{candy(g,poly(star(6,104,54,0),2),'cya',{w:7,d:6,l:9});candy(g,poly(ring(6,34)),['#fff','#fff','#fff','#e6fbff'],{w:0,d:0,l:0})}),
 orb:(g,t=0)=>{blob(g,[[128,128,64]],[['#43167e',1],['#7a35d8',.86],['#b06cff',.64,.06],['#e9d2ff',.34,.1]],8);for(let i=0;i<4;i++){const a=t*TAU/4+i*PI/2;candy(g,poly(star(4,24,8,a,128+92*Math.cos(a),128+92*Math.sin(a))),'mag',{w:5,d:0,l:0})}},
};
