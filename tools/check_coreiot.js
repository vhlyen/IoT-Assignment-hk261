/*
 * Kiểm tra các Script Filter bằng dữ liệu mẫu trên máy tính.
 * Không gọi CoreIOT, không tạo alarm thật, không gửi thông báo cho ai.
 * Node.js chỉ cần khi muốn chạy lại kiểm tra này; firmware không cần Node.js.
 */
const fs = require('fs');
const path = require('path');
const assert = require('assert');
const scriptDir = path.join(__dirname, '..', 'coreiot', 'scripts');
function load(name) {
  return new Function('msg', 'metadata', 'msgType',
    fs.readFileSync(path.join(scriptDir, name), 'utf8'));
}
const device = load('01_device_a.js');
const valid = load('02_valid_temperature.js');
const hot = load('03_create_alarm.js');
const cool = load('04_clear_alarm.js');
const details = load('05_alarm_details.js');
const metadata = {deviceName: 'Room Sensor A'};
const sample = {temperature: 33, sensorValid: true, sampleAgeMs: 100,
                sampleSeq: 1, sampleSource: 'test'};
assert(device(sample, metadata));
assert(!device(sample, {deviceName: 'Fan Control B'}));
assert(!device(sample, {}));
assert(valid(sample, metadata));
for (const temperature of ['33', null, NaN, Infinity]) {
  assert(!valid(Object.assign({}, sample, {temperature}), metadata));
}
assert(!valid(Object.assign({}, sample, {sensorValid: false}), metadata));
assert(!valid(Object.assign({}, sample, {sampleAgeMs: 15001}), metadata));
assert(!valid(Object.assign({}, sample, {sampleAgeMs: -1}), metadata));
assert(!valid({fanOn: true}, {deviceName: 'Fan Control B'}));
assert(!hot({temperature: 32}, metadata));
assert(hot({temperature: 33}, metadata));
assert(!cool({temperature: 31.5}, metadata));
assert(cool({temperature: 31}, metadata));
assert.deepStrictEqual(details(sample, metadata),
  {temperature: 33, unit: 'C', sampleSource: 'test', sampleSeq: 1});
console.log('PASS: CoreIOT device/validity filters, hot/cool thresholds and alarm details.');
