import {readFileSync} from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
const html=readFileSync(new URL('dashboard.html',import.meta.url),'utf8');
const controller=readFileSync(new URL('../fpga/pwm_sweeper/pipelined_pid_controller.sv',import.meta.url),'utf8');
const firmware=readFileSync(new URL('../mcu/src/main.c',import.meta.url),'utf8');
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
const data={schema:'pwm-duty-v1',result:'ok',ms:1000,sample_ms:975,seq:1,valid:true,age_ms:25,duty_count:128,period_counts:256,pid_defaults:{kp:1200,ki:30,kd:11042},spi_failures:0,uart_errors:0,invalid_words:0};
response={...data};
let exported;
const sandbox={document:{getElementById:element,createElement:()=>element('download')},window:{devicePixelRatio:1,addEventListener(){}},location:{search:''},URLSearchParams,AbortController:class{signal={};abort(){aborted=true;}},URL:{createObjectURL:blob=>(exported=blob,'blob:test'),revokeObjectURL(){}},Blob,Date,JSON,Math,Number,String,Error,
 setTimeout(fn,ms){queued.push({fn,ms});return fn;},clearTimeout(fn){queued=queued.filter(x=>x.fn!==fn);},setInterval(){},
 async fetch(url,options){fetches.push({url,options});if(response instanceof Error)throw response;return {ok:true,json:async()=>response};}};
vm.createContext(sandbox);vm.runInContext(script,sandbox);
const flush=()=>new Promise(resolve=>setImmediate(resolve));await flush();
assert.equal(element('duty').textContent,'50.0%');
assert.equal(element('raw').textContent,'128 / 256');
assert.equal(element('livekp').textContent,'1200');
assert.equal(element('liveki').textContent,'30');
assert.equal(element('livekd').textContent,'11042');
assert.equal(vm.runInContext('history.length',sandbox),1);assert(!aborted);
async function tick(){const i=queued.findIndex(x=>x.ms===100);assert(i>=0,'Poll must reschedule after completion');const [task]=queued.splice(i,1);await task.fn();await flush();}
await tick();assert.equal(vm.runInContext('history.length',sandbox),1,'Repeated sample must not duplicate graph points');
response={...data,ms:1100,sample_ms:1075,seq:2,duty_count:255};await tick();
assert.equal(element('duty').textContent,'99.6%');
response={...response,ms:1200,valid:false,invalid_words:1};await tick();
assert.equal(element('duty').textContent,'--');
assert.match(element('diagnostics').textContent,/Invalid SPI words: 1/);
assert.equal(vm.runInContext('history.length',sandbox),2,'Invalid data must not enter the graph');
response={...data,schema:undefined};await tick();
assert.match(element('link-message').textContent,/matching STM32/);
response=new Error('link down');await tick();assert.equal(element('connection').textContent,'Disconnected');
response={...data,ms:10,sample_ms:10,seq:1,duty_count:0};await tick();
assert.equal(vm.runInContext('history.length',sandbox),1,'Reboot resets graph');
assert.equal(element('duty').textContent,'0.0%');
response={...data,ms:9000,sample_ms:10,seq:1,age_ms:8990};await tick();
assert.equal(element('connection').textContent,'Waiting for FPGA data');
element('metric').value='raw';element('metric').events.change();element('export').events.click();
assert.equal(await exported.text(),'sample_ms,seq,duty_count,period_counts,duty_percent\n10,1,0,256,0.0000');
assert(fetches.length>5);assert(queued.some(x=>x.ms===100));
assert(fetches.every(({url,options})=>url==='/api/status'&&!options.method));
console.log('PASS dashboard: FPGA source defaults, duty scale, invalid and stale samples, old firmware, reboot, and CSV');
