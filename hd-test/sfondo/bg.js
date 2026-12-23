// The backdrop, painted from nothing: lines, circular arcs and capsules only. One strip that repeats sideways.
// 1 unit = one square of the map; the strip is UW x UH units, y up from its foot.
export const UW=48,UH=12,UB=3; // UB: painted on below the foot, so that where the map's rim is low the bushes go on down
const C={sky:'#4bbbd0',b1:'#12a2e2',b2:'#52b6ec',b3:'#86c8f0',b4:'#b9dcf5'};
export const SKY=C.sky;
export function paint(g,PX,theme='green'){
 const TH=THEMES[theme];
 g.save();g.scale(PX,-PX);g.translate(0,-UH);g.lineJoin='round';
 const wrap=(x,w,f)=>{for(const d of[-UW,0,UW])if(x+d+w>0&&x+d-w<UW){g.save();g.translate(x+d,0);f();g.restore()}};
 const lin=(y0,y1,...s)=>{const q=g.createLinearGradient(0,y0,0,y1);s.forEach((c,i)=>q.addColorStop(i/(s.length-1),c));return q};
 // nested bands: each stroke, clipped to the shape, leaves an exact parallel band inside its edge
 const banded=(p,fill,bands)=>{g.save();g.clip(p);g.fillStyle=fill;g.fill(p);for(const[w,c]of bands){g.lineWidth=w*2;g.strokeStyle=c;g.stroke(p)}g.restore()};
 // sky: the plain colour above, then clean steps getting lighter, each with a thin light edge and a soft passage
 const steps=TH.sky;
 steps.forEach(([y,a,b],i)=>{const n=steps[i+1]?.[0]??0;g.fillStyle=lin(y,Math.max(n,y-3.2),a,b);g.fillRect(-1,n-.1,UW+2,y-n+.12);if(i){g.fillStyle='rgba(255,255,255,'+(TH.edge??.2)+')';g.fillRect(-1,y-.1,UW+2,.1)}});
 // clouds: circles on a straight foot
 const cloud=(x,y,k,r)=>wrap(x,5*k,()=>{g.translate(0,y);g.scale(k,k);const p=new Path2D;const xs=r.map(q=>q[0]-q[2]),xe=r.map(q=>q[0]+q[2]),a=Math.min(...xs),b=Math.max(...xe);p.roundRect(a,0,b-a,.8,.4);for(const[cx,cy,R]of r){p.moveTo(cx+R,cy);p.arc(cx,cy,R,0,7)}
  g.save();const cl=new Path2D;cl.rect(-9,0,18,9);g.clip(cl);g.lineWidth=.16;g.strokeStyle=TH.cloud[0];g.stroke(p);g.fillStyle=lin(0,2.4,TH.cloud[1],TH.cloud[2],TH.cloud[2]);g.fill(p,'nonzero');g.restore()});
 const A=[[-1.1,.55,.6],[-.25,1.15,.85],[.75,.75,.7],[1.45,.4,.42]],B=[[-.9,.5,.52],[0,.95,.75],[.8,.5,.5]],D=[[-1.6,.5,.55],[-.8,1.0,.8],[.2,1.35,.95],[1.2,.85,.75],[1.9,.45,.45]];
 const clouds=()=>{cloud(4.2,7.0,.8,B);cloud(11.5,6.1,.95,D);cloud(20.4,7.25,.75,A);cloud(28.6,6.3,1,A);cloud(35.6,7.4,.7,B);cloud(42.6,6.5,.95,D);};
 // mountain: two arcs of one circle that meet in a rounded top
 const ogive=(w,h)=>{const p=new Path2D,R=(w*w+h*h)/(2*w),r=w*.2,c=Math.sqrt((R-r)**2-(R-w)**2),t=Math.atan2(c,w-R);p.moveTo(-w,-1);p.lineTo(-w,0);p.arc(R-w,0,R,Math.PI,t,true);p.arc(0,c,r,t,Math.PI-t,true);p.arc(w-R,0,R,Math.PI-t,0,true);p.lineTo(w,-1);p.closePath();return p};
 const peak=(x,w,h,K=PK.blue)=>wrap(x,w+.2,()=>{const p=ogive(w,h);
  banded(p,lin(0,h*.75,K[4],K[3]),[[.42,K[2]],[.24,K[1]]]);
  if(K[5]){// snow: a cap that ends in three hanging tongues with half-circle ends
  g.save();const cl=ogive(w-.17,h-.26);g.clip(cl);const t=w*.27,y=h*(K[8]||.56),s=new Path2D;s.moveTo(-w*1.6,h+1);s.lineTo(-w*1.6,y+t);const T=[[-3,.10],[-1,.02],[1,-.17],[3,.06]];
  const c=[-2.9,-1.45,0,1.45,2.9],dp=[.02,-.02,-.17,-.0,.04];for(let i=0;i<5;i++){const cx=c[i]*t,cy=y+dp[i]*h,r=t*.52;s.lineTo(cx-r,cy);s.arc(cx,cy,r,Math.PI,2*Math.PI);if(i<4){const nx=c[i+1]*t-r,m=(cx+r+nx)/2,rr=(nx-cx-r)/2,up=y+h*(K[8]?.03:.1);s.lineTo(cx+r,up);s.arc(m,up,rr,Math.PI,0,true)}}s.lineTo(w*1.6,h+1);s.closePath();
  g.save();g.translate(0,-.12);g.fillStyle=K[6];g.fill(s);g.restore();g.fillStyle=lin(h*.45,h,K[5],K[7]||'#ffffff',K[7]||'#ffffff');g.fill(s);g.restore()}
  g.lineWidth=.11;g.strokeStyle=K[0];g.stroke(p)});
 // hill: a capsule or a half circle, bands inside
 const arch=(w,h)=>{const p=new Path2D;p.moveTo(-w,-1);if(h>w){p.lineTo(-w,h-w);p.arc(0,h-w,w,Math.PI,0,true);p.lineTo(w,-1)}else{const R=(w*w+h*h)/(2*h),a=Math.acos(w/R);p.lineTo(-w,0);p.arc(0,h-R,R,Math.PI-a,a,true);p.lineTo(w,-1)}p.closePath();return p};
 const hill=(x,w,h,K)=>wrap(x,w+.2,()=>{const p=arch(w,h);banded(p,lin(0,h,K[4],K[3]),K[5].map(([d,c])=>[d,K[c]]));g.lineWidth=.1;g.strokeStyle=K[0];g.stroke(p)});
 const LIL0=['#a583c4','#efe4f6','#dccbea','#c3abdb','#d9c8ea',[[.62,2],[.32,1]]];
 const GRN0=['#0a7c3a','#7fd08a','#3fb765','#0fa646','#2dbb5c',[[.6,2],[.3,1]]];
 // lollipop tree: a capsule on a straight stick
 const lolly=(x,y,w,h,s,K=LK.green)=>wrap(x,w+.3,()=>{g.translate(0,y);const t=.13+w*.05;g.fillStyle=K[6]||'#f39a12';g.fillRect(-t,-.4,2*t,s+.6);g.fillStyle=K[7]||'#ffd21f';g.fillRect(-t*.15,-.4,t*.7,s+.6);g.lineWidth=.07;g.strokeStyle=K[8]||'#b05e08';g.strokeRect(-t,-.5,2*t,s+.7);
  g.fillStyle='rgba(120,60,0,.35)';g.fillRect(-t,s-.18,2*t,.3);
  const p=new Path2D;p.roundRect(-w,s,2*w,h,w);banded(p,lin(s,s+h,K[2],K[3]),[[.26,K[4]],[.13,K[1]]]);
  g.save();g.lineCap='round';g.lineWidth=w*.17;g.strokeStyle=K[5];const r=w*.6;g.beginPath();g.moveTo(-r,s+h*.52);g.lineTo(-r,s+h-w);g.arc(0,s+h-w,r,Math.PI,Math.PI*.62,true);g.stroke();g.restore();
  g.lineWidth=.1;g.strokeStyle=K[0];g.stroke(p)});

 const line=(p,c,w=.1)=>{g.lineWidth=w;g.strokeStyle=c;g.stroke(p)},poly=q=>{const p=new Path2D;q.forEach((a,i)=>p[i?'lineTo':'moveTo'](...a));p.closePath();return p};
 const soft=(q,r)=>{const p=new Path2D,n=q.length,m=(a,b)=>[(a[0]+b[0])/2,(a[1]+b[1])/2];p.moveTo(...m(q[n-1],q[0]));q.forEach((a,i)=>p.arcTo(...a,...m(a,q[(i+1)%n]),r));p.closePath();return p};
 // fir: three rounded triangles, each with its bands; snow lies on them if there is any
 const fir=(x,y,w,h,s,K)=>wrap(x,w+.3,()=>{g.translate(0,y);g.fillStyle=K[6];g.fillRect(-w*.14,-.4,w*.28,s+.7);g.lineWidth=.07;g.strokeStyle=K[7];g.strokeRect(-w*.14,-.5,w*.28,s+.8);
  for(let i=0;i<3;i++){const b=s+h*.27*i,k=1-i*.2,p=soft([[-w*k,b],[w*k,b],[0,b+h*.5]],.13);banded(p,lin(b,b+h*.5,K[2],K[3]),[[.2,K[4]],[.1,K[1]]]);
   if(K[5]){g.save();g.clip(p);const r=w*k*.3,Y=b+h*.25,q=new Path2D;q.moveTo(-w,b+h);q.lineTo(-w,Y);for(let j=-2;j<2;j++)q.arc(j*r+r/2,Y,r/2,Math.PI,0,false);q.lineTo(w,Y);q.lineTo(w,b+h);q.closePath();g.fillStyle=K[5];g.fill(q);g.restore()}line(p,K[0])}});
 const pyramid=(x,w,h,K)=>wrap(x,w+.2,()=>{const l=poly([[-w,-1],[-w,0],[0,h],[w*.42,0],[w*.42,-1]]),r=poly([[w*.42,-1],[w*.42,0],[0,h],[w,0],[w,-1]]);banded(l,lin(0,h,K[4],K[3]),[[.26,K[1]]]);g.save();g.clip(l);g.fillStyle=K[2];for(let y=.7;y<h;y+=.8)g.fillRect(-w,y,2*w,.09);g.restore();g.fillStyle=K[5];g.fill(r);g.save();g.clip(r);g.fillStyle=K[6];for(let y=.7;y<h;y+=.8)g.fillRect(-w,y,2*w,.09);g.restore();const o=soft([[-w,-1],[-w,0],[0,h],[w,0],[w,-1]],.06);line(o,K[0]);line(poly([[0,h],[w*.42,0],[0,h]]),K[0],.06)});
 const mesa=(x,w,h,K)=>wrap(x,w+.2,()=>{const p=soft([[-w,-1],[-w*.86,h*.45],[-w*.62,h*.55],[-w*.58,h],[w*.58,h],[w*.62,h*.55],[w*.86,h*.45],[w,-1]],.16);banded(p,lin(0,h,K[4],K[3]),[]);g.save();g.clip(p);[[.80,.10,K[1]],[.62,.06,K[2]],[.40,.09,K[2]],[.2,.05,K[1]]].forEach(([y,t,c])=>{g.fillStyle=c;g.fillRect(-w,h*y,2*w,h*t)});g.fillStyle=K[1];g.fillRect(-w,h-.16,2*w,.2);g.restore();line(p,K[0])});
 const ziggurat=(x,w,h,K)=>wrap(x,w+.2,()=>{const n=4;for(let i=0;i<n;i++){const k=1-i*.21,y=h*.21*i,p=soft([[-w*k,y-(i?0:1)],[-w*k+.12,y+h*.21],[w*k-.12,y+h*.21],[w*k,y-(i?0:1)]],.07);banded(p,lin(y,y+h*.21,K[4],K[3]),[]);g.fillStyle=K[1];g.fillRect(-w*k+.16,y+h*.21-.2,2*w*k-.32,.12);line(p,K[0],.09)}
  g.fillStyle=K[2];g.fillRect(-w*.16,-.2,w*.32,h*.84);g.fillStyle=K[5];for(let y=.1;y<h*.8;y+=.28)g.fillRect(-w*.16,y,w*.32,.08);g.lineWidth=.07;g.strokeStyle=K[0];g.strokeRect(-w*.16,-.2,w*.32,h*.84);
  const t=soft([[-w*.27,h*.84],[-w*.27,h*1.06],[w*.27,h*1.06],[w*.27,h*.84]],.06);banded(t,K[3],[[.09,K[1]]]);line(t,K[0],.09);const d=new Path2D;d.moveTo(-.13,h*.84);d.lineTo(-.13,h*.95);d.arc(0,h*.95,.13,Math.PI,0,true);d.lineTo(.13,h*.84);g.fillStyle=K[0];g.fill(d)});
 const cactus=(x,y,k,K)=>wrap(x,1.6*k,()=>{g.translate(0,y);g.scale(k,k);const c=(q,w)=>{const p=new Path2D;q(p);g.lineCap='round';for(const[t,c]of[[w+.2,K[0]],[w,K[1]],[w-.18,K[3]]]){g.lineWidth=t;g.strokeStyle=c;g.stroke(p)}g.lineWidth=.07;g.strokeStyle=K[5];g.save();g.translate(-w*.2,0);g.stroke(p);g.restore()};c(p=>{p.moveTo(0,.9);p.lineTo(-.45,.9);p.arcTo(-.95,.9,-.95,1.5,.4);p.lineTo(-.95,1.75)},.42);c(p=>{p.moveTo(0,1.3);p.lineTo(.45,1.3);p.arcTo(.95,1.3,.95,1.9,.4);p.lineTo(.95,2.2)},.42);c(p=>{p.moveTo(0,-.6);p.lineTo(0,2.7)},.66)});
 const palm=(x,y,k,d,K)=>wrap(x,2.4*k,()=>{g.translate(0,y);g.scale(k*d,k);const p=new Path2D;p.arc(6,0,6.0,Math.PI+.14,Math.PI-.52,true);g.lineCap='butt';for(const[w,c]of[[.46,'#6e3a14'],[.32,'#c47a34'],[.1,'#e6a354']]){g.lineWidth=w;g.strokeStyle=c;g.stroke(p)}g.translate(6-6*Math.cos(.52),6*Math.sin(.52));
  for(const[a,l]of[[2.75,1.7],[.4,1.7],[3.5,1.5],[-.35,1.5],[2.1,1.35],[1.05,1.35]]){const q=new Path2D,ex=l*Math.cos(a),ey=l*Math.sin(a)-.45,mx=l*.55*Math.cos(a),my=l*.55*Math.sin(a)+.42;q.moveTo(0,-.05);q.quadraticCurveTo(mx,my+.42,ex,ey);q.quadraticCurveTo(mx*.95,my-.22,0,-.05);q.closePath();banded(q,K[3],[[.12,K[4]]]);line(q,K[0],.09)}
  g.fillStyle='#7a4316';for(const[a,b]of[[-.14,-.12],[.16,-.16]]){g.beginPath();g.arc(a,b,.15,0,7);g.fill()}});
 const crater=(x,w,h,K)=>hill(x,w,h,K),dome=(x,k)=>wrap(x,1.6*k,()=>{g.scale(k,k);const p=new Path2D;p.moveTo(-1.2,-1);p.lineTo(-1.2,.35);p.arc(0,.35,1.2,Math.PI,0,true);p.lineTo(1.2,-1);p.closePath();banded(p,lin(0,1.5,'#3f7fb8','#8fd8f5'),[[.24,'#6fc0ea'],[.12,'#d7f4ff']]);line(p,'#1b3d66');g.fillStyle='#c9ced8';g.fillRect(-1.3,-1,2.6,1.4);g.fillStyle='#f0b420';g.fillRect(-1.3,.16,2.6,.12);g.lineWidth=.09;g.strokeStyle='#3b4152';g.strokeRect(-1.3,-1.1,2.6,1.5);g.beginPath();g.moveTo(0,1.55);g.lineTo(0,2.35);g.stroke();g.fillStyle='#ff5a4a';g.beginPath();g.arc(0,2.4,.13,0,7);g.fill()});
 const planet=(x,y,r,K,ring)=>wrap(x,2.2*r,()=>{g.translate(0,y);const c=new Path2D;c.arc(0,0,r,0,7);const R=(a,b)=>{if(!ring)return;g.save();g.rotate(-.3);g.scale(1,.28);g.beginPath();g.arc(0,0,r*1.65,a,b);g.lineWidth=.42;g.strokeStyle=K[0];g.stroke();g.lineWidth=.28;g.strokeStyle=K[5];g.stroke();g.restore()};R(0,Math.PI);banded(c,lin(-r,r,K[4],K[3]),[[.3,K[2]],[.13,K[1]]]);g.save();g.clip(c);g.fillStyle=K[2];for(const[a,b,q]of[[-.35,.3,.2],[.35,-.1,.27],[-.1,-.5,.16]]){g.beginPath();g.arc(a*r,b*r,q*r,0,7);g.fill()}g.restore();line(c,K[0]);R(Math.PI,2*Math.PI)});
 const stars=()=>{let q=11;const r=()=>(q=q*16807%2147483647)/2147483647;for(let i=0;i<150;i++){const x=r()*UW,y=3+r()*9,k=.03+r()*.05;g.fillStyle=i%5?'#ffffff':i%2?'#ffe28a':'#9fd4ff';if(i%9){g.beginPath();g.arc(x,y,k,0,7);g.fill()}else{const l=k*4;g.beginPath();g.moveTo(x,y+l);for(let j=0;j<4;j++){const a=Math.PI/2*(1-j);g.arcTo(x,y,x+l*Math.cos(a-Math.PI/2),y+l*Math.sin(a-Math.PI/2),l*.8);g.lineTo(x+l*Math.cos(a-Math.PI/2),y+l*Math.sin(a-Math.PI/2))}g.fill()}}};
 const PEAKS=[[1.4,1.35,5.2],[3.6,1.1,4.1],[10.2,1.5,5.7],[12.7,1.3,4.8],[14.7,1.0,3.7],[21.8,1.45,5.4],[24.1,1.15,4.4],[31.4,1.2,4.6],[33.7,1.55,5.9],[36.2,1.2,4.5],[44.2,1.3,4.9],[46.4,1.05,3.9]],LILAC=[[6.2,1.15,3.7],[8.2,.95,2.8],[17.3,1.2,3.9],[19.2,1.0,3.0],[26.6,.95,2.9],[28.5,1.2,3.8],[39.0,1.2,3.9],[41.1,1.0,3.1],[42.6,.8,2.3]],BACK=[[5.0,.9,.62,1.9,1.5],[9.3,1.3,.74,2.4,1.7],[16.0,1.2,.7,2.2,1.4],[23.0,1.6,.78,2.5,1.7],[30.0,1.0,.66,2.0,1.5],[37.9,1.5,.78,2.5,1.8],[45.4,1.2,.68,2.1,1.5]],HILLS=[[2.3,1.9,2.2],[5.6,1.5,1.6],[9.4,2.1,2.5],[13.4,1.7,1.8],[16.6,1.9,2.2],[20.3,1.6,1.7],[23.2,2.2,2.6],[26.9,1.7,1.8],[30.2,1.9,2.1],[34.6,1.8,1.9],[38.0,2.2,2.6],[41.6,1.7,1.8],[45.2,2.0,2.2],[47.6,1.4,1.5]],FRONT=[[7.4,-.1,.8,2.2,1.1],[8.85,-.1,.6,1.5,.8],[14.9,-.1,.72,2.0,1.0],[21.6,-.1,.82,2.3,1.2],[28.6,-.1,.62,1.6,.8],[29.7,-.1,.8,2.2,1.15],[36.2,-.1,.76,2.1,1.0],[43.4,-.1,.82,2.3,1.15],[44.8,-.1,.58,1.5,.75]],NEAR=[[.6,1.3,.95],[3.9,1.6,1.1],[10.9,1.5,1.05],[12.8,1.1,.75],[18.2,1.6,1.1],[19.9,1.1,.8],[25.2,1.6,1.1],[32.4,1.5,1.05],[34.0,1.0,.75],[40.1,1.6,1.1],[46.6,1.2,.9]];
 const all=(l,f)=>l.forEach((q,i)=>f(...q,i));
 TH.draw({g,peak,hill,lolly,fir,pyramid,mesa,ziggurat,cactus,palm,dome,planet,stars,clouds,all,PEAKS,LILAC,BACK,HILLS,FRONT,NEAR});
 // below the foot: rows of the same bushes, each row a little deeper in shade
 for(const[y,o]of[[-1,0],[-1.95,1.2],[-2.9,.5],[-3.7,1.6]]){for(let i=0;i<20;i++){g.save();g.translate(0,y);hill(o+i*2.4,1.6+[.1,.25,0,.18][i%4],1.05+[.12,.3,0,.2][i%4],TH.near());g.restore()}}
 g.restore();}

