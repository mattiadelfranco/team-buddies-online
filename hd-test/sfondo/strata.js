// The rim's band on the VR map: layers of earth with toothed borders and oval stones. Repeats sideways. 64 x 60 units.
const S=16,c=document.createElement('canvas');c.width=64*S;c.height=60*S;document.body.append(c);const g=c.getContext('2d');g.scale(S,S);
const teeth=(y,a,n,o=0)=>{const p=[];for(let i=-1;i<=n+1;i++){const x=(i+o)*64/n;p.push([x,y+a*[0,.6,-.3,.8,.1,1,-.2,.5][((i%n)+n)%n%8]],[x+64/n*.55,y-a*[.7,.2,1,.4,.8,.1,.6,.9][((i%n)+n)%n%8]])}return p};
const layer=(y,a,n,o,col,edge,hi)=>{const p=teeth(y,a,n,o),q=new Path2D,l=new Path2D;p.forEach((v,i)=>{q[i?'lineTo':'moveTo'](...v);l[i?'lineTo':'moveTo'](...v)});q.lineTo(80,70);q.lineTo(-20,70);q.closePath();g.fillStyle=col;g.fill(q);g.save();g.clip(q);g.lineJoin='round';if(hi){g.lineWidth=2.4;g.strokeStyle=hi;g.stroke(l)}g.lineWidth=.9;g.strokeStyle=edge;g.stroke(l);g.restore()};
const stone=(x,y,rx,ry,r,K)=>{for(const d of[-64,0,64]){const e=k=>{const p=new Path2D;p.ellipse(x+d,y,rx*k,ry*k,r,0,7);return p};g.fillStyle=K[0];g.fill(e(1.22));g.fillStyle=K[1];g.fill(e(1));g.save();g.clip(e(1));g.fillStyle=K[2];g.translate(-rx*.16,-ry*.3);g.fill(e(.72));g.restore()}};
layer(-3,0,4,0,'#f8d088','#f8d088');layer(5.5,1,8,0,'#f8c078','#e8a868','#f8e8b0');
const W=['#d8985c','#f8f0d0','#fffbe8'],D=['#d08850','#704050','#905060'],Y=['#804858','#f8e8b0','#fff6d0'];
for(const[x,y,a,b,r]of[[6,4,3.4,1.9,.1],[17,8,2.6,1.5,-.15],[28,3.8,3,1.7,-.1],[39,8.3,3.6,1.9,.1],[51,4,2.6,1.5,.1],[60,8.6,2.2,1.3,0]])stone(x,y,a,b,r,W);
layer(13.5,1.1,9,.2,'#f0b070','#d08850','#f8c888');
for(const[x,y,a,b,r]of[[3,20.5,2.8,1.6,.1],[13,18,2.2,1.3,-.1],[23,21.5,3.4,1.8,.08],[35,18.4,2.5,1.4,-.12],[46,21.4,3,1.7,.1],[57,18.2,2.4,1.4,0]])stone(x,y,a,b,r,D);
layer(26,.9,8,.4,'#704050','#583040');layer(29.4,1,9,.1,'#e08868','#a85868','#f0a884');layer(35,1.1,7,.3,'#d06870','#a04c60','#e08880');
for(const[x,y,a,b,r]of[[9,34.2,3,1.6,-.08],[24,38.6,3.6,1.9,.1],[41,34.4,2.6,1.5,.1],[55,38.8,3.2,1.7,-.1]])stone(x,y,a,b,r,Y);
layer(42.5,1.1,9,.35,'#a85868','#804858','#c06c74');
for(const[x,y,a,b,r]of[[3,47.4,2.6,1.5,.1],[17,46.6,2.2,1.3,0],[33,47.8,3.4,1.8,-.1],[48,46.8,2.6,1.4,.1]])stone(x,y,a,b,r,Y);
layer(51.5,.9,8,.1,'#804858','#643848','#985868');layer(55,.9,9,.5,'#f0b070','#583040','#f8d088');window.done=1;
