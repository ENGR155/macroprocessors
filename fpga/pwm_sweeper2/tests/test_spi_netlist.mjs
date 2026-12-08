// Cycle-level execution of Yosys's generic RTL cells; no native simulator needed.
// Generate build/mcu_sim.json with the command in README.md, then run this file.
import fs from 'node:fs';
import assert from 'node:assert/strict';
export function makeSimulator(module) {
const cells = Object.values(module.cells).filter(c => c.type !== '$scopeinfo');
const sequential = cells.filter(c => ['$sdff', '$sdffe'].includes(c.type));
const values = new Map();
const readBits = bits => bits.map(b => typeof b === 'string' ? b : values.get(b));
const number = bits => readBits(bits).reduce((n, b, i) => {
  if (b !== '0' && b !== '1') throw Error('Unknown numeric input ' + b);
  return n | (BigInt(b) << BigInt(i));
}, 0n);
const put = (bits, n) => bits.forEach((b, i) => { if (typeof b === 'number') values.set(b, Array.isArray(n) ? n[i] : String(Number((n >> BigInt(i)) & 1n))); });
const param = (c, key) => BigInt('0b' + c.parameters[key]);
for (const p of Object.values(module.ports).filter(p => p.direction === 'input')) put(p.bits, 0n);
for (const c of sequential) put(c.connections.Q, 0n);
// Honor the FPGA configuration-time INIT values, independently of reset pins.
for (const net of Object.values(module.netnames)) {
  if (!net.attributes?.init) continue;
  const init = net.attributes.init.split('').reverse();
  net.bits.forEach((bit, i) => {
    if (typeof bit === 'number' && (init[i] === '0' || init[i] === '1')) values.set(bit, init[i]);
  });
}
// Sort combinational cells once by their actual signal dependencies.
const known = new Set(values.keys()), ordered = [];
let remaining = cells.filter(c => !sequential.includes(c));
while (remaining.length) {
  const ready = remaining.filter(c => Object.entries(c.connections).every(([p, bits]) =>
    c.port_directions[p] !== 'input' || bits.every(b => typeof b === 'string' || known.has(b))));
  assert(ready.length, 'Combinational graph must be acyclic');
  for (const c of ready) {
    ordered.push(c);
    for (const [p, bits] of Object.entries(c.connections)) if (c.port_directions[p] === 'output') bits.forEach(b => known.add(b));
  }
  remaining = remaining.filter(c => !ready.includes(c));
}
function settle() {
  for (const c of ordered) {
    const a = () => number(c.connections.A), b = () => number(c.connections.B);
    let result;
    switch (c.type) {
      case '$mux': result = readBits(number(c.connections.S) ? c.connections.B : c.connections.A); break;
      case '$not': result = ~a(); break;
      case '$logic_not': result = a() ? 0n : 1n; break;
      case '$reduce_bool': case '$reduce_or': result = a() ? 1n : 0n; break;
      case '$reduce_and': result = a() === (1n << BigInt(c.connections.A.length)) - 1n ? 1n : 0n; break;
      case '$logic_and': result = a() && b() ? 1n : 0n; break;
      case '$logic_or': result = a() || b() ? 1n : 0n; break;
      case '$eq': result = a() === b() ? 1n : 0n; break;
      case '$ne': result = a() !== b() ? 1n : 0n; break;
      case '$lt': result = a() < b() ? 1n : 0n; break;
      case '$xor': result = a() ^ b(); break;
      case '$add': result = a() + b(); break;
      default: throw Error('Unsupported RTL cell: ' + c.type);
    }
    put(c.connections.Y, result);
  }
}
function input(name, value) { put(module.ports[name].bits, BigInt(value)); }
function output(name) { return Number(number(module.ports[name].bits)); }
function cycle(count = 1) {
  for (let n = 0; n < count; ++n) {
    settle();
    const updates = sequential.map(c => {
      const reset = number(c.connections.SRST) === param(c, 'SRST_POLARITY');
      const enabled = c.type === '$sdff' || number(c.connections.EN) === param(c, 'EN_POLARITY');
      return [c.connections.Q, reset ? param(c, 'SRST_VALUE') : number(enabled ? c.connections.D : c.connections.Q)];
    });
    for (const [q, v] of updates) put(q, v);
    settle();
  }
}
return {input, output, cycle, readPort: name => readBits(module.ports[name].bits)};
}
const module = JSON.parse(fs.readFileSync(new URL('../build/mcu_sim.json', import.meta.url))).modules.mcu_interface;
const {input, output, cycle, readPort} = makeSimulator(module);
input('cs_n', 1); input('position', 286); input('duty', 85);
input('active_kp', 1800); input('active_ki', 1000); input('active_kd', 15000);
cycle(8); input('n_reset', 1); cycle(8);
function packet(op, id, kp, ki, kd, goal = 286) {
  const words = [op, id, kp, ki, kd, (~id) & 65535];
  const check = words.reduce((v, w) => v ^ w, goal);
  const bytes = [0, goal >> 8, goal & 255];
  for (const w of [...words, check, 0xc35a | (goal & 1)]) bytes.push(w >> 8, w & 255);
  return bytes;
}
function transfer(bytes, bitLength = bytes.length * 8) {
  input('cs_n', 0); cycle(8);
  let rx = 0n;
  for (let bit = 0; bit < bitLength; bit++) {
    input('mosi', (bytes[bit >> 3] >> (7 - (bit & 7))) & 1); cycle(8);
    input('sck', 1); cycle(8); rx = (rx << 1n) | BigInt(output('miso'));
    input('sck', 0); cycle(8);
  }
  input('cs_n', 1); cycle(10);
  assert.deepEqual(readPort('miso'), ['z']);
  return rx;
}
const normal = [0, 1, 30];
transfer(normal); const initial = transfer(normal);
assert.equal(initial, 0x55011en);
assert.equal(output('desired_setpoint'), 286);
const write = packet(0x5047, 1, 2400, 0, 16000);
transfer(write);
assert.equal(output('gain_request_id'), 1);
assert.deepEqual(['requested_kp', 'requested_ki', 'requested_kd'].map(output), [2400, 0, 16000]);
const pending = transfer(packet(0x5051, 0, 0, 0, 0));
assert.equal(Number((pending >> 40n) & 255n), 1, 'Readback flags indicate unapplied set');
// Model the PID acknowledging its idle-boundary commit through its input ports.
input('applied_gain_id', 1); input('active_kp', 2400); input('active_ki', 0); input('active_kd', 16000); cycle(8);
const applied = transfer(packet(0x5051, 0, 0, 0, 0));
assert.equal(Number((applied >> 96n) & 65535n), 1);
assert.equal(Number((applied >> 112n) & 65535n), 0x4d50);
assert.equal(Number((applied >> 80n) & 65535n), 2400);
assert.equal(Number((applied >> 64n) & 65535n), 0);
assert.equal(Number((applied >> 48n) & 65535n), 16000);
const prefix = applied >> 40n;
let checksum = 0n;
for (let bit = 0n; bit < 112n; bit += 16n) checksum ^= (prefix >> bit) & 65535n;
assert.equal((applied >> 24n) & 65535n, checksum);
transfer(packet(0x5047, 1, 111, 222, 333)); assert.equal(output('requested_kp'), 2400);
const corrupt = packet(0x5047, 2, 10, 20, 30); corrupt[16] ^= 1;
transfer(corrupt); assert.equal(output('gain_request_id'), 1);
transfer(packet(0x5047, 2, 32768, 0, 0)); assert.equal(output('gain_request_id'), 1);
transfer(write, 151); assert.equal(output('gain_request_id'), 1);
transfer([...write, 0]); assert.equal(output('gain_request_id'), 1);
transfer(packet(0x5047, 2, 0, 32767, 32767, 287)); assert.equal(output('gain_request_id'), 2);
transfer(packet(0x5047, 3, 10, 20, 30, 287)); assert.equal(output('gain_request_id'), 2, 'Pending set cannot be replaced');
assert.equal(output('desired_setpoint'), 287);
input('n_reset', 0); cycle(6); assert.equal(output('gain_request_id'), 0);
console.log('PASS synthesized SPI RTL: original target frames, 152-bit gain frames, readback/checksum, duplicate/pending IDs, bounds, corrupt/short/oversized frames and reset');

