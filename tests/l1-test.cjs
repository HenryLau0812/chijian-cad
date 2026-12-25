const {chromium}=require('playwright'),assert=require('node:assert/strict'),path=require('node:path');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROMIUM||'/usr/bin/chromium',headless:true,args:['--no-sandbox']});const page=await browser.newPage();
 await page.addInitScript(()=>{const svc='4c310000-3e7d-4f85-9f58-63cb532a1c01',rec='4c310001-3e7d-4f85-9f58-63cb532a1c01',cmd='4c310002-3e7d-4f85-9f58-63cb532a1c01';
 window.NativeCAD={ble:{initialize:async()=>{},isEnabled:async()=>true,requestLEScan:async(_,cb)=>cb({device:{name:'ChiJian-L1-TEST',deviceId:'test-l1'},rssi:-40}),stopLEScan:async()=>{},connect:async()=>{},disconnect:async()=>{},getServices:async()=>[{uuid:svc,characteristics:[{uuid:rec,properties:{notify:true}},{uuid:cmd,properties:{write:true}}]}],startNotifications:async(d,s,c,cb)=>{window.sendL1=(id,flags,mm,angle)=>{let b=new Uint8Array(20),v=new DataView(b.buffer);b[0]=0xC1;b[1]=flags;v.setUint32(2,123,true);v.setUint32(6,id,true);v.setUint32(10,mm,true);v.setInt16(14,flags&1?angle:-32768,true);v.setUint32(16,flags&1?Math.round(mm*Math.cos(angle*Math.PI/18000)):0,true);cb(v)};window.sendEnd=count=>{let b=new Uint8Array(10),v=new DataView(b.buffer);b[0]=0xC2;v.setUint32(2,123,true);v.setUint32(6,count,true);cb(v)}},stopNotifications:async()=>{},write:async(d,s,c,v)=>{window.l1Command=[d,s,c,v.getUint8(0)]}}}});
 await page.goto('file://'+path.resolve(__dirname,'../src/index.html'));await page.locator('#bleOpen').click();await page.locator('#l1Preset').click();await page.locator('#scan').click();await page.getByRole('button',{name:/ChiJian-L1-TEST/}).click();
 await page.waitForFunction(()=>document.getElementById('bleStatus').textContent==='已连接');await page.locator('#subscribe').click();await page.locator('#trusted').check();await page.locator('#bleClose').click();await page.locator('#autoDraw').check();
 await page.evaluate(()=>sendL1(1,1,5000,3000));await page.waitForFunction(()=>CADTest.floor().entities.length===1);
 assert.equal(await page.locator('#length').inputValue(),'4330');
 await page.evaluate(()=>{sendL1(1,3,5000,3000);sendL1(2,3,5000,-3000);sendL1(3,5,5000,0);sendL1(4,0,5000,0);sendL1(5,1,5000,9999)});
 assert.equal(await page.evaluate(()=>CADTest.floor().entities.length),1);assert.equal(await page.evaluate(()=>CADTest.store().l1Records.length),4);
 await page.locator('#bleOpen').click();await page.locator('#l1Sync').click();assert.equal(await page.evaluate(()=>l1Command[3]),0x53);
 await page.evaluate(()=>sendEnd(5));assert.match(await page.locator('#l1SyncState').innerText(),/仍缺 1 条/);
 await page.evaluate(()=>{sendL1(5,3,5000,3000);sendEnd(5)});assert.match(await page.locator('#l1SyncState').innerText(),/同步完成/);assert.equal(await page.evaluate(()=>CADTest.store().l1Records.length),5);assert.equal(await page.evaluate(()=>CADTest.floor().entities.length),1);
 await page.reload();await page.locator('#bleOpen').click();assert.match(await page.locator('#l1Summary').innerText(),/已保存 5 条/);
 const event=page.waitForEvent('download');await page.locator('#l1Export').click();const dl=await event;assert.match(dl.suggestedFilename(),/L1.*csv/);
 await browser.close();console.log('PASS: L1 tilt validation, horizontal drawing, dedup, simulated/history gate, invalid angle, missing record detection, sync, persistence, CSV export');
})().catch(e=>{console.error(e);process.exit(1)});
