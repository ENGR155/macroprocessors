import {readFileSync} from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
const html=readFileSync(new URL('dashboard.html',import.meta.url),'utf8');
const controller=readFileSync(new URL('../fpga/pwm_sweeper/pipelined_pid_controller.sv',import.meta.url),'utf8');
const fpgaTop=readFileSync(new URL('../fpga/pwm_sweeper/top.sv',import.meta.url),'utf8');
const firmware=readFileSync(new URL('../mcu/src/main.c',import.meta.url),'utf8');
const webServer=readFileSync(new URL('esp8266/MaglevWeb/web_server.cpp',import.meta.url),'utf8');
const [,targetMin,targetMax]=html.match(/id="target"[^>]+min="(\d+)" max="(\d+)"/);
for (const [name, value] of [['MIN', targetMin], ['MAX', targetMax]]) {
  const rtlValue=fpgaTop.match(new RegExp("SWEEP_"+name+"\\s*=\\s*16'd(\\d+)"))?.[1];
  const firmwareValue=firmware.match(new RegExp('#define TARGET_'+name+'\\s+(\\d+)u'))?.[1];
  const espValue=webServer.match(new RegExp(name.toLowerCase()+'Target\\s*=\\s*(\\d+)'))?.[1];
  assert(value===rtlValue && value===firmwareValue && value===espValue,
    name+' target must match FPGA, STM32, ESP8266 and dashboard');
}
for (const gain of ['KP','KI','KD']) {
  const rtlValue=controller.match(new RegExp('\\b'+gain+'\\s*=\\s*(-?\\d+)'))?.[1];
  const firmwareValue=firmware.match(new RegExp('#define FPGA_'+gain+'\\s+(-?\\d+)'))?.[1];
  assert(rtlValue && rtlValue===firmwareValue, gain+' display constant must match the FPGA source');
}
assert.equal((html.match(/<\/html>/g)||[]).length,1);
assert(!/<script[^>]+src=|<link[^>]+href=https?:/.test(html),'Dashboard must work without internet');
const script=html.match(/<script>([\s\S]*)<\/script>/)[1];
let queued=[],fetches=[],response,aborted=false;
const elements=new Map();
const ctx=new Proxy({}, {get:(t,k)=>t[k]||(()=>{}),set:(t,k,v)=>(t[k]=v,true)});
function element(id){if(!elements.has(id))elements.set(id,{textContent:'',value:id==='metric'?'percent':'',disabled:true,clientWidth:900,clientHeight:300,getContext:()=>ctx,events:{},addEventListener(k,f){this.events[k]=f;},click(){}});return elements.get(id);}
Object.assign(element('target'), {min:targetMin,max:targetMax});
const data={schema:'maglev-gap-v1',result:'ok',ms:1000,sample_ms:975,seq:1,valid:true,age_ms:25,
  duty_count:128,period_counts:256,position_valid:true,position_count:282,active_target:286,
  target_goal:286,manual:false,pid_defaults:{kp:2000,ki:100,kd:14000},
  spi_failures:0,uart_errors:0,invalid_words:0};
response={...data};
let exported;
const sandbox={document:{getElementById:element,createElement:()=>element('download')},window:{devicePixelRatio:1,addEventListener(){}},location:{search:''},URLSearchParams,AbortController:class{signal={};abort(){aborted=true;}},URL:{createObjectURL:blob=>(exported=blob,'blob:test'),revokeObjectURL(){}},Blob,Date,JSON,Math,Number,String,Error,
 setTimeout(fn,ms){queued.push({fn,ms});return fn;},clearTimeout(fn){queued=queued.filter(x=>x.fn!==fn);},setInterval(){},
 async fetch(url,options){fetches.push({url,options});if(response instanceof Error)throw response;return {ok:true,json:async()=>response};}};
vm.createContext(sandbox);vm.runInContext(script,sandbox);
const flush=()=>new Promise(resolve=>setImmediate(resolve));await flush();
assert.equal(element('duty').textContent,'50.0%');
assert.equal(element('position').textContent,'282 counts');
assert.equal(element('active-target').textContent,'286 counts');
assert.equal(element('livekp').textContent,'2000');
assert.equal(element('liveki').textContent,'100');
assert.equal(element('livekd').textContent,'14000');
assert.equal(vm.runInContext('history.length',sandbox),1);assert(!aborted);
async function tick(){const i=queued.findIndex(x=>x.ms===100);assert(i>=0,'Poll must reschedule after completion');const [task]=queued.splice(i,1);await task.fn();await flush();}
await tick();assert.equal(vm.runInContext('history.length',sandbox),1,'Repeated sample must not duplicate graph points');
response={...data,ms:1100,sample_ms:1075,seq:2,duty_count:255};await tick();
assert.equal(element('duty').textContent,'99.6%');
element('target').value='326';
element('target-form').events.submit({preventDefault(){}});
assert.match(element('command-message').textContent,/240 to 325/);
element('target').value='325';
element('target-form').events.submit({preventDefault(){}});
assert(element('apply').disabled);
response={...response,ms:1150,seq:3,sample_ms:1125,manual:true,target_goal:325,result:'accepted'};
await tick();
assert.equal(fetches.at(-1).url,'/api/target');
assert.equal(fetches.at(-1).options.method,'POST');
assert.equal(fetches.at(-1).options.headers['X-Maglev-Command'],'1');
assert.equal(fetches.at(-1).options.body.toString(),'target=325');
assert.equal(element('mode').textContent,'Ramping');
assert.match(element('command-message').textContent,/FPGA accepted 325/);
response={...response,ms:1200,valid:false,invalid_words:1};await tick();
assert.equal(element('duty').textContent,'--');
assert.match(element('diagnostics').textContent,/Invalid SPI words: 1/);
assert.equal(vm.runInContext('history.length',sandbox),3,'Invalid data must not enter the graph');
response={...data,schema:undefined};await tick();
assert.match(element('link-message').textContent,/matching Final Test 1 STM32/);
response=new Error('link down');await tick();assert.equal(element('connection').textContent,'Disconnected');
response={...data,ms:10,sample_ms:10,seq:1,duty_count:0};await tick();
assert.equal(vm.runInContext('history.length',sandbox),1,'Reboot resets graph');
assert.equal(element('duty').textContent,'0.0%');
response={...data,ms:9000,sample_ms:10,seq:1,age_ms:8990};await tick();
assert.equal(element('connection').textContent,'Waiting for FPGA data');
element('export').events.click();
assert.equal(await exported.text(),'sample_ms,seq,position_count,active_target,target_goal,duty_count,duty_percent\n10,1,282,286,286,0,0.0000');
assert(fetches.length>5);assert(queued.some(x=>x.ms===100));
assert.equal(fetches.filter(({options})=>options.method==='POST').length,1);
console.log('PASS dashboard: live position, target POST, FPGA acknowledgment, stale samples, reboot, and CSV');
