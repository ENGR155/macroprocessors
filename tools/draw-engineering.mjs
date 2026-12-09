// Reproducible engineering drawings. Native KiCad schematics use cached symbols
// so they can be edited without installing a project-specific symbol library.
import fs from 'node:fs';
import path from 'node:path';
import {createHash} from 'node:crypto';
import {fileURLToPath} from 'node:url';
import {execFileSync} from 'node:child_process';
const root=fileURLToPath(new URL('../',import.meta.url));
const out=path.join(root,'assets','engineering');
const cad=path.join(out,'kicad');
fs.mkdirSync(cad,{recursive:true});
const localBuild=path.join(root,'build','engineering');
fs.mkdirSync(localBuild,{recursive:true});
let idCounter=0;
const uuid=()=>{const h=createHash('sha256').update('MicroPEs-engineering-'+idCounter++).digest('hex');return `${h.slice(0,8)}-${h.slice(8,12)}-4${h.slice(13,16)}-a${h.slice(17,20)}-${h.slice(20,32)}`;}, q=s=>JSON.stringify(String(s));
const esc=s=>String(s).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;');

class Drawing {
  constructor(name,w,h,title,subtitle){Object.assign(this,{name,w,h,a:[]});this.a.push(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${w} ${h}" width="${w}" height="${h}" role="img"><title>${esc(title)}</title><defs><marker id="arr" markerWidth="10" markerHeight="8" refX="9" refY="4" orient="auto-start-reverse" markerUnits="userSpaceOnUse"><path d="M0 0 L10 4 L0 8 Z" fill="context-stroke"/></marker></defs><rect width="100%" height="100%" fill="white"/>`);this.text(40,42,title,30,true);this.text(40,78,subtitle,20);}
  text(x,y,s,size=22,bold=false,anchor='start',color='#111'){this.a.push(`<text x="${x}" y="${y}" font-family="Arial, Helvetica, sans-serif" font-size="${size}" font-weight="${bold?700:400}" text-anchor="${anchor}" fill="${color}">${esc(s)}</text>`);}
  rect(x,y,w,h,color='#111',dash=false){this.a.push(`<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="white" stroke="${color}" stroke-width="2" ${dash?'stroke-dasharray="8 5"':''}/>`);}
  box(x,y,w,h,lines){this.rect(x,y,w,h);lines.forEach((s,i)=>this.text(x+w/2,y+h/2+(i-(lines.length-1)/2)*30+7,s,Math.min(i?20:24,(w-24)/(s.length*0.57)),i===0,'middle'));}
  line(pts,{color='#303841',arrow=true,both=false,dash=false,width=2}={}){this.a.push(`<polyline points="${pts.map(p=>p.join(',')).join(' ')}" fill="none" stroke="${color}" stroke-width="${width}" ${arrow?'marker-end="url(#arr)"':''} ${both?'marker-start="url(#arr)"':''} ${dash?'stroke-dasharray="9 6"':''}/>`);}
  dot(x,y,color='#303841'){this.a.push(`<circle cx="${x}" cy="${y}" r="4" fill="${color}"/>`);}
  save(){this.line([[40,this.h-60],[this.w-40,this.h-60]],{arrow:false});this.text(40,this.h-26,'MicroPEs | Stephen Kanti Mahanty and Ben Lertwachara | ENGR 155',17);this.text(this.w-40,this.h-26,'Current source: fpga/pwm_sweeper2 + final_test1',17,false,'end');this.a.push('</svg>');fs.writeFileSync(path.join(out,this.name+'.svg'),this.a.join('\n'));}
}

{
 const d=new Drawing('system-block',1740,1000,'MicroPEs — system block diagram','Signal directions and ownership; pin-level wiring is shown on schematic sheets 1–3.');
 d.box(45,210,210,150,['Hall sensors','DRV5056 × 2','Analog outputs']);
 d.box(360,210,220,150,['MCP3204','12-bit ADC','CH0 / CH1']);
 d.box(735,185,280,200,['UPduino v3.1','iCE40UP5K','Acquisition / position','PID / PWM']);
 d.box(1150,210,220,150,['Power stage','IRLZ44N + diode','Low-side switch']);
 d.box(1470,210,225,150,['Electromagnet','Suspended magnet','Physical plant']);
 d.line([[255,285],[360,285]]);d.text(307,251,'2 analog',19,false,'middle');d.text(307,275,'channels',19,false,'middle');
 d.line([[735,250],[580,250]]);d.text(657,235,'SCK / CS_n / MOSI',16,false,'middle');d.text(657,277,'3 × 1 bit',17,false,'middle');
 d.line([[580,325],[735,325]]);d.text(657,314,'MISO (1 bit)',19,false,'middle');
 d.text(657,393,'ADC SPI',20,true,'middle');
 d.line([[1015,285],[1150,285]]);d.text(1082,248,'PWM',21,true,'middle');d.text(1082,275,'P48; 1 bit',18,false,'middle');
 d.line([[1370,285],[1470,285]]);d.text(1420,249,'Coil',19,false,'middle');d.text(1420,273,'current',19,false,'middle');
 d.line([[1582,360],[1582,455],[150,455],[150,360]],{dash:true});d.text(400,443,'Magnetic feedback (physical path)',21,false,'middle');
 d.box(735,650,280,160,['STM32L432KC','SPI1 DMA bridge','USART1 + TX DMA']);
 d.box(1150,650,220,160,['ESP32','UART1 / HTTP','Local access point']);
 d.box(1470,650,225,160,['Web browser','Targets / PID gains','Plots / CSV']);
 d.line([[875,650],[875,385]],{both:true});d.text(520,513,'SPI1: mode 0, 125 kHz',21,true);d.text(520,545,'SCK, CS_n, MOSI: MCU → FPGA',19);d.text(520,575,'MISO: FPGA → MCU',19);d.text(520,607,'24-bit position / 152-bit PID frames',19);
 d.line([[1015,695],[1150,695]]);d.line([[1150,765],[1015,765]]);d.text(1083,677,'UART',20,true,'middle');d.text(1083,728,'500000 baud',18,false,'middle');d.text(1083,753,'8N1',18,false,'middle');
 d.line([[1370,730],[1470,730]],{both:true});d.text(1420,675,'Wi-Fi',19,true,'middle');d.text(1420,702,'HTTP',19,false,'middle');
 d.text(45,864,'FPGA feedback is independent of browser traffic. MCU position polls: 40 Hz nominal.',23);
 d.text(45,903,'Browser polling target: 30 Hz. Position and PID commands share one request queue.',23);d.save();
}
{
 const d=new Drawing('fpga-datapath',1840,1580,'FPGA block diagram — acquisition and feedback datapath','top.sv | Arrow labels are RTL signals; each external SPI signal is one bit.');
 d.rect(140,115,1640,770);d.text(160,151,'UPduino iCE40UP5K / top',22,true);
 d.box(190,180,210,85,['HSOSC','int_osc: 48 MHz']);
 d.box(210,360,260,220,['adc_spi','CH0 / CH1','12-bit subtraction']);
 d.box(640,360,290,220,['pipelined_conversion','Integer reciprocal','Completed position']);
 d.box(1120,360,290,220,['pipelined_pid_controller','DSP P / I / D','Runtime coefficients']);
 d.box(1510,390,210,150,['pwm','9 × 256 clocks','8-bit duty']);
 d.line([[400,222],[1600,222]],{color:'#16802c',arrow:false,width:2.5});
 for(const [x,y] of [[340,360],[785,360],[1265,360],[1615,390]]){if(x!==340)d.dot(x,222,'#16802c');d.line([[x,x===340?265:222],[x,y]],{color:'#16802c',width:2.5});d.text(x+8,y-13,'clk',19,false,'start','#16802c');}
 const left=[['adc_clk (P44)',405,false],['adc_mosi (P18)',450,false],['adc_cs (P13)',495,false],['adc_miso (P9)',540,true]];
 for(const [name,y,input] of left){d.line(input?[[30,y],[210,y]]:[[210,y],[30,y]]);d.text(37,y-12,name,18);}
 d.line([[470,420],[640,420]]);d.text(555,402,'v_diff[11:0]',21,true,'middle');
 d.line([[930,420],[1120,420]]);d.text(1025,402,'pos[15:0]',22,true,'middle');
 d.line([[930,525],[1120,525]]);d.text(1025,506,'conversion_stable',19,false,'middle');d.text(1025,552,'→ PID enable',18,false,'middle');
 d.line([[1410,465],[1510,465]]);d.text(1460,448,'duty[7:0]',18,true,'middle');
 d.line([[1720,465],[1820,465]]);d.text(1770,443,'pwm',21,true,'middle');d.text(1770,505,'P48',19,false,'middle');
 d.box(540,680,200,85,['AND','Restart control']);
 d.line([[340,580],[340,708],[540,708]]);d.text(350,663,'n_readings_updated',18);
 d.line([[365,749],[475,749],[475,737],[540,737]]);d.text(365,779,'n_reset',19,true);
 d.line([[740,722],[785,722],[785,580]]);d.text(800,653,'n_reset &',19);d.text(800,680,'n_readings_updated',19);
 d.line([[1210,790],[1210,580]]);d.text(1210,823,'desired_state[15:0]',20,true,'middle');d.text(1210,852,'from mcu_interface',19,false,'middle');
 d.text(1430,642,'n_reset → PID reset',20);d.text(1430,681,'Gain request/readback ports:',20);d.text(1430,712,'see signal panel below.',20);
 d.text(175,919,'ADC and PWM reset inputs are tied high in top.sv. The converter restarts on each ADC update.',21);
 d.rect(140,965,1640,510);d.text(165,1000,'Runtime PID constants and validation IDs - same mcu_interface and PID instance',23,true);
 d.box(250,1040,350,400,['mcu_interface','Validate SPI packet','Stage requested gains','Serialize active readback']);
 d.box(1230,1040,350,400,['pipelined_pid_controller','Apply all gains while idle','Store active gains','Copy applied request ID']);
 const requests=[['requested_kp[15:0]',1080],['requested_ki[15:0]',1125],['requested_kd[15:0]',1170],['gain_request_id[15:0]',1215]];
 const readbacks=[['active_kp[15:0]',1280],['active_ki[15:0]',1325],['active_kd[15:0]',1370],['applied_gain_id[15:0]',1415]];
 for(const [name,y]of requests){d.line([[600,y],[1230,y]],{color:'#2457a7'});d.text(915,y-12,name,22,true,'middle','#2457a7');}
 for(const [name,y]of readbacks){d.line([[1230,y],[600,y]],{color:'#925118'});d.text(915,y-12,name,22,true,'middle','#925118');}
 d.text(165,1506,'Gains: signed 16-bit, allowed 0-32767. IDs: unsigned 16-bit. MCU confirms the applied ID and all three active gains.',21);d.save();
}
{
 const d=new Drawing('fpga-interface',1630,1080,'FPGA block diagram — SPI, target, and runtime gain interface','top.sv | Vector widths are explicit; unvectorized SPI, clock, and reset signals are one bit.');
 d.rect(245,120,1260,835);d.text(270,155,'mcu_interface ↔ pipelined_pid_controller',22,true);
 d.box(320,250,345,630,['mcu_interface','SPI sampler / validation','Target register','PID command staging','Telemetry snapshot']);
 d.box(1080,250,345,630,['pipelined_pid_controller','Atomic idle-boundary update','Live gain registers','Applied request ID','Integral state retained']);
 const toPid=[['desired_setpoint[15:0]',315],['gain_request_id[15:0]',380],['requested_kp[15:0]',445],['requested_ki[15:0]',510],['requested_kd[15:0]',575]];
 for(const [s,y]of toPid){d.line([[665,y],[1080,y]]);d.text(872,y-12,s,21,true,'middle');}
 for(const [s,y]of [['applied_gain_id[15:0]',660],['active_kp[15:0]',720],['active_ki[15:0]',780],['active_kd[15:0]',840]]){d.line([[1080,y],[665,y]]);d.text(872,y-12,s,21,true,'middle');}
 for(const [s,y,inp]of [['sck / mcu_clk (P21)',320,true],['cs_n / mcu_cs (P20)',385,true],['mosi / mcu_mosi (P10)',450,true],['miso / mcu_miso (P12)',515,false],['position[15:0]',715,true],['duty[7:0]',795,true]]){d.line(inp?[[35,y],[320,y]]:[[320,y],[35,y]]);d.text(43,y-13,s,19,inp&&y>600);}
 d.line([[420,193],[1200,193]],{color:'#16802c',arrow:false});d.line([[420,193],[420,250]],{color:'#16802c'});d.line([[1200,193],[1200,250]],{color:'#16802c'});d.text(680,181,'clk = int_osc (48 MHz)',21,true,'start','#16802c');
 d.line([[550,222],[1330,222]],{arrow:false,dash:true});d.line([[550,222],[550,250]],{dash:true});d.line([[1330,222],[1330,250]],{dash:true});d.text(685,244,'n_reset (active low)',18);
 d.text(270,920,'SPI: mode 0, MSB first. Position: 24 bits; PID query/write: 152 bits.',21);
 d.text(40,993,'MCU confirmation: applied_gain_id matches the sent ID, and active_kp/ki/kd match the requested values.',21);d.save();
}

// Minimal S-expression reader for extracting stock KiCad symbol definitions.
function parse(s){const ts=s.match(/"(?:\\.|[^"\\])*"|[()]|[^\s()]+/g);let i=0;function one(){const t=ts[i++];if(t==='('){const a=[];while(ts[i]!==')')a.push(one());i++;return a;}return t.startsWith('"')?JSON.parse(t):t;}return one();}
const str=a=>Array.isArray(a)?'('+a.map(str).join(' ')+')':/^[\w.+~#?\-]+$/.test(a)?a:q(a);
const libdir=process.env.KICAD_SYMBOL_DIR||'C:/Program Files/KiCad/10.0/share/kicad/symbols';
const cache=new Map();
const rawcache=new Map();
function stock(lib,name){const key=lib+':'+name;if(cache.has(key))return cache.get(key);const source=fs.readFileSync(path.join(libdir,lib+'.kicad_sym'),'utf8');const start=source.indexOf('(symbol '+q(name));if(start<0)throw Error('Missing symbol '+key);let depth=0,quoted=false,escaped=false,end=start;for(;end<source.length;end++){const c=source[end];if(quoted){if(escaped)escaped=false;else if(c==='\\')escaped=true;else if(c==='"')quoted=false;}else if(c==='"')quoted=true;else if(c==='(')depth++;else if(c===')'&&--depth===0){end++;break;}}const raw=source.slice(start,end).replace('(symbol '+q(name),'(symbol '+q(key));rawcache.set(key,raw);const parsed=parse(raw);cache.set(key,parsed);return parsed;}
function prop(name,value,x,y,hide=false,angle=0){return `(property ${q(name)} ${q(value)} (at ${x} ${y} ${angle}) (effects (font (size 1.7 1.7))${hide?' (hide yes)':''}))`;}
const fx='(effects (font (size 1.6 1.6)))';
function pin(n,name,type,x,y,ang){return `(pin ${type} line (at ${x} ${-y} ${ang}) (length 5.08) (name ${q(name)} (effects (font (size 1.55 1.55)))) (number ${q(n)} (effects (font (size 1.35 1.35)))))`;}
function custom(name,units){return `(symbol ${q('MicroPEs:'+name)} (pin_names (offset 1.016)) (in_bom yes) (on_board yes)
 ${prop('Reference','U',0,0)} ${prop('Value',name,0,0)}
 ${units.map((u,i)=>`(symbol ${q(name+'_'+(i+1)+'_1')} (rectangle (start ${-u.w/2} ${u.h/2}) (end ${u.w/2} ${-u.h/2}) (stroke (width 0.254) (type default)) (fill (type background))) ${u.pins.join(' ')})`).join('\n')})`;}
const left=(n,s,y,w,type='input')=>pin(n,s,type,-w/2-5.08,y,0);
const right=(n,s,y,w,type='output')=>pin(n,s,type,w/2+5.08,y,180);
const up=(n,s,x,h,type='power_in')=>pin(n,s,type,x,-h/2-5.08,270);
const down=(n,s,x,h,type='power_in')=>pin(n,s,type,x,h/2+5.08,90);
const upduino=custom('UPduino',[{w:36,h:74,pins:[left('44','adc_clk',-18,36,'output'),left('18','adc_mosi',-6,36,'output'),left('9','adc_miso',6,36),left('13','adc_cs',18,36,'output'),up('3V3','3V3',0,74,'power_out'),down('GND','GND',0,74)]},{w:36,h:74,pins:[right('21','mcu_clk',-18,36,'input'),right('20','mcu_cs',-6,36,'input'),right('12','mcu_miso',6,36,'output'),right('10','mcu_mosi',18,36,'input')]},{w:36,h:36,pins:[right('48','pwm',0,36,'output'),left('43','n_reset',0,36,'input')]}]);
const hall=custom('DRV5056_TO92',[{w:24,h:20,pins:[up('1','VCC',0,20),down('2','GND',0,20),right('3','OUT',0,24)]}]);
const adc=custom('MCP3204',[{w:42,h:64,pins:[left('1','CH0',-18,42),left('2','CH1',-6,42),left('3','CH2',6,42),left('4','CH3',18,42),left('5','NC',26,42,'no_connect'),right('6','NC',26,42,'no_connect'),right('11','CLK',-18,42,'input'),right('9','DIN',-6,42,'input'),right('10','DOUT',6,42,'output'),right('8','~{CS}/SHDN',18,42,'input'),up('14','VDD',-8,64),up('13','VREF',8,64),down('12','AGND',-8,64),down('7','DGND',8,64)]}]);
const stm=custom('NUCLEO_L432KC',[{w:44,h:70,pins:[left('PB3','SPI1_SCK',-18,44,'output'),left('PA11','SPI_CS_n',-6,44,'output'),left('PB4','SPI1_MISO',6,44,'input'),left('PB5','SPI1_MOSI',18,44,'output'),right('PA9','USART1_TX',-10,44),right('PA10','USART1_RX',10,44,'input'),up('USB','',0,70,'passive'),down('GND','GND',0,70)]}]);
const esp=custom('ESP32_DEVKIT',[{w:38,h:70,pins:[left('16','UART1_RX',-10,38),left('17','UART1_TX',10,38,'output'),up('USB-C','',0,70,'passive'),down('GND','GND',0,70)]}]);
const rootid=uuid(), sheetids={sensing:uuid(),digital:uuid(),power:uuid()};
class Sheet{
 constructor(name,title,index){Object.assign(this,{name,title,index,id:sheetids[name],els:[],libs:new Map(),pins:new Map()});}
 addlib(id,raw){this.libs.set(id,raw);}
 text(x,y,t,size=1.8){this.els.push(`(text ${q(t)} (at ${x} ${y} 0) (effects (font (size ${size} ${size})) (justify left)) (uuid ${uuid()}))`);}
 wire(...pts){for(let i=1;i<pts.length;i++)this.els.push(`(wire (pts (xy ${pts[i-1].join(' ')}) (xy ${pts[i].join(' ')})) (stroke (width 0) (type default)) (uuid ${uuid()}))`);}
 dot(x,y){this.els.push(`(junction (at ${x} ${y}) (diameter 0) (color 0 0 0 0) (uuid ${uuid()}))`);}
 label(x,y,t,ang=0){this.els.push(`(global_label ${q(t)} (shape bidirectional) (at ${x} ${y} ${ang}) (effects (font (size 1.6 1.6)) (justify left)) (uuid ${uuid()}) ${prop('Intersheetrefs','${INTERSHEET_REFS}',x,y,true)})`);}
 nc(p){this.els.push(`(no_connect (at ${p.join(' ')}) (uuid ${uuid()}))`);}
 part(libid,ref,value,x,y,angle=0,unit=1){
  const own=libid.startsWith('MicroPEs:')?({UPduino:upduino,DRV5056_TO92:hall,MCP3204:adc,NUCLEO_L432KC:stm,ESP32_DEVKIT:esp})[libid.split(':')[1]]:null;
  let lib=own?parse(own):stock(...libid.split(':'));
  this.addlib(libid,own||rawcache.get(libid));const ps=[];for(const item of lib){if(Array.isArray(item)&&item[0]==='symbol'&&(item[1].endsWith('_'+unit+'_1')||item[1].endsWith('_0_1')||item[1].endsWith('_0_0'))){for(const p of item){if(Array.isArray(p)&&p[0]==='pin'){const at=p.find(a=>Array.isArray(a)&&a[0]==='at');const num=p.find(a=>Array.isArray(a)&&a[0]==='number')[1];const a=angle*Math.PI/180,lx=+at[1],ly=+at[2];const xy=[+(x+Math.cos(a)*lx-Math.sin(a)*ly).toFixed(4),+(y-Math.sin(a)*lx-Math.cos(a)*ly).toFixed(4)];this.pins.set(ref+':'+num,xy);ps.push(`(pin ${q(num)} (uuid ${uuid()}))`);}}}}
  const hidden=libid.startsWith('power:');let rx=x,ry=y-8,vx=x,vy=y-5;
  if(own){const body=lib.find(a=>Array.isArray(a)&&a[0]==='symbol'&&a[1].endsWith('_'+unit+'_1')).find(a=>Array.isArray(a)&&a[0]==='rectangle');const start=body.find(a=>Array.isArray(a)&&a[0]==='start');const top=y-Number(start[2]);ry=top+5;vy=top+10;if(libid.includes('DRV5056')){rx=vx=x-25;ry=y-3;vy=y+3;value='DRV5056';}if(ref==='A1'){value='UPduino v3.1';rx=x-8;} }
  else if(!hidden&&(angle===0||ref==='D1')){rx=vx=x+(ref==='D1'?17:ref.startsWith('Q')||ref.startsWith('L')?14:9);ry=y-3;vy=y+2;}
  this.els.push(`(symbol (lib_id ${q(libid)}) (at ${x} ${y} ${angle}) (unit ${unit}) (in_bom yes) (on_board yes) (dnp no) (uuid ${uuid()}) ${prop('Reference',ref,rx,ry,hidden,angle%180)} ${prop('Value',value,vx,vy,hidden&&libid!=='power:+3V3',angle%180)} ${ps.join(' ')} (instances (project "micrope-schematics" (path "/${rootid}/${this.id}" (reference ${q(ref)}) (unit ${unit})))))`);
  return n=>this.pins.get(ref+':'+n);
 }
 supply(p,net,dy=-6){this.wire(p,[p[0],p[1]+dy]);if(net==='+3V3')this.part('power:+3V3','#PWR'+this.index+this.els.length,'+3V3',p[0],p[1]+dy);else this.label(p[0],p[1]+dy,net,0);}
 ground(p){this.wire(p,[p[0],p[1]+5]);this.part('power:GND','#PWR'+this.index+this.els.length,'GND',p[0],p[1]+5);}
 save(){const text=`(kicad_sch (version 20250114) (generator "eeschema") (uuid ${this.id}) (paper "A4") (title_block (title ${q(this.title)}) (date "2026-12-07") (rev "1.0") (company "MicroPEs | Stephen Kanti Mahanty and Ben Lertwachara") (comment 1 "ENGR 155 | Board pin names shown; development-board internals omitted")) (lib_symbols ${[...this.libs.values()].join('\n')}) ${this.els.join('\n')})`;fs.writeFileSync(path.join(cad,this.name+'.kicad_sch'),text);}
}
{
 const s=new Sheet('sensing','MicroPEs — Hall sensing and ADC',1);
 s.text(17,18,'SHEET 1 — HALL SENSORS / MCP3204 / FPGA ADC PORT',2.8);
 const h1=s.part('MicroPEs:DRV5056_TO92','U1','DRV5056 / TO-92',48,65);
 const h2=s.part('MicroPEs:DRV5056_TO92','U2','DRV5056 / TO-92',48,112);
 const a=s.part('MicroPEs:MCP3204','U3','MCP3204 / PDIP-14',137,83);
 const f=s.part('MicroPEs:UPduino','A1','UPduino v3.1 / ADC',237,83,0,1);
 s.wire(h1('3'),a('1'));s.label(84,65,'HALL_A');
 s.wire(h2('3'),[91,h2('3')[1]],[91,a('2')[1]],a('2'));s.label(72,112,'HALL_B');
 s.supply(h1('1'),'+3V3');s.ground(h1('2'));
 s.wire(h2('1'),[26,h2('1')[1]]);s.supply([26,h2('1')[1]],'+3V3');s.ground(h2('2'));
 for(const n of['14','13'])s.supply(a(n),'+3V3',-9);
 for(const n of['12','7'])s.ground(a(n));
 for(const n of['3','4','5','6'])s.nc(a(n));
 s.supply(f('3V3'),'+3V3',-7);s.ground(f('GND'));
 for(const [ap,fp,label]of[['11','44','ADC_SCK'],['9','18','ADC_MOSI'],['10','9','ADC_MISO'],['8','13','ADC_CS_n']]){s.wire(a(ap),f(fp));s.text(179,a(ap)[1]-2,label,1.65);}
 for(const [ref,x]of[['C1',45],['C2',90],['C3',137]]){const c=s.part('Device:C',ref,'100nF',x,153);s.supply(c('1'),'+3V3',-6);s.ground(c('2'));}
 s.text(166,142,'C1/C2: one at each Hall sensor.',1.8);s.text(166,149,'C3: local ADC supply bypass.',1.8);s.text(166,156,'Bypass capacitors are recommended;',1.8);s.text(166,163,'installed fitment was not recorded.',1.8);
 s.text(17,183,'CH2 / CH3 unused; pins 5 / 6 are NC. VDD and VREF use the +3V3 logic rail.',1.7);s.save();
}
{
 const s=new Sheet('digital','MicroPEs — FPGA, MCU, and ESP32 interconnect',2);
 s.text(17,18,'SHEET 2 — SPI / UART / DEVELOPMENT-BOARD POWER',2.8);
 const f=s.part('MicroPEs:UPduino','A1','UPduino v3.1 / MCU SPI',47,83,0,2);
 const m=s.part('MicroPEs:NUCLEO_L432KC','A2','NUCLEO-L432KC',141,83);
 const e=s.part('MicroPEs:ESP32_DEVKIT','A3','ESP32 DevKit / USB-C',245,83);
 for(const [fp,mp,label]of[['21','PB3','SPI_SCK'],['20','PA11','SPI_CS_n'],['12','PB4','SPI_MISO'],['10','PB5','SPI_MOSI']]){s.wire(f(fp),m(mp));s.text(77,f(fp)[1]-2,label,1.7);}
 s.wire(m('PA9'),e('16'));s.text(182,70,'MCU_TX → ESP_RX',1.6);
 s.wire(e('17'),m('PA10'));s.text(182,90,'ESP_TX → MCU_RX',1.6);
 s.ground(m('GND'));s.ground(e('GND'));
 s.supply(m('USB'),'USB_NUCLEO',-8);s.supply(e('USB-C'),'USB_ESP32',-8);
 s.text(19,140,'SPI1: mode 0, MSB first, 125 kHz. Position frames: 24 bits. PID frames: 152 bits.',1.9);
 s.text(19,149,'USART1 ↔ UART1: 500000 baud, 8N1. USB diagnostics: 115200 baud.',1.9);
 s.text(19,158,'All board grounds connect to the common GND net. Use separate USB power feeds.',1.9);
 s.text(19,167,'Do not link the boards’ 3V3 / 5V / VIN headers. MCU labels are GPIO port names.',1.9);
 s.text(19,180,'FPGA numbers are silicon-pad labels from pins.pcf; ESP32 numbers are GPIO labels.',1.7);s.save();
}
{
 const s=new Sheet('power','MicroPEs — electromagnet PWM drive',3);
 s.text(17,18,'SHEET 3 — ELECTROMAGNET / MOSFET / FLYBACK',2.8);
 const f=s.part('MicroPEs:UPduino','A1','UPduino v3.1 / PWM',48,91,0,3);
 const r=s.part('Device:R','R1','1k',111,91,90);
 const q1=s.part('Transistor_FET:Q_NMOS_GDS','Q1','IRLZ44N',182,91);
 const pd=s.part('Device:R','R2','47k',145,120);
 const l=s.part('Device:L','L1','Coil 7.2 ohm',184.54,48);
 const d=s.part('Device:D','D1','1N4007',238,48,270);
 s.wire(f('48'),r('1'));s.wire(r('2'),q1('1'));s.text(83,87,'PWM',1.7);
 s.wire([145,91],pd('1'));s.dot(145,91);s.ground(pd('2'));
 s.wire(l('2'),q1('2'));s.wire([184.54,66],[238,66],d('2'));s.dot(184.54,66);
 s.wire(l('1'),[184.54,30],[238,30],d('1'));s.dot(184.54,30);s.label(184.54,30,'VCOIL',0);
 s.ground(q1('3'));
 s.wire(f('43'),[18,91]);s.label(18,91,'n_reset',90);
 s.text(20,141,'Q1 TO-220 pinout: 1 = gate, 2 = drain (also tab), 3 = source.',1.9);
 s.text(20,150,'D1 cathode (band) connects to VCOIL; anode connects to the drain / coil-low node.',1.9);
 s.text(20,159,'IRLZ44N, R1 = 1k, R2 = 47k, and D1 = 1N4007.',1.9);
 s.text(20,168,'VCOIL is the separate bench-supply rail (12 V in the original drive circuit).',1.9);
 s.text(20,177,'Bench-supply negative connects to common GND. n_reset: P43 pull-up enabled in constraints.',1.8);
 s.text(20,186,'Coil: 7.2 ohm DC. D1: R_eff = V_F / I_F <= 1.1 ohm at 1 A, 25 C (Vishay datasheet).',1.8);s.save();
}
// Native hierarchical project: global net labels join the three drawing sheets.
const sheetBlocks=Object.entries(sheetids).map(([name,id],i)=>`(sheet (at ${40+i*80} 70) (size 65 35) (fields_autoplaced yes) (stroke (width 0.254) (type default)) (fill (color 0 0 0 0)) (uuid ${id}) (property "Sheetname" ${q(name)} (at ${40+i*80} 69 0) ${fx}) (property "Sheetfile" ${q(name+'.kicad_sch')} (at ${40+i*80} 106 0) ${fx}) (instances (project "micrope-schematics" (path "/${rootid}" (page ${q(i+2)})))))`).join('\n');
fs.writeFileSync(path.join(cad,'micrope-schematics.kicad_sch'),`(kicad_sch (version 20250114) (generator "eeschema") (uuid ${rootid}) (paper "A4") (title_block (title "MicroPEs — electrical schematic set") (date "2026-12-07") (rev "1.0") (company "Stephen Kanti Mahanty and Ben Lertwachara | ENGR 155")) (lib_symbols) (text "MicroPEs — electrical schematic set" (at 30 30 0) (effects (font (size 3 3)) (justify left)) (uuid ${uuid()})) (text "Global labels connect matching nets across sheets. Board internal circuits are omitted." (at 30 45 0) (effects (font (size 1.8 1.8)) (justify left)) (uuid ${uuid()})) ${sheetBlocks} (sheet_instances (path "/" (page "1"))))`);
const cli=process.env.KICAD_CLI||'C:/Program Files/KiCad/10.0/bin/kicad-cli.exe';
// Include editable project-local libraries, in addition to cached schematic symbols.
const localLibraries=new Map([['MicroPEs',[upduino,hall,adc,stm,esp].map(s=>s.replace('(symbol "MicroPEs:','(symbol "'))]]);
for(const [id,raw]of rawcache){const [lib,name]=id.split(':');if(!localLibraries.has(lib))localLibraries.set(lib,[]);localLibraries.get(lib).push(raw.replace('(symbol '+q(id),'(symbol '+q(name)));}
for(const [lib,defs]of localLibraries)fs.writeFileSync(path.join(cad,lib+'.kicad_sym'),`(kicad_symbol_lib (version 20241209) (generator "kicad_symbol_editor") ${defs.join('\n')})`);
fs.writeFileSync(path.join(cad,'sym-lib-table'),`(sym_lib_table ${[...localLibraries.keys()].map(lib=>`(lib (name ${q(lib)}) (type "KiCad") (uri ${q('${KIPRJMOD}/'+lib+'.kicad_sym')}) (options "") (descr "Project-local drawing symbols"))`).join('\n')})`);
fs.writeFileSync(path.join(cad,'micrope-schematics.kicad_pro'),JSON.stringify({meta:{filename:'micrope-schematics.kicad_pro',version:1}},null,2));
for(const args of [['sch','export','svg','--black-and-white','--output',out+path.sep,path.join(cad,'micrope-schematics.kicad_sch')],['sch','export','pdf','--black-and-white','--output',path.join(localBuild,'micrope-schematics.pdf'),path.join(cad,'micrope-schematics.kicad_sch')]]){
 try{process.stdout.write(execFileSync(cli,args,{encoding:'utf8',windowsHide:true}));}catch(e){console.error(e.stdout?.toString(),e.stderr?.toString());throw e;}
}
process.stdout.write(execFileSync(cli,['sch','export','netlist','--format','kicadxml','--output',path.join(out,'micrope-netlist.xml'),path.join(cad,'micrope-schematics.kicad_sch')],{encoding:'utf8',windowsHide:true}));
// KiCad may write a local UI/session file while exporting; it is not a source.
fs.rmSync(path.join(cad,'micrope-schematics.kicad_prl'),{force:true});
// Trim drawing-sheet borders for readable embedded website figures. The PDF
// and original SVGs retain the complete KiCad drawing sheets and title blocks.
for(const [name,view]of Object.entries({sensing:[14,25,264,143],digital:[18,25,264,112],power:[15,25,265,165]})){
 let svg=fs.readFileSync(path.join(out,'micrope-schematics-'+name+'.svg'),'utf8');
 svg=svg.replace(/width="[^"]+" height="[^"]+" viewBox="[^"]+"/,`width="${view[2]}mm" height="${view[3]}mm" viewBox="${view.join(' ')}"`);
 fs.writeFileSync(path.join(out,'schematic-'+name+'.svg'),svg);
}
// Keep the downloadable source bundle limited to drawings and editable sources.
execFileSync('tar',['-a','-cf',path.join(out,'micrope-drawings.zip'),'kicad','README.md','system-block.svg','fpga-datapath.svg','fpga-interface.svg','schematic-sensing.svg','schematic-digital.svg','schematic-power.svg'],{cwd:out,windowsHide:true});
console.log('Generated website figures and source bundle; combined PDF is local-only in build/engineering.');
