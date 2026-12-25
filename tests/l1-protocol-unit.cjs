// Executes the exact L1 JS source from the app in a minimal, deterministic DOM harness.
// This is not a genuine browser render, radio connection or native app test.
const vm=require('node:vm'),assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const html=fs.readFileSync(path.join(__dirname,'../src/index.html'),'utf8');
const script=html.match(/<script>\s*([\s\S]*?)<\/script>/)[1];new vm.Script(script);
const src=script.slice(script.indexOf('// L1 prototype BLE:'),script.indexOf('// RoomPlan integration:'));
assert.ok(src.includes('function receiveL1'));
const els=new Map(),applied=[],logs=[],filesExported=[];
function $(id){if(!els.has(id))els.set(id,{value:'',checked:false,textContent:'',children:[],replaceChildren(...c){this.children=c}});return els.get(id)}
const store={};let persisted={};const subs=new Map(),serviceList=[];let subscribed=0;
const ctx={subs,serviceList,uuid:x=>x.toLowerCase(),startNotify:async o=>{subscribed++;subs.set(o.service+'/'+o.characteristic,{...o,active:true})},$,store,bytes:a=>a,log:(...v)=>logs.push(v),toast:(...v)=>logs.push(v),document:{createElement:()=>({})},save:()=>{persisted=JSON.parse(JSON.stringify(store));return true},acceptMeasure:(...v)=>applied.push(v),download:(...v)=>filesExported.push(v),profileSave:()=>{},clearTimeout,setTimeout,Date,Uint8Array,DataView,Set,Math,console};
vm.createContext(ctx);vm.runInContext(src+'\nglobalThis.test={l1Decode,receiveL1,renderL1,L1_KEY,L1_SERVICE,L1_RECORD,l1AutoSubscribe};',ctx);
const {l1Decode,receiveL1,renderL1,L1_KEY}=ctx.test;
function make(id,flags=1,slant=5000,angle=3000,unit=55){const a=new Uint8Array(20),v=new DataView(a.buffer);a[0]=0xC1;a[1]=flags;v.setUint32(2,unit,true);v.setUint32(6,id,true);v.setUint32(10,slant,true);v.setInt16(14,flags&1?angle:-32768,true);v.setUint32(16,flags&1?Math.round(slant*Math.cos(angle*Math.PI/18000)):0,true);return a}
function end(count,unit=55){const a=new Uint8Array(10),v=new DataView(a.buffer);a[0]=0xC2;v.setUint32(2,unit,true);v.setUint32(6,count,true);return a}
$('l1Distance').value='horizontal';$('trusted').checked=true;
assert.equal(l1Decode(make(1)).horizontal,4330);assert.equal(l1Decode(make(1)).height,2500);assert.equal(l1Decode(make(1,1,5000,-3000)).height,-2500);
assert.equal(l1Decode(make(1,0)).tilt,null);assert.equal(l1Decode(make(1,0)).horizontal,null);
assert.throws(()=>l1Decode(make(0)));assert.throws(()=>l1Decode(make(1,8)));assert.throws(()=>l1Decode(make(1,1,5000,9100)));assert.throws(()=>l1Decode(make(1,1,61000)));assert.throws(()=>receiveL1(make(1),'BLE','foreign'));
receiveL1(make(1),'BLE',L1_KEY);assert.equal(applied.length,1);assert.equal(applied[0][0],4330);assert.equal(applied[0][2],true);
receiveL1(make(1,3),'BLE',L1_KEY);receiveL1(make(2,3),'BLE',L1_KEY);receiveL1(make(3,5),'BLE',L1_KEY);receiveL1(make(4,0),'BLE',L1_KEY);assert.equal(applied.length,1);assert.equal(persisted.l1Records.length,4);
receiveL1(make(1,1,4000),'BLE',L1_KEY);assert.equal(persisted.l1Records[0].slant,5000);assert.ok(logs.some(x=>x[0]==='L1_CONFLICT'));
receiveL1(end(5),'BLE',L1_KEY);assert.match($('l1SyncState').textContent,/仍缺 1 条/);
receiveL1(make(5,3),'BLE',L1_KEY);receiveL1(end(5),'BLE',L1_KEY);assert.match($('l1SyncState').textContent,/同步完成/);assert.equal(persisted.l1Records.length,5);
renderL1();assert.equal($('l1List').children.length,5);$('l1List').children[0].onclick();assert.equal(applied.at(-1)[2],false);
$('l1Export').onclick();assert.match(filesExported[0][0],/csv$/);assert.match(filesExported[0][1],/received_at_not_measured_at/);
$('trusted').checked=false;receiveL1(make(6),'BLE',L1_KEY);assert.equal(applied.length,2);
receiveL1(make(7),'TEST','');assert.equal(persisted.l1Records.length,6);assert.equal(applied.at(-1)[2],false);
(async()=>{
 await assert.rejects(ctx.test.l1AutoSubscribe(),/未发现/);
 serviceList.push({service:ctx.test.L1_SERVICE,characteristic:ctx.test.L1_RECORD,props:{notify:true}});
 await ctx.test.l1AutoSubscribe();await ctx.test.l1AutoSubscribe();assert.equal(subscribed,1);
 console.log('PASS: L1 quick subscription exact UUID and no duplicate subscription');
})().catch(e=>{console.error(e);process.exitCode=1});
console.log('PASS: exact JS syntax, L1 decoder, angle/horizontal/high difference, trust gate, dedup, conflicts, simulation/history isolation, sync count, persistent state, manual fill, CSV');
