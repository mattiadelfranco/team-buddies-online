// The backdrop, painted from nothing: lines, circular arcs and capsules only. One strip that repeats sideways.
// 1 unit = one square of the map; the strip is UW x UH units, y up from its foot.
export const UW=48,UH=12;
const C={sky:'#4bbbd0',b1:'#12a2e2',b2:'#52b6ec',b3:'#86c8f0',b4:'#b9dcf5'};
export const SKY=C.sky;
export function paint(g,PX){
 g.save();g.scale(PX,-PX);g.translate(0,-UH);g.lineJoin='round';
 const wrap=(x,w,f)=>{for(const d of[-UW,0,UW])if(x+d+w>0&&x+d-w<UW){g.save();g.translate(x+d,0);f();g.restore()}};
 const lin=(y0,y1,...s)=>{const q=g.createLinearGradient(0,y0,0,y1);s.forEach((c,i)=>q.addColorStop(i/(s.length-1),c));return q};
 // nested bands: each stroke, clipped to the shape, leaves an exact parallel band inside its edge
 const banded=(p,fill,bands)=>{g.save();g.clip(p);g.fillStyle=fill;g.fill(p);for(const[w,c]of bands){g.lineWidth=w*2;g.strokeStyle=c;g.stroke(p)}g.restore()};
 // sky: the plain colour above, then clean steps getting lighter, each with a thin light edge and a soft passage
 const steps=[[12,C.sky,'#55c0d6'],[9.3,'#0f9ce0','#2aabe8'],[8.35,'#46b0ea','#62bdee'],[7.15,'#7cc4f0','#92cdf3'],[5.7,'#aed8f5','#d4ebfb']];
 steps.forEach(([y,a,b],i)=>{const n=steps[i+1]?.[0]??0;g.fillStyle=lin(y,Math.max(n,y-3.2),a,b);g.fillRect(-1,n-.1,UW+2,y-n+.12);if(i){g.fillStyle='rgba(255,255,255,.2)';g.fillRect(-1,y-.1,UW+2,.1)}});
 // clouds: circles on a straight foot
 const cloud=(x,y,k,r)=>wrap(x,5*k,()=>{g.translate(0,y);g.scale(k,k);const p=new Path2D;const xs=r.map(q=>q[0]-q[2]),xe=r.map(q=>q[0]+q[2]),a=Math.min(...xs),b=Math.max(...xe);p.roundRect(a,0,b-a,.8,.4);for(const[cx,cy,R]of r){p.moveTo(cx+R,cy);p.arc(cx,cy,R,0,7)}
  g.save();const cl=new Path2D;cl.rect(-9,0,18,9);g.clip(cl);g.lineWidth=.16;g.strokeStyle='#7fc3ee';g.stroke(p);g.fillStyle=lin(0,2.4,'#cfe6f8','#ffffff','#ffffff');g.fill(p,'nonzero');g.restore()});
 const A=[[-1.1,.55,.6],[-.25,1.15,.85],[.75,.75,.7],[1.45,.4,.42]],B=[[-.9,.5,.52],[0,.95,.75],[.8,.5,.5]],D=[[-1.6,.5,.55],[-.8,1.0,.8],[.2,1.35,.95],[1.2,.85,.75],[1.9,.45,.45]];
 cloud(4.2,7.0,.8,B);cloud(11.5,6.1,.95,D);cloud(20.4,7.25,.75,A);cloud(28.6,6.3,1,A);cloud(35.6,7.4,.7,B);cloud(42.6,6.5,.95,D);
 // mountain: two arcs of one circle that meet in a rounded top
 const ogive=(w,h)=>{const p=new Path2D,R=(w*w+h*h)/(2*w),r=w*.2,c=Math.sqrt((R-r)**2-(R-w)**2),t=Math.atan2(c,w-R);p.moveTo(-w,-1);p.lineTo(-w,0);p.arc(R-w,0,R,Math.PI,t,true);p.arc(0,c,r,t,Math.PI-t,true);p.arc(w-R,0,R,Math.PI-t,0,true);p.lineTo(w,-1);p.closePath();return p};
 const peak=(x,w,h)=>wrap(x,w+.2,()=>{const p=ogive(w,h);
  banded(p,lin(0,h*.75,'#7ccaf4','#129fe4'),[[.42,'#4fb8ee'],[.24,'#93d1f5']]);
  // snow: a cap that ends in three hanging tongues with half-circle ends
  g.save();const cl=ogive(w-.17,h-.26);g.clip(cl);const t=w*.27,y=h*.56,s=new Path2D;s.moveTo(-w*1.6,h+1);s.lineTo(-w*1.6,y+t);const T=[[-3,.10],[-1,.02],[1,-.17],[3,.06]];
  const c=[-2.9,-1.45,0,1.45,2.9],dp=[.02,-.02,-.17,-.0,.04];for(let i=0;i<5;i++){const cx=c[i]*t,cy=y+dp[i]*h,r=t*.52;s.lineTo(cx-r,cy);s.arc(cx,cy,r,Math.PI,2*Math.PI);if(i<4){const nx=c[i+1]*t-r,m=(cx+r+nx)/2,rr=(nx-cx-r)/2,up=y+h*.1;s.lineTo(cx+r,up);s.arc(m,up,rr,Math.PI,0,true)}}s.lineTo(w*1.6,h+1);s.closePath();
  g.save();g.translate(0,-.12);g.fillStyle='rgba(8,104,180,.35)';g.fill(s);g.restore();g.fillStyle=lin(h*.45,h,'#dceefa','#ffffff','#ffffff');g.fill(s);g.restore();
  g.lineWidth=.11;g.strokeStyle='#1d8fd6';g.stroke(p)});
 // hill: a capsule or a half circle, bands inside
 const arch=(w,h)=>{const p=new Path2D;p.moveTo(-w,-1);if(h>w){p.lineTo(-w,h-w);p.arc(0,h-w,w,Math.PI,0,true);p.lineTo(w,-1)}else{const R=(w*w+h*h)/(2*h),a=Math.acos(w/R);p.lineTo(-w,0);p.arc(0,h-R,R,Math.PI-a,a,true);p.lineTo(w,-1)}p.closePath();return p};
 const hill=(x,w,h,K)=>wrap(x,w+.2,()=>{const p=arch(w,h);banded(p,lin(0,h,K[4],K[3]),K[5].map(([d,c])=>[d,K[c]]));g.lineWidth=.1;g.strokeStyle=K[0];g.stroke(p)});
 const LIL=['#a583c4','#efe4f6','#dccbea','#c3abdb','#d9c8ea',[[.62,2],[.32,1]]];
 const GRN=['#0a7c3a','#7fd08a','#3fb765','#0fa646','#2dbb5c',[[.6,2],[.3,1]]];
 for(const[x,w,h]of[[1.4,1.35,5.2],[3.6,1.1,4.1],[10.2,1.5,5.7],[12.7,1.3,4.8],[14.7,1.0,3.7],[21.8,1.45,5.4],[24.1,1.15,4.4],[31.4,1.2,4.6],[33.7,1.55,5.9],[36.2,1.2,4.5],[44.2,1.3,4.9],[46.4,1.05,3.9]])peak(x,w*1.08,h*1.27);
 for(const[x,w,h]of[[6.2,1.15,3.7],[8.2,.95,2.8],[17.3,1.2,3.9],[19.2,1.0,3.0],[26.6,.95,2.9],[28.5,1.2,3.8],[39.0,1.2,3.9],[41.1,1.0,3.1],[42.6,.8,2.3]])hill(x,w,h,LIL);
 // lollipop tree: a capsule on a straight stick
 const lolly=(x,y,w,h,s)=>wrap(x,w+.3,()=>{g.translate(0,y);const t=.13+w*.05;g.fillStyle='#f39a12';g.fillRect(-t,-.4,2*t,s+.6);g.fillStyle='#ffd21f';g.fillRect(-t*.15,-.4,t*.7,s+.6);g.lineWidth=.07;g.strokeStyle='#b05e08';g.strokeRect(-t,-.5,2*t,s+.7);
  g.fillStyle='rgba(120,60,0,.35)';g.fillRect(-t,s-.18,2*t,.3);
  const p=new Path2D;p.roundRect(-w,s,2*w,h,w);banded(p,lin(s,s+h,'#048a35','#12b04a'),[[.26,'#0b9a3f'],[.13,'#067a33']]);
  g.save();g.lineCap='round';g.lineWidth=w*.17;g.strokeStyle='#8fe08f';const r=w*.6;g.beginPath();g.moveTo(-r,s+h*.52);g.lineTo(-r,s+h-w);g.arc(0,s+h-w,r,Math.PI,Math.PI*.62,true);g.stroke();g.restore();
  g.lineWidth=.1;g.strokeStyle='#04582a';g.stroke(p)});
 for(const[x,y,w,h,s]of[[5.0,.9,.62,1.9,1.5],[9.3,1.3,.74,2.4,1.7],[16.0,1.2,.7,2.2,1.4],[23.0,1.6,.78,2.5,1.7],[30.0,1.0,.66,2.0,1.5],[37.9,1.5,.78,2.5,1.8],[45.4,1.2,.68,2.1,1.5]])lolly(x,y,w,h,s);
 for(const[x,w,h]of[[2.3,1.9,2.2],[5.6,1.5,1.6],[9.4,2.1,2.5],[13.4,1.7,1.8],[16.6,1.9,2.2],[20.3,1.6,1.7],[23.2,2.2,2.6],[26.9,1.7,1.8],[30.2,1.9,2.1],[34.6,1.8,1.9],[38.0,2.2,2.6],[41.6,1.7,1.8],[45.2,2.0,2.2],[47.6,1.4,1.5]])hill(x,w,h,GRN);
 for(const[x,y,w,h,s]of[[7.4,-.1,.8,2.2,1.1],[8.85,-.1,.6,1.5,.8],[14.9,-.1,.72,2.0,1.0],[21.6,-.1,.82,2.3,1.2],[28.6,-.1,.62,1.6,.8],[29.7,-.1,.8,2.2,1.15],[36.2,-.1,.76,2.1,1.0],[43.4,-.1,.82,2.3,1.15],[44.8,-.1,.58,1.5,.75]])lolly(x,y,w,h,s);
 // near bushes in the colour of the map's hedges, so that the backdrop ends in the land
 const BUSH=['#046b3e','#4fd69a','#1fbd7a','#04a664','#049a5c',[[.42,2],[.2,1]]];
 for(const[x,w,h]of[[.6,1.3,.95],[3.9,1.6,1.1],[10.9,1.5,1.05],[12.8,1.1,.75],[18.2,1.6,1.1],[19.9,1.1,.8],[25.2,1.6,1.1],[32.4,1.5,1.05],[34.0,1.0,.75],[40.1,1.6,1.1],[46.6,1.2,.9]])hill(x,w,h,BUSH);
 g.restore();}
