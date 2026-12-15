import test from 'node:test';
import assert from 'node:assert/strict';
import { DEFAULT_MAP, readPad, supportsConfig, writePad } from '../configurator/device.js';

const map = Uint8Array.of(8, 6, 10, 0x1d, 0x80, 0xe9, 0, 0);
function reply(status, revision, bytes = map) {
  return new DataView(Uint8Array.of(3, 0x4d, 1, status, revision, ...bytes).buffer);
}

test('feature access selects the vendor collection on the matching MCmacro', () => {
  const device = { vendorId: 0x1209, productId: 0xec00, collections: [] };
  assert.equal(supportsConfig(device), false);
  device.collections.push({ usagePage: 0xff4d, usage: 1, featureReports: [{ reportId: 3 }] });
  assert.equal(supportsConfig(device), true);
});

test('save sends all four assignments and verifies the flash result after busy clears', async () => {
  const replies = [reply(1, 9, DEFAULT_MAP), reply(0, 10)];
  const device = {
    async sendFeatureReport(id, payload) {
      assert.equal(id, 3);
      assert.deepEqual(payload, Uint8Array.of(0x4d, 1, 0, 9, ...map));
    },
    async receiveFeatureReport(id) { assert.equal(id, 3); return replies.shift(); },
  };
  assert.deepEqual((await writePad(device, 9, map)).map, map);
  assert.equal(replies.length, 0);
});

test('accepts a platform-stripped report, rejects incorrect IDs, sizes and versions', async () => {
  const raw = new Uint8Array(reply(0, 2).buffer);
  const read = view => readPad({ receiveFeatureReport: async () => view });
  const decoded = await read(new DataView(raw.buffer, 1));
  assert.equal(decoded.revision, 2);
  assert.deepEqual(decoded.map, map);
  await assert.rejects(read(new DataView(raw.buffer, 2)));
  raw[0] = 1;
  await assert.rejects(read(new DataView(raw.buffer)));
  raw[0] = 3;
  raw[2] = 2;
  await assert.rejects(read(new DataView(raw.buffer)));
});

test('a write error or differing read-back never reports a successful save', async () => {
  for (const response of [reply(2, 0), reply(3, 0), reply(0, 1, DEFAULT_MAP)]) {
    const device = { sendFeatureReport: async () => {}, receiveFeatureReport: async () => response };
    await assert.rejects(writePad(device, 0, map));
  }
});
