import {readFileSync} from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
// Fail if either sketch embeds an older dashboard than the common source.
execFileSync(process.execPath,[fileURLToPath(new URL('build_dashboard.mjs',import.meta.url)),'--check']);
const html=readFileSync(new URL('dashboard.html',import.meta.url),'utf8');
const conversion=readFileSync(new URL('../../fpga/pwm_sweeper2/pipelined_conversion.sv',import.meta.url),'utf8');
const fitScript=readFileSync(new URL('../../fpga/pwm_sweeper2/field_to_position_parameters.py',import.meta.url),'utf8');
assert.match(conversion, /NUMERATOR = 19'd511630/);
assert.match(conversion, /V_OFFSET = 9'd433/);
assert.match(fitScript, /desired_resolution_mm = 0\.1/);
assert.match(fitScript, /scalar = b_opt\/\(2\*\*13\)\/desired_resolution_mm/);
const firmware=readFileSync(new URL('../mcu/src/main.c',import.meta.url),'utf8');
const webServer=readFileSync(new URL('esp8266/MaglevWeb/web_server.cpp',import.meta.url),'utf8');
const esp32Server=readFileSync(new URL('esp32/MaglevWebESP32/web_server.cpp',import.meta.url),'utf8');
const [,targetMin,targetMax]=html.match(/id="target"[^>]+min="(\d+)" max="(\d+)"/);
assert.equal(targetMin, '30'); assert.equal(targetMax, '70');
assert.match(html, /id="target"[^>]*type="range"/);
const countMin = 167, countMax = 1166;
for (const [name, value] of [['MIN', countMin], ['MAX', countMax]]) {
  const firmwareValue=Number(firmware.match(new RegExp('#define TARGET_'+name+'\\s+(\\d+)u'))?.[1]);
  for (const source of [webServer, esp32Server]) {
    const espValue=Number(source.match(new RegExp(name.toLowerCase()+'Target\\s*=\\s*(\\d+)'))?.[1]);
    assert.equal(espValue,value);
  }
  assert.equal(firmwareValue,value);
}
// Preserve the proven framing, reply validation, HTTP guard, range and timeout
// behavior across the two ports; only the protocol serial object may differ.
const protocolBody=source=>source.slice(source.indexOf('void exchange('),source.includes('bool parseGain(')?source.indexOf('bool parseGain('):source.indexOf('}  // namespace')).replace(/\r\n/g,'\n').trim();
assert.equal(protocolBody(esp32Server).replace(/\bstm32\./g,'Serial.'),protocolBody(webServer));
assert.equal(readFileSync(new URL('esp32/MaglevWebESP32/json_reply.h',import.meta.url),'utf8').replace(/\r\n/g,'\n'),
  readFileSync(new URL('esp8266/MaglevWeb/json_reply.h',import.meta.url),'utf8').replace(/\r\n/g,'\n'));
assert.match(esp32Server,/#include <WiFi.h>/);
assert.match(esp32Server,/#include <WebServer.h>/);
assert.match(esp32Server,/HardwareSerial stm32\(1\)/);
assert.match(esp32Server,/stm32RxPin = 16/);
assert.match(esp32Server,/stm32TxPin = 17/);
assert.match(esp32Server,/stm32\.begin\(baud, SERIAL_8N1, stm32RxPin, stm32TxPin\)/);
assert.match(esp32Server,/Serial\.begin\(115200\)/);
assert.match(esp32Server,/server\.collectHeaders\(headerKeys, 1\)/);
for (const source of [webServer,esp32Server]) {
  assert.match(source,/replyTimeoutMs = 360;/);
  for (const [route,method] of [['/','GET'],['/api/health','GET'],['/api/status','GET'],['/api/target','POST']]) {
    assert(source.includes(`server.on("${route}", HTTP_${method}`),`${route} must retain ${method}`);
  }
}
assert.match(webServer,/baud = 125000;/); // Legacy reference port.
assert.match(esp32Server,/baud = 500000;/);
assert.doesNotMatch(html,/pid_defaults/,'Use FPGA gain readback rather than compiled MCU defaults');
assert.doesNotMatch(firmware,/pid_defaults|#define FPGA_K[PID]\b/,'MCU must not advertise compiled defaults as active gains');
assert.match(esp32Server,/server\.on\("\/api\/pid", HTTP_POST, setPid\)/);
assert.equal((html.match(/<\/html>/g)||[]).length,1);
assert(!/<script[^>]+src=|<link[^>]+href=https?:/.test(html),'Dashboard must work without internet');
const script=html.match(/<script>([\s\S]*)<\/script>/)[1];
let queued=[],fetches=[],response,aborted=false,clockMs=0;
const elements=new Map();
const ctx=new Proxy({}, {get:(t,k)=>t[k]||(()=>{}),set:(t,k,v)=>(t[k]=v,true)});
function element(id){if(!elements.has(id))elements.set(id,{textContent:'',value:id==='metric'?'percent':'',disabled:true,clientWidth:900,clientHeight:300,getContext:()=>ctx,events:{},addEventListener(k,f){this.events[k]=f;},click(){}});return elements.get(id);}
for (const match of html.matchAll(/<(?:input|select)\b[^>]*id="([^"]+)"[^>]*>/g)) {
  for (const key of ['value','min','max']) {
    const value=match[0].match(new RegExp(key+'="([^"]+)"'))?.[1];
    if(value!==undefined) element(match[1])[key]=value;
  }
}
element('wave-shape').value='triangle';
const documentEvents={};
const data={schema:'maglev-gap-v1',result:'ok',ms:1000,sample_ms:975,seq:1,valid:true,age_ms:25,
  duty_count:128,period_counts:256,position_valid:true,position_count:282,active_target:286,
  target_goal:286,manual:false,min_target:countMin,max_target:countMax,
  spi_failures:0,uart_errors:0,invalid_words:0};
response={...data};
let exported;
const sandbox={performance:{now:()=>clockMs},document:{hidden:false,getElementById:element,createElement:()=>element('download'),addEventListener(k,f){documentEvents[k]=f;}},window:{devicePixelRatio:1,addEventListener(){}},location:{search:''},URLSearchParams,AbortController:class{signal={};abort(){aborted=true;}},URL:{createObjectURL:blob=>(exported=blob,'blob:test'),revokeObjectURL(){}},Blob,Date,JSON,Math,Number,String,Error,
 setTimeout(fn,ms){queued.push({fn,ms});return fn;},clearTimeout(fn){queued=queued.filter(x=>x.fn!==fn);},setInterval(){},
 async fetch(url,options){fetches.push({url,options});if(response instanceof Error)throw response;return {ok:true,json:async()=>response};}};
vm.createContext(sandbox);vm.runInContext(script,sandbox);
const flush=()=>new Promise(resolve=>setImmediate(resolve));await flush();
assert.equal(element('duty').textContent,'50.0%');
assert.equal(element('position').textContent,'34.6 mm');
assert.equal(element('active-target').textContent,'34.8 mm');
assert.equal(vm.runInContext('history.length',sandbox),1);assert(!aborted);
async function tick(){const i=queued.findIndex(x=>x.fn.name==='poll');assert(i>=0,'Poll must reschedule after completion');const [task]=queued.splice(i,1);await task.fn();await flush();}
await tick();assert.equal(vm.runInContext('history.length',sandbox),1,'Repeated sample must not duplicate graph points');
response={...data,ms:1100,sample_ms:1075,seq:2,duty_count:255};await tick();
assert.equal(element('duty').textContent,'99.6%');
element('target').value='70.1';
element('target-form').events.submit({preventDefault(){}});
assert.match(element('command-message').textContent,/30 to 70 mm/);
element('target').value='70';
element('target-form').events.submit({preventDefault(){}});
assert(element('apply').disabled);
response={...response,ms:1150,seq:3,sample_ms:1125,manual:true,target_goal:1166,result:'queued'};
await tick();
assert.equal(fetches.at(-1).url,'/api/target');
assert.equal(fetches.at(-1).options.method,'POST');
assert.equal(fetches.at(-1).options.headers['X-Maglev-Command'],'1');
assert.equal(fetches.at(-1).options.body.toString(),'target=1166');
assert.equal(element('mode').textContent,'Ramping');
assert.match(element('command-message').textContent,/Requested 70.0 mm/);
response={...response,ms:1200,valid:false,invalid_words:1};await tick();
assert.equal(element('duty').textContent,'--');
assert.match(element('diagnostics').textContent,/Invalid SPI words: 1/);
assert.equal(vm.runInContext('history.length',sandbox),3,'Invalid data must not enter the graph');
// Bench example: an accepted goal of 286 ramps to a plotted hold at 286.
response={...data,ms:1300,sample_ms:1275,seq:4,manual:true};await tick();
element('target').value='34.8';
element('target-form').events.submit({preventDefault(){}});
response={...response,ms:1400,sample_ms:1375,seq:5,active_target:285,target_goal:287,result:'queued'};await tick();
assert.equal(fetches.at(-1).options.body.toString(),'target=287');
assert.match(element('command-message').textContent,/Requested 34.8 mm/);
assert.equal(element('mode').textContent,'Ramping');
response={...response,ms:1500,sample_ms:1475,seq:6,active_target:287,result:'ok'};await tick();
assert.equal(element('mode').textContent,'Holding target');
assert.equal(vm.runInContext('history.at(-1).active_target',sandbox),287);
response={...data,schema:undefined};await tick();
assert.match(element('link-message').textContent,/matching Final Test 1 STM32/);
response=new Error('link down');await tick();assert.equal(element('connection').textContent,'Disconnected');
response={...data,ms:10,sample_ms:10,seq:1,duty_count:0};await tick();
assert.equal(vm.runInContext('history.length',sandbox),1,'Reboot resets graph');
assert.equal(element('duty').textContent,'0.0%');
response={...data,ms:9000,sample_ms:10,seq:1,age_ms:8990};await tick();
assert.equal(element('connection').textContent,'Waiting for FPGA data');
element('export').events.click();
assert.equal(await exported.text(),'sample_ms,seq,position_count,active_target,target_goal,duty_count,duty_percent,position_mm,active_target_mm,target_goal_mm\n10,1,282,286,286,0,0.0000,34.613,34.773,34.773');
assert(fetches.length>5);assert(queued.some(x=>x.fn.name==='poll' && x.ms===1000/30));
assert.equal(fetches.filter(({options})=>options.method==='POST').length,2);
// Gain editing is unavailable with old firmware, and comes from FPGA readback.
assert(element('apply-pid').disabled);
response={...data,ms:10000,sample_ms:9975,seq:30,pid_supported:true,pid_confirmed:true,pid:{kp:1800,ki:1000,kd:15000}};
await tick();
assert(!element('apply-pid').disabled);
assert.equal(element('kp').value,'1800');
assert.match(element('pid-live').textContent,/Kp 1800.*Ki 1000.*Kd 15000/);
element('kp').value='32768';
element('pid-form').events.submit({preventDefault(){}});
assert.match(element('pid-message').textContent,/0 to 32767/);
element('kp').value='0'; element('ki').value='32767'; element('kd').value='15001';
element('pid-form').events.submit({preventDefault(){}});
assert(element('apply').disabled && element('apply-pid').disabled);
response={...response,result:'pid_applied',pid:{kp:0,ki:32767,kd:15001}};
await tick();
assert.equal(fetches.at(-1).url,'/api/pid');
assert.equal(fetches.at(-1).options.body.toString(),'kp=0&ki=32767&kd=15001');
assert.equal(fetches.at(-1).options.headers['X-Maglev-Command'],'1');
assert.match(element('pid-message').textContent,/applied and read back/);
// Do not overwrite edits on each telemetry poll, or claim success on mismatch.
element('kp').value='1234'; await tick(); assert.equal(element('kp').value,'1234');
element('pid-form').events.submit({preventDefault(){}});
await tick(); assert.match(element('pid-message').textContent,/not confirmed/);
response={...response,pid_supported:false}; await tick(); assert(element('apply-pid').disabled);
console.log('PASS dashboard: both ESP ports, live position/PWM, millimeter target POST (1166/287), queued target status, stale samples, reboot, and CSV');

// Exercise the actual waveform dispatcher, including its bounded queue and stops.
response={...data,result:'queued'}; await tick();
const mmCount=mm=>Math.round(mm*Math.sqrt(511630/(8192*0.1))-583);
assert.equal(vm.runInContext('mmToCount(30)',sandbox),countMin);
assert.equal(vm.runInContext('mmToCount(70)',sandbox),countMax);
assert(countMax < Math.floor(511630/433), 'Upper target stays within the deployed converter output range');
for(let mm=30;mm<=70;mm+=0.1) {
  const count=mmCount(mm);
  assert(count>=countMin && count<=countMax);
  assert(Math.abs((count+583)/Math.sqrt(511630/(8192*0.1))-mm)<0.021);
}
function startWave(shape='triangle') {
  element('wave-shape').value=shape;
  element('wave-low').value='33'; element('wave-high').value='36'; element('wave-period').value='8';
  element('wave-form').events.submit({preventDefault(){}});
}
function lastTarget(){return Number(fetches.at(-1).options.body.get('target'));}
clockMs=0;startWave(); assert(!element('stop-wave').disabled);await tick();
assert.equal(lastTarget(),mmCount(33));
clockMs=2000;await tick();assert.equal(lastTarget(),mmCount(34.5));
clockMs=4000;await tick();assert.equal(lastTarget(),mmCount(36));
clockMs=6000;await tick();assert.equal(lastTarget(),mmCount(34.5));
element('stop-wave').events.click();await tick();assert.equal(fetches.at(-1).url,'/api/status');
assert(element('stop-wave').disabled);
clockMs=8000;startWave('square');await tick();assert.equal(lastTarget(),mmCount(33));
clockMs=12000;await tick();assert.equal(lastTarget(),mmCount(36));
sandbox.document.hidden=true;documentEvents.visibilitychange();await tick();
assert.equal(fetches.at(-1).url,'/api/status');assert.match(element('wave-message').textContent,/hidden/);
sandbox.document.hidden=false;
startWave();await tick();response=new Error('offline');await tick();
assert.equal(vm.runInContext('wave',sandbox),null);assert.match(element('wave-message').textContent,/connection lost/);
response={...data,min_target:240,max_target:325};await tick();
assert(element('apply').disabled && element('start-wave').disabled);
assert.match(element('link-message').textContent,/Update the STM32/);
response={...data};await tick();
element('wave-low').value='40';element('wave-high').value='35';
element('wave-form').events.submit({preventDefault(){}});
assert.equal(vm.runInContext('wave',sandbox),null);
assert.match(element('wave-message').textContent,/lower position below/);
console.log('PASS millimeter conversion and limits; triangle/square endpoints, stop/hold, visibility/disconnect stops and firmware range detection');