// palettes: [outline, light band, second band, top of the fill, foot of the fill, bands]
const bd=[[.6,2],[.3,1]],PK={blue:['#1d8fd6','#93d1f5','#4fb8ee','#129fe4','#7ccaf4','#dceefa','rgba(8,104,180,.35)'],
 mist:['#2d7f86','#8fcdbf','#5fb3a8','#3b9a96','#8fd0bc'],ice:['#4c9fd4','#d3eefb','#9ed4f2','#6fbdea','#b6e1f7','#eaf6fd','rgba(40,120,180,.3)'],
 volcano:['#5e2f4a','#b5789a','#93597e','#7c4568','#a56c86','#f0702a','rgba(60,10,30,.4)','#ffb02e',.8]};
const LK={green:['#04582a','#067a33','#048a35','#12b04a','#0b9a3f','#8fe08f'],deep:['#063f2c','#0a5e3c','#0a6b42','#179257','#0f7c4b','#6fcf9a','#8a5226','#b9783c','#4f2a10'],
 pink:['#8c2f5e','#c24d83','#d9608f','#f590b0','#e6769f','#ffd0dc']};
const HK={lilac:['#a583c4','#efe4f6','#dccbea','#c3abdb','#d9c8ea',[[.62,2],[.32,1]]],green:['#0a7c3a','#7fd08a','#3fb765','#0fa646','#2dbb5c',bd],bush:['#046b3e','#4fd69a','#1fbd7a','#04a664','#049a5c',[[.42,2],[.2,1]]],
 teal:['#2a8a80','#a5dccb','#7cc9b6','#58b3a2','#7ac6b2',bd],pine:['#0b5a34','#62b77e','#2f965a','#0f7a44','#23905a',bd],pineb:['#074a2e','#3fae76','#1a8c58','#086b42','#076840',[[.42,2],[.2,1]]],
 icel:['#8fb0d8','#eef4fc','#d9e6f6','#c2d5ee','#d8e5f6',bd],snow:['#7fb4d9','#ffffff','#e6f3fb','#d3e9f7','#f2f9fe',bd],snowb:['#6aa6d0','#ffffff','#eef7fd','#dceefa','#ffffff',[[.42,2],[.2,1]]],
 dune:['#c98a12','#ffeb8f','#fbd95a','#f5c52c','#f9d454',bd],duneb:['#b5760c','#ffe068','#f6c832','#eeb514','#f2c02a',[[.42,2],[.2,1]]],far:['#d9a268','#fbe3bd','#f5d3a2','#edc088','#f3d2a4',bd],
 jungle:['#1d6a1e','#a6d65a','#6fb83a','#3f972a','#5aae36',bd],jungleb:['#14521f','#7cc244','#4a9e30','#2a7f26','#2c7c28',[[.42,2],[.2,1]]],jfar:['#4a9a7e','#c3ead0','#97d6b4','#6fbf9a','#93d2b0',bd],
 moon:['#6b5230','#e8cf98','#d0b27a','#b8965e','#c9a86e',bd],moonb:['#584224','#dcbf84','#bd9c62','#a2814a','#a2814a',[[.42,2],[.2,1]]],mfar:['#4a3a7a','#a18fd0','#7f6cb4','#64529a','#7a68b0',bd]};
