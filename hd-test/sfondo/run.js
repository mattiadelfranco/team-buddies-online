import{paint,UW,UH,UB}from'/bg.js';const PX=+new URLSearchParams(location.search).get('px')||4096/48;
const c=document.createElement('canvas');c.width=UW*PX;c.height=(UH+UB)*PX;document.body.append(c);paint(c.getContext('2d'),PX,new URLSearchParams(location.search).get('t')||'green');window.done=1;
