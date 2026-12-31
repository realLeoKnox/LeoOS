// Run with Node + Playwright and local Chrome. Intercept all network requests.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const html=fs.readFileSync(__dirname+'/../main/control.html','utf8');
(async()=>{
 const browser=await chromium.launch({channel:'chrome'});
 try{
  for(const result of ['allowed','denied','timeout']){
   const p=await browser.newPage({viewport:{width:320,height:780}});
   p.setDefaultTimeout(4000);
   const external=[];
   await p.addInitScript(mode=>{
    Object.defineProperty(navigator,'geolocation',{value:{getCurrentPosition(ok,no){
     if(mode==='allowed')ok({coords:{latitude:31.234,longitude:121.472}});
     else no({code:mode==='timeout'?3:1});
    }}});
   },result);
   await p.route('**/*',async route=>{
    const req=route.request(),u=new URL(req.url());
    if(u.hostname==='localhost'){
     if(u.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
     return route.fulfill({json:{app:'desktop',focus:0,screen:true,sd:{mounted:false}}})
    }
    external.push([u,req.headers()['x-control-pin']]);
    if(u.hostname==='ipapi.co')return route.fulfill({json:{city:'test',latitude:31.23,longitude:121.47}});
    return route.fulfill({json:{current:{temperature_2m:10,relative_humidity_2m:60,weather_code:1,time:'2026-12-27T14:00'}}})
   });
   await p.goto('http://localhost/');
   await p.fill('#pin','00000000');await p.click('#login button');await p.click('#gps');
   if(result==='allowed'){
    await p.waitForFunction(()=>document.querySelector('#weatherNow').textContent.includes('手机位置'));
    assert.equal(external.length,1);
    assert.equal(external[0][0].searchParams.get('latitude'),'31.23');
    assert.equal(external[0][0].searchParams.get('longitude'),'121.47');
   }else{
    await p.waitForFunction(()=>document.querySelector('#wxMsg').textContent.includes('未能定位'));
    assert.equal(external.length,0);
    await p.click('#ipLocate');
    await p.waitForFunction(()=>document.querySelector('#weatherNow').textContent.includes('IP 估算'));
    assert.equal(external[0][0].hostname,'ipapi.co')
   }
   assert(external.every(([u,pin])=>!pin && !u.href.includes('00000000')));
   console.log('simulated GPS',result,'PASS');
   await p.close()
  }
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
