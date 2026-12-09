// Check actual KiCad-exported connectivity, not the drawing generator's wires.
import fs from 'node:fs';
import assert from 'node:assert/strict';
const file=p=>new URL('../'+p,import.meta.url);
const xml=fs.readFileSync(file('assets/engineering/micrope-netlist.xml'),'utf8');
const nets=new Map();
for(const m of xml.matchAll(/<net code="\d+" name="([^"]+)"[^>]*>([\s\S]*?)<\/net>/g)){
 const nodes=[...m[2].matchAll(/<node ref="([^"]+)" pin="([^"]+)"/g)].map(n=>n[1]+':'+n[2]);
 for(const n of nodes)nets.set(n,{name:m[1],nodes});
}
let checks=0;
function same(...pins){const n=nets.get(pins[0]);assert(n,'Missing pin '+pins[0]);for(const p of pins)assert(n.nodes.includes(p),`${pins.join(' / ')} must share a net`);checks++;}
function separate(a,b){assert.notEqual(nets.get(a)?.name,nets.get(b)?.name,`${a} and ${b} must not be shorted`);checks++;}
const pcf=fs.readFileSync(file('fpga/pwm_sweeper2/pins.pcf'),'utf8');
function pad(signal){const m=pcf.match(new RegExp('^set_io[^\\r\\n]*\\s'+signal+'\\s+(\\d+)\\s*$','m'));assert(m,signal+' missing from PCF');return 'A1:'+m[1];}
same('U1:3','U3:1');same('U2:3','U3:2');
for(const [signal,adc]of [['adc_clk','11'],['adc_cs','8'],['adc_mosi','9'],['adc_miso','10']])same(pad(signal),'U3:'+adc);
for(const [signal,mcu]of [['mcu_clk','PB3'],['mcu_cs','PA11'],['mcu_mosi','PB5'],['mcu_miso','PB4']])same(pad(signal),'A2:'+mcu);
same('A2:PA9','A3:16');same('A2:PA10','A3:17');
same(pad('pwm'),'R1:1');same('R1:2','Q1:1','R2:1');
same('Q1:3','R2:2','U1:2','U2:2','U3:12','U3:7','A1:GND','A2:GND','A3:GND');
same('D1:1','L1:1');same('D1:2','L1:2','Q1:2');
assert.equal(nets.get('D1:1').name,'VCOIL','Flyback cathode must be on positive coil rail');checks++;
same('U1:1','U2:1','U3:14','U3:13','A1:3V3');
separate('R1:1','R1:2');separate('Q1:1','Q1:2');separate('Q1:2','Q1:3');
separate('A2:USB','A3:USB-C');separate('A2:USB','A1:3V3');
const expected={R1:'1k',R2:'47k',Q1:'IRLZ44N'};
for(const [ref,value]of Object.entries(expected)){const m=xml.match(new RegExp('<comp ref="'+ref+'">[\\s\\S]*?<value>([^<]+)</value>'));assert.equal(m?.[1],value);checks++;}
console.log(`PASS: ${checks} schematic connectivity/value checks; FPGA pin assignments agree with current pins.pcf.`);
