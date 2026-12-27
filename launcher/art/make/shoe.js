// The shoes of the game's HD buddies (tall round toes, a lower heel, a sole that stands out, polished), for art.html:
// shod(buddy) puts them on a Buddy of the web site's models.
import * as T from 'three';import {FX} from './js/kit/actors.js';
const {part,lit,loft}=FX;
// slices from the heel to the toes: z, half its width, its height
const SHOE=[[-.50,.16,.36],[-.42,.27,.53],[-.20,.32,.60],[.04,.34,.63],[.20,.42,.77],[.38,.475,.86],[.58,.47,.86],[.75,.39,.74],[.86,.26,.55],[.91,.12,.36]];
const bow=(k,e)=>Math.sign(k)*Math.abs(k)**e;
const shoe=(z,a,e=0)=>{let i=0;while(i<SHOE.length-2&&z>SHOE[i+1][0])i++;const p=SHOE[i],q=SHOE[i+1],t=(z-p[0])/(q[0]-p[0]),w=p[1]+(q[1]-p[1])*t+e,h=p[2]+(q[2]-p[2])*t+e,r=a*Math.PI/180;return[w*bow(Math.cos(r),.85),.24+(h-.24)*bow(Math.sin(r),.85),z]};
const boot=loft(SHOE.map(([z,w])=>[[w*.95,.06,z],...[0,30,54,77,103,126,150,180].map(a=>shoe(z,a)),[-w*.95,.06,z]]));
const rim=(y,e)=>[...SHOE.map(([z,w],i)=>[w+e,y,z+(i?i==9?e:0:-e)]),...SHOE.map(([z,w],i)=>[-w-e,y,z+(i?i==9?e:0:-e)]).reverse()],sole=loft([rim(0,.065),rim(.12,.08)]);
const glint=(()=>{const v=[shoe(.63,122,.035)],I=[],n=10;for(let i=0;i<n;i++){const t=i*2*Math.PI/n;v.push(shoe(.63+.085*Math.cos(t),122+13*Math.sin(t),.015));I.push(0,(i+1)%n+1,i+1)}const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(v.flat(),3));g.setIndex(I);g.computeVertexNormals();return g})();
export const shod=b=>{for(const f of b.feet){f.clear();for(const g of[sole,boot])f.add(part(g,lit({color:'#26262a',a:.45}),{facet:true}));f.add(part(glint,lit({color:'#e8ecf4',a:.9}),{facet:true}))}return b};