const gainModule = JSON.parse(fs.readFileSync(new URL('../build/gain_sim.json', import.meta.url))).modules.pid_gain_control;
const gain = makeSimulator(gainModule);
gain.input('n_reset', 1); gain.input('enable', 1); gain.cycle(8);
assert.deepEqual(['active_kp','active_ki','active_kd','applied_gain_id'].map(gain.output), [1800,1000,15000,0],
  'Configuration must load defaults even if reset is never asserted');
gain.input('n_reset', 0); gain.cycle(8); gain.input('n_reset', 1); gain.cycle(8);
assert.deepEqual(['active_kp','active_ki','active_kd','applied_gain_id'].map(gain.output), [1800,1000,15000,0]);
gain.input('gain_request_id', 1); gain.input('requested_kp', 2400);
gain.input('requested_ki', 0); gain.input('requested_kd', 16000); gain.cycle(25);
assert.deepEqual(['active_kp','active_ki','active_kd','applied_gain_id'].map(gain.output), [1800,1000,15000,0], 'No gains change during a calculation');
gain.input('enable', 0); gain.cycle();
assert.deepEqual(['active_kp','active_ki','active_kd','applied_gain_id'].map(gain.output), [2400,0,16000,1], 'All gains and ID commit together at idle');
gain.input('enable', 1); gain.cycle(25);
assert.equal(gain.output('active_kp'), 2400);
gain.input('n_reset', 0); gain.cycle(2);
assert.deepEqual(['active_kp','active_ki','active_kd','applied_gain_id'].map(gain.output), [1800,1000,15000,0]);
console.log('PASS synthesized PID gain registers: defaults, atomic idle-boundary update, stable gains during calculation, and reset');
