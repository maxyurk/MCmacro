// Matches interface 1 of the Melonite MCmacro04 firmware. The OS owns the
// separate keyboard interface; the page only exchanges configuration reports.
export const FILTER = { vendorId: 0x1209, productId: 0xec00, usagePage: 0xff4d, usage: 1 };
export const REPORT_ID = 3;
const SIGNATURE = 0x4d;
const VERSION = 1;
const PAYLOAD_SIZE = 12;
export const MEDIA = 0x80;
export const DEFAULT_MAP = Uint8Array.of(1, 0x19, 1, 0x06, 1, 0x1d, 1, 0x1c);

export const mediaKeys = new Map([
  [0xcd, 'Play / pause'], [0xb5, 'Next track'], [0xb6, 'Previous track'], [0xb7, 'Stop'],
  [0xe2, 'Mute'], [0xe9, 'Volume up'], [0xea, 'Volume down'],
]);

export function supportsConfig(device) {
  return device.vendorId === FILTER.vendorId && device.productId === FILTER.productId &&
    device.collections.some(collection => collection.usagePage === FILTER.usagePage &&
      collection.usage === FILTER.usage &&
      collection.featureReports?.some(report => report.reportId === REPORT_ID));
}

function validMap(bytes) {
  if (bytes.length !== 8) return false;
  for (let i = 0; i < bytes.length; i += 2) {
    const mods = bytes[i];
    const usage = bytes[i + 1];
    if (mods === MEDIA) {
      if (!mediaKeys.has(usage)) return false;
    } else if (mods > 15 || (usage === 0 ? mods !== 0 : usage < 4 || usage > 0x73)) {
      return false;
    }
  }
  return true;
}

export function sameMap(a, b) {
  return a.length === b.length && a.every((byte, i) => byte === b[i]);
}

function decodeReport(view) {
  // Numbered HID feature reports can be returned with the ID prefixed or
  // already stripped by the platform. sendFeatureReport takes the ID separately.
  const bytes = new Uint8Array(view.buffer, view.byteOffset, view.byteLength);
  const prefixed = bytes.length === PAYLOAD_SIZE + 1 && bytes[0] === REPORT_ID;
  const payload = prefixed ? bytes.subarray(1) : bytes;
  if (payload.length !== PAYLOAD_SIZE || payload[0] !== SIGNATURE || payload[1] !== VERSION) {
    throw new Error('This pad needs firmware compatible with this editor.');
  }
  const map = payload.slice(4);
  if (payload[2] > 3 || !validMap(map)) throw new Error('The pad returned an invalid keymap.');
  return { status: payload[2], revision: payload[3], map };
}

export async function readPad(device) {
  const deadline = performance.now() + 3000;
  do {
    const state = decodeReport(await device.receiveFeatureReport(REPORT_ID));
    if (state.status !== 1) return state;
    await new Promise(resolve => setTimeout(resolve, 20));
  } while (performance.now() < deadline);
  throw new Error('The pad is still saving. Reconnect to read its keymap.');
}

export async function writePad(device, revision, map) {
  if (!validMap(map)) throw new Error('Choose a valid assignment for every key.');
  const payload = Uint8Array.of(SIGNATURE, VERSION, 0, revision, ...map);
  await device.sendFeatureReport(REPORT_ID, payload);
  const state = await readPad(device);
  if (state.status === 2) throw new Error('The firmware rejected an assignment.');
  if (state.status === 3) throw new Error('The pad could not write its flash memory. Try saving again.');
  if (!sameMap(state.map, map)) throw new Error('The saved keymap did not match. Review your edits and retry.');
  return state;
}
