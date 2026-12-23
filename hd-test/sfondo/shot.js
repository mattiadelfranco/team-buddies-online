const{chromium}=require('playwright');const fs=require('fs'),http=require('http');
const[page,q,out]=process.argv.slice(2);
const s=http.createServer((a,r)=>{const u=a.url.split('?')[0];r.setHeader('content-type',u.endsWith('.js')?'text/javascript':u.endsWith('.html')?'text/html':'application/octet-stream');try{r.end(fs.readFileSync('.'+u))}catch{r.statusCode=404;r.end()}}).listen(0,async()=>{
const b=await chromium.launch({args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});const p=await b.newPage();p.on('console',m=>/GL|GPU/.test(m.text())||console.log(m.text()));p.on('pageerror',e=>console.log('ERR',e.message));
await p.goto(`http://localhost:${s.address().port}/${page}?${q}`);await p.waitForFunction('window.done',null,{timeout:110000});
fs.writeFileSync(out,Buffer.from((await p.evaluate(()=>document.querySelector('canvas').toDataURL('image/png'))).split(',')[1],'base64'));await b.close();s.close()});