const FK={pine:['#063f2c','#0a5e3c','#0a6b42','#189a5c','#0f7c4b',0,'#8a5226','#4f2a10'],snow:['#0a5148','#12806e','#0f7565','#25a88c','#17907a','#ffffff','#9a6236','#5a3318']};
const PY=['#a8640c','#fff0a8','#f0bc3c','#f8d25a','#f4c23e','#d4932a','#b87a1c'],ME=['#a34d1c','#f8bd84','#d9783a','#ee9a58','#e48a48'],ZG=['#4c5a48','#dfe6c8','#a3ae92','#c2ccaa','#9aa88a','#7d8a70'];
const CK=['#1c5c2c','#2f8a3e','','#4bb455','','#a8e08a'],PM=['#145c26','','','#2fae44','#7fd65c'];
export const THEMES={
 green:{near:()=>HK.bush,sky:[[12,'#4bbbd0','#55c0d6'],[9.3,'#0f9ce0','#2aabe8'],[8.35,'#46b0ea','#62bdee'],[7.15,'#7cc4f0','#92cdf3'],[5.7,'#aed8f5','#d4ebfb']],cloud:['#7fc3ee','#cfe6f8','#ffffff'],apron:['#02563a','#28c484','#049e60','#048650'],
  draw(o){o.clouds();o.all(o.PEAKS,(x,w,h)=>o.peak(x,w*1.08,h*1.27));o.all(o.LILAC,(x,w,h)=>o.hill(x,w,h,HK.lilac));o.all(o.BACK,(...q)=>o.lolly(...q.slice(0,5)));o.all(o.HILLS,(x,w,h)=>o.hill(x,w,h,HK.green));o.all(o.FRONT,(...q)=>o.lolly(...q.slice(0,5)));o.all(o.NEAR,(x,w,h)=>o.hill(x,w,h,HK.bush))}},
 woods:{near:()=>HK.pineb,sky:[[12,'#3fa9b8','#4bb4c0'],[9.3,'#2f9cb8','#48acc2'],[8.35,'#5ab8c6','#74c6ce'],[7.15,'#8ad0d2','#a0dad8'],[5.7,'#b6e4dc','#dcf3e6']],cloud:['#7cc8c8','#d2ece6','#ffffff'],apron:['#053c26','#2f9e68','#0c7a48','#0a633c'],
  draw(o){o.clouds();o.all(o.PEAKS,(x,w,h)=>o.peak(x,w*1.15,h*1.12,PK.mist));o.all(o.LILAC,(x,w,h)=>o.hill(x,w,h,HK.teal));o.all(o.BACK,(x,y,w,h,s,i)=>o.fir(x,y,w*1.25,h*1.55,s*.7,FK.pine));o.all(o.HILLS,(x,w,h)=>o.hill(x,w,h,HK.pine));o.all(o.FRONT,(x,y,w,h,s,i)=>i%3==1?o.lolly(x,y,w,h,s,LK.deep):o.fir(x,y,w*1.2,h*1.5,s*.6,FK.pine));o.all(o.NEAR,(x,w,h)=>o.hill(x,w,h,HK.pineb))}},
 snow:{near:()=>HK.snowb,sky:[[12,'#7cc6e6','#8accea'],[9.3,'#5ab4e6','#72c0ea'],[8.35,'#86c9ee','#9dd3f1'],[7.15,'#aedaf4','#c2e3f7'],[5.7,'#d2eafa','#f0f8fe']],cloud:['#a4d3ef','#e0effa','#ffffff'],apron:['#7fb0d2','#ffffff','#e9f4fb','#d6e9f6'],edge:.35,
  draw(o){o.clouds();o.all(o.PEAKS,(x,w,h)=>o.peak(x,w*1.12,h*1.3,PK.ice));o.all(o.LILAC,(x,w,h)=>o.hill(x,w,h,HK.icel));o.all(o.BACK,(x,y,w,h,s)=>o.fir(x,y,w*1.25,h*1.45,s*.7,FK.snow));o.all(o.HILLS,(x,w,h)=>o.hill(x,w,h,HK.snow));o.all(o.FRONT,(x,y,w,h,s)=>o.fir(x,y,w*1.25,h*1.45,s*.6,FK.snow));o.all(o.NEAR,(x,w,h)=>o.hill(x,w,h,HK.snowb))}},
 desert:{near:()=>HK.duneb,sky:[[12,'#49b9cc','#56c1d0'],[9.3,'#5cc3d2','#7bcfd6'],[8.35,'#95d8d6','#aee0d4'],[7.15,'#cbe8cc','#e2eec4'],[5.7,'#f4eebc','#fff6d2']],cloud:['#a9dcd6','#f6ecd0','#ffffff'],apron:['#a86c0a','#ffe27a','#f2c02a','#e6ac18'],edge:.3,
  draw(o){o.clouds();o.all(o.LILAC,(x,w,h)=>o.hill(x,w*1.2,h*.8,HK.far));o.all([[2.6,3.2,5.6],[6.4,2,3.6],[25.2,3.4,6],[29.4,2.2,4],[44,2.6,4.8]],(x,w,h)=>o.pyramid(x,w,h,PY));o.all([[13.4,2.1,4.7],[16.6,1.4,3.5],[35.6,2.3,5.1],[39,1.4,3.6]],(x,w,h)=>o.mesa(x,w,h,ME));o.all(o.HILLS,(x,w,h)=>o.hill(x,w*1.15,h*.85,HK.dune));
   o.palm(9.2,.4,1.25,1,PM);o.palm(10.4,.2,.95,-1,PM);o.cactus(18.8,.7,.95,CK);o.cactus(20.4,.3,.7,CK);o.cactus(4.4,.4,.9,CK);o.palm(31.8,.4,1.3,-1,PM);o.cactus(42,.5,1,CK);o.cactus(27.4,.4,.8,CK);o.palm(46.8,.3,1.1,1,PM);o.cactus(36.8,.4,.75,CK);o.all(o.NEAR,(x,w,h)=>o.hill(x,w*1.15,h*.8,HK.duneb))}},
 jungle:{near:()=>HK.jungleb,sky:[[12,'#3fa7a0','#4bb2a6'],[9.3,'#35a596','#4fb39e'],[8.35,'#66bfa2','#82cba6'],[7.15,'#a0d6a6','#b8dfac'],[5.7,'#d0eab4','#f0f6cc']],cloud:['#8accaa','#e2f0d0','#ffffff'],apron:['#174818','#7cba40','#3c8c28','#2e7622'],
  draw(o){o.clouds();o.all([[12.6,3.2,7.0],[25.4,2.2,5.4],[34.4,3.5,7.6]],(x,w,h)=>o.peak(x,w,h,PK.volcano));o.all(o.LILAC,(x,w,h)=>o.hill(x,w*1.15,h*1.1,HK.jfar));o.all(o.PEAKS,(x,w,h)=>o.hill(x,w*1.1,h*.75,HK.jfar));o.all(o.BACK,(x,y,w,h,s,i)=>o.palm(x,y,1.15+(i%3)*.15,i%2?1:-1,PM));o.all(o.HILLS,(x,w,h)=>o.hill(x,w,h,HK.jungle));o.all(o.FRONT,(x,y,w,h,s,i)=>i%2?o.lolly(x,y,w,h,s,LK.pink):o.palm(x,y,1.05,i%4?1:-1,PM));o.all(o.NEAR,(x,w,h)=>o.hill(x,w,h,HK.jungleb))}},
 temple:{near:()=>HK.bush,sky:[[12,'#4bbbd0','#57c2d2'],[9.3,'#46b6da','#60c2de'],[8.35,'#7bcde2','#94d7e2'],[7.15,'#aee1dc','#c4e9d6'],[5.7,'#dcf1d0','#f6f9da']],cloud:['#92d2dc','#e4f1dc','#ffffff'],apron:['#02563a','#5ccf6a','#1fa648','#148c3c'],
  draw(o){o.clouds();o.all(o.LILAC,(x,w,h)=>o.hill(x,w*1.2,h,HK.jfar));o.all([[3.4,2.9,6.2],[13.4,2.1,4.6],[24.6,3.1,6.6],[34.4,2.2,4.8],[44.6,2.4,5.2]],(x,w,h)=>o.ziggurat(x,w,h,ZG));o.all(o.HILLS,(x,w,h)=>o.hill(x,w,h*.85,HK.green));o.all(o.FRONT,(x,y,w,h,s,i)=>i%2?o.lolly(x,y,w,h,s):o.palm(x,y,1.1,i%4?1:-1,PM));o.all(o.NEAR,(x,w,h)=>o.hill(x,w,h,HK.bush))}},
 space:{near:()=>HK.moonb,sky:[[12,'#1a1440','#20184a'],[9.3,'#261c58','#2c2162'],[8.35,'#33276e','#3b2d7a'],[7.15,'#473588','#513d94'],[5.7,'#6248a2','#8a62b8']],cloud:['#fff','#fff','#fff'],apron:['#4c381c','#dcbf84','#b8965e','#9c7c48'],edge:.1,
  draw(o){o.stars();o.planet(9,7.6,1.5,['#7a2f1c','#ffc68a','#f49a58','#ea7a3c','#c9552a','#ffd98a'],1);o.planet(27.5,8.6,.8,['#1f5a7a','#c0f0ff','#7fd0ea','#4fb0d8','#2f86b8'],0);o.planet(39.5,7.4,1.9,['#5a2f7a','#f0c8ff','#c890e6','#aa6cd4','#8449b0'],0);o.all(o.PEAKS,(x,w,h)=>o.hill(x,w*1.1,h*.78,HK.mfar));o.all(o.HILLS,(x,w,h)=>o.hill(x,w,h,HK.moon));o.dome(6.4,1.1);o.dome(17.6,.85);o.dome(29.2,1.15);o.dome(43.2,.95);o.all(o.NEAR,(x,w,h)=>o.hill(x,w,h,HK.moonb))}}};
