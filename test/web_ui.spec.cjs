// Run with PLAYWRIGHT_MODULE=/path/to/playwright node test/web_ui.spec.cjs
// Uses the exact embedded page and a simulated ESP32 API; no Wi-Fi credentials.
const { chromium } = require(process.env.PLAYWRIGHT_MODULE || 'playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const html = fs.readFileSync(path.join(__dirname, '../include/web_ui.h'), 'utf8').split('R"LEDHTML(')[1].split(')LEDHTML"')[0];
const names = ['Curcubeu','Cometa','Confetti','Teatru','Respiratie','Foc','Lumina constanta','Umplere progresiva','Un LED pe rand'];
let state = {ledCount:75,currentLimit:3000,effect:0,selectedEffect:0,brightness:80,color:'#ffaa22',enabled:true,useColor:false,autoCycle:true,storageReady:true,
 effects:names.map((name,id)=>({id,name,customColor:id!==0&&id!==5})),
 wifi:{phase:'unconfigured',connected:false,ssid:'',savedSsid:'',targetSsid:'',ip:'',apSsid:'ESP32-Lumini-C83E',apIp:'192.168.4.1',hostname:'esp32-lumini.local',error:''}};
const requests=[]; let scanPolls=0;
(async()=>{
 const browser=await chromium.launch({executablePath:'/usr/bin/google-chrome',headless:true,args:['--no-sandbox']});
 try {
 const context=await browser.newContext({viewport:{width:1440,height:1100}});
 const page=await context.newPage(); const errors=[];
 page.on('pageerror',error=>errors.push(error.message));
 await page.route('http://esp32.test/**',async route=>{
  const req=route.request(),url=new URL(req.url()),data=Object.fromEntries(new URLSearchParams(req.postData()||''));
  if(url.pathname==='/') return route.fulfill({contentType:'text/html; charset=utf-8',body:html});
  requests.push({path:url.pathname,method:req.method(),data});
  let body=state,status=200;
  if(url.pathname==='/api/settings'){
   for(const [key,value] of Object.entries(data)) state[key]=['enabled','autoCycle','useColor'].includes(key)?value==='1':['effect','brightness'].includes(key)?Number(value):value;
   state.selectedEffect=state.effect;
  } else if(url.pathname==='/api/wifi/scan'){
   if(req.method()==='POST'){scanPolls=0;status=202;body={scanning:true}}
   else body={scanning:++scanPolls<2,networks:scanPolls<2?[]:[{ssid:'<img src=x onerror="window.attacked=true">',rssi:-40,secure:true},{ssid:'Casa Test',rssi:-55,secure:true}]};
  } else if(url.pathname==='/api/wifi/connect'){
   state.wifi={...state.wifi,phase:'connecting',targetSsid:data.ssid};status=202;
  } else if(url.pathname==='/api/wifi/forget'){
   state.wifi={...state.wifi,phase:'unconfigured',connected:false,savedSsid:'',ssid:'',error:'',ip:''};
  }
  await route.fulfill({status,contentType:'application/json',body:JSON.stringify(body)});
 });
 await page.goto('http://esp32.test/');
 await page.waitForFunction(()=>document.querySelectorAll('.effect').length===9);
 assert.equal(await page.locator('#ledCount').textContent(),'75 LED-uri');
 assert.equal(await page.locator('#connectionLabel').textContent(),'Placă online');
 assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
 await page.screenshot({path:'/tmp/esp32-web-qa/desktop.png',fullPage:true});
 await page.locator('[data-effect="4"]').click();
 await page.waitForFunction(()=>document.querySelector('[data-effect="4"]').getAttribute('aria-pressed')==='true');
 assert.equal(state.effect,4);assert.equal(state.autoCycle,false);
 await page.locator('#hex').fill('#123abc');await page.locator('#applyColor').click();
 await page.waitForFunction(()=>document.querySelector('#lightNotice').textContent.startsWith('Aplicat'));
 assert.equal(state.color,'#123abc');assert.equal(state.useColor,true);
 await page.$eval('#brightness',el=>{el.value='80';el.dispatchEvent(new Event('input',{bubbles:true}))});
 await page.waitForFunction(()=>document.querySelector('#lightNotice').textContent.startsWith('Aplicat'));
 assert.equal(state.brightness,204);
 await page.locator('#enabled').uncheck();
 await page.waitForFunction(()=>document.querySelector('#powerLabel').textContent==='Stinsă');assert.equal(state.enabled,false);
 await page.locator('[data-color="#ffffff"]').click();
 await page.waitForFunction(()=>document.querySelector('#powerLabel').textContent==='Pornită');assert.equal(state.color,'#ffffff');
 await page.locator('[data-effect="0"]').click();
 await page.waitForFunction(()=>document.querySelector('[data-effect="0"]').getAttribute('aria-pressed')==='true');
 await page.locator('[data-color="#ff3b30"]').click();
 await page.waitForFunction(()=>document.querySelector('[data-effect="6"]').getAttribute('aria-pressed')==='true');
 assert.equal(state.effect,6);assert.equal(state.color,'#ff3b30');
 await page.locator('#hex').fill('bad');await page.locator('#applyColor').click();
 assert.match(await page.locator('#lightNotice').textContent(),/Introdu o culoare/);
 await page.locator('#scan').click();
 await page.waitForFunction(()=>document.querySelector('#networks').options.length===3);
 assert.equal(await page.evaluate(()=>window.attacked),undefined);
 assert.equal(await page.locator('#networks img').count(),0);
 await page.locator('#networks').selectOption({label:'Casa Test · -55 dBm · protejată'});
 assert.equal(await page.locator('#ssid').inputValue(),'Casa Test');
 await page.locator('#password').fill('short');await page.locator('#connect').click();
 assert.match(await page.locator('#networkNotice').textContent(),/8–63/);
 assert.equal(requests.filter(r=>r.path==='/api/wifi/connect').length,0);
 await page.locator('#password').fill('test-password-only');await page.locator('#connect').click();
 await page.waitForFunction(()=>document.querySelector('#wifiStatus').textContent==='Conectare în curs…');
 assert.equal(await page.locator('#password').inputValue(),'');
 state.wifi={...state.wifi,phase:'failed',error:'Parola de test este gresita.'};
 await page.waitForFunction(()=>document.querySelector('#wifiStatus').textContent==='Conectare nereușită');
 assert.equal(await page.locator('#wifiError').isVisible(),true);
 state.wifi={...state.wifi,phase:'connected',connected:true,ssid:'Casa Test',savedSsid:'Casa Test',ip:'192.168.1.88',error:''};
 await page.waitForFunction(()=>document.querySelector('#wifiStatus').textContent==='Conectat la Wi-Fi');
 assert.equal(await page.locator('#networkLink').getAttribute('href'),'http://192.168.1.88/');
 page.once('dialog',dialog=>dialog.accept());await page.locator('#forget').click();
 await page.waitForFunction(()=>document.querySelector('#forget').hidden);
 assert.equal(state.wifi.savedSsid,'');
 await page.setViewportSize({width:390,height:844});
 await page.screenshot({path:'/tmp/esp32-web-qa/mobile.png',fullPage:true});
 assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
 assert.deepEqual(errors,[]);
 console.log('PASS: desktop/mobile layout; 9 effects; color and brightness; power; scan; SSID escaping; password validation; Wi-Fi success/failure; forget.');
 } finally {await browser.close()}
})().catch(error=>{console.error(error);process.exitCode=1});
