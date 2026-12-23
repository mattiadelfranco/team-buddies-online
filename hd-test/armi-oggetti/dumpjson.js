const {chromium}=require('playwright');const fs=require('fs'),http=require('http'),path=require('path');
const c=JSON.parse(fs.readFileSync('cam.json'));c.yaw=Math.atan2(c.dir[0],-c.dir[2]);
const src=process.argv[2]||'scene.js',out=process.argv[3]||'out.png';
const s=http.createServer((q,r)=>{const u=q.url.split('?')[0];if(u=='/'){r.setHeader('content-type','text/html');return r.end(`<body style="margin:0"><script type=importmap>{"imports":{"three":"/node_modules/three/build/three.module.js"}}</script><script>const CAM=${JSON.stringify(c)},PADROT=${process.env.PADROT||0}</script><script>window.MODE=${process.env.MODE||2};window.PH=${process.env.PH||1900}</script><script src=/mapcfg.js></script><script src=/sizes.js></script><script type=module src=/${src}></script>`)}
r.setHeader('content-type',u.endsWith('.js')?'text/javascript':'application/octet-stream');try{r.end(fs.readFileSync('.'+u))}catch{r.statusCode=404;r.end()}}).listen(0,async()=>{
const b=await chromium.launch({args:['--use-gl=swiftshader','--enable-unsafe-swiftshader']});const p=await b.newPage();p.on('console',m=>console.log(m.text()));p.on('pageerror',e=>console.log('ERR',e.message));await p.goto('http://localhost:'+s.address().port);
await p.waitForFunction('window.done',null,{timeout:90000});fs.writeFileSync(out,require('zlib').gzipSync(await p.evaluate('window.OUT')));await b.close();s.close()});
