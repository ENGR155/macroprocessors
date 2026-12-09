import {readFileSync} from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';

// Exercise the actual page with a monotonic clock and controlled HTTP latency.
const html = readFileSync(new URL('dashboard.html', import.meta.url), 'utf8');
const script = html.match(/<script>([\s\S]*)<\/script>/)[1];
const firmware = readFileSync(new URL('../mcu/src/main.c', import.meta.url), 'utf8');
const server = readFileSync(new URL('esp32/MaglevWebESP32/web_server.cpp', import.meta.url), 'utf8');
const baud = Number(server.match(/constexpr uint32_t baud = (\d+);/)[1]);
const clock = Number(firmware.match(/#define MAGLEV_UART_CLOCK_HZ (\d+)u/)[1]);
assert.equal(baud, Number(firmware.match(/#define MAGLEV_UART_BAUD (\d+)u/)[1]));
assert.equal(clock / baud, 32);
assert.match(firmware, /USART1->BRR = MAGLEV_UART_CLOCK_HZ \/ MAGLEV_UART_BAUD;/);
assert.match(firmware, /#define MAGLEV_SAMPLE_PERIOD_MS 25u/);
// Even a full reply buffer fits comfortably inside one 30 Hz period at 8N1.
const capacity = Number(firmware.match(/reply\[(\d+)\]/)[1]);
assert(capacity * 10 / baud < 1 / 30);

const period = 1000 / 30;
let clockMs = 0, latency = 10, fail = false, active = 0, peak = 0, pending;
let timers = [], fetches = [], release;
const elements = new Map();
const canvas = new Proxy({}, {get: () => () => {}});
function element(id) {
  if (!elements.has(id)) elements.set(id, {
    textContent: '', value: id === 'metric' ? 'percent' : '', disabled: true,
    min: '10', max: '20', clientWidth: 900, clientHeight: 300,
    getContext: () => canvas, events: {},
    addEventListener(type, fn) { this.events[type] = fn; }
  });
  return elements.get(id);
}
const sample = {schema: 'maglev-gap-v1', result: 'ok', ms: 1000, sample_ms: 975,
  seq: 1, valid: true, age_ms: 25, duty_count: 128, period_counts: 256,
  position_valid: true, position_count: 282, active_target: 286, target_goal: 286,
  manual: false, min_target:167, max_target:1166, spi_failures: 0, uart_errors: 0, invalid_words: 0};
const sandbox = {
  performance: {now: () => clockMs},
  document: {getElementById: element, addEventListener() {}}, window: {devicePixelRatio: 1, addEventListener() {}},
  location: {search: ''}, URLSearchParams, AbortController, Date,
  setTimeout(fn, ms) { timers.push({fn, ms}); return fn; },
  clearTimeout(fn) { timers = timers.filter(timer => timer.fn !== fn); },
  setInterval() {},
  async fetch(url, options) {
    fetches.push({url, options, started: clockMs});
    peak = Math.max(peak, ++active);
    try {
      if (pending) await pending;
      clockMs += latency;
      if (fail) throw Error('offline');
      return {ok: true, json: async () => ({...sample})};
    } finally { --active; }
  }
};
vm.createContext(sandbox);
vm.runInContext(script, sandbox);
const flush = () => new Promise(resolve => setImmediate(resolve));
await flush();
function pollTimer() {
  const found = timers.filter(timer => timer.fn.name === 'poll');
  assert.equal(found.length, 1, 'Exactly one future poll');
  return found[0];
}
async function tick() {
  const timer = pollTimer();
  timers = timers.filter(item => item !== timer);
  clockMs += timer.ms;
  const result = timer.fn();
  await flush();
  return result;
}
assert(Math.abs(pollTimer().ms - (period - 10)) < 1e-9);
for (let i = 0; i < 30; i++) await tick();
assert(Math.abs(fetches[30].started - fetches[0].started - 1000) < 1e-8,
  'Thirty poll intervals take one second, including request latency');
assert.equal(vm.runInContext('history.length', sandbox), 1, 'Repeated samples are not duplicated');

latency = 80;
await tick();
assert.equal(pollTimer().ms, 0, 'Slow requests do not add another 33 ms delay');
latency = 10;
await tick();
assert(Math.abs(pollTimer().ms - (period - 10)) < 1e-9);
fail = true;
await tick();
assert.equal(pollTimer().ms, 500, 'Failures back off');
fail = false;
await tick();

// A target request shares the polling loop and cannot race a telemetry request.
element('target').value = '11.2';
element('target-form').events.submit({preventDefault() {}});
pending = new Promise(resolve => { release = resolve; });
const timer = pollTimer();
timers = timers.filter(item => item !== timer);
const inFlight = timer.fn();
await flush();
assert.equal(active, 1);
assert(!timers.some(item => item.fn.name === 'poll'), 'No next poll until HTTP completes');
assert.equal(fetches.at(-1).url, '/api/target');
assert.equal(fetches.at(-1).options.method, 'POST');
assert.equal(fetches.at(-1).options.body.toString(), 'target=287');
assert.equal(fetches.at(-1).options.headers['X-Maglev-Command'], '1');
release();
await inFlight;
pending = undefined;
await tick();
assert.equal(fetches.at(-1).url, '/api/status');
assert.equal(peak, 1);
pollTimer();
console.log('PASS 30 Hz scheduling, UART agreement/budget, slow replies, retry backoff, single in-flight request, target POST, duplicate samples');
