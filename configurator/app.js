import { DEFAULT_MAP, FILTER, MEDIA, mediaKeys, readPad, sameMap, supportsConfig, writePad } from './device.js';

const $ = id => document.getElementById(id);
const positions = ['Top left', 'Top right', 'Bottom left', 'Bottom right'];
const modifiers = [[1, 'Ctrl'], [2, 'Shift'], [4, 'Alt'], [8, 'Cmd/Win']];
const range = (start, labels) => labels.map((label, i) => [start + i, label]);
const functionKeys = range(0x3a, Array.from({ length: 12 }, (_, i) => 'F' + (i + 1)));
functionKeys.push(...range(0x68, Array.from({ length: 12 }, (_, i) => 'F' + (i + 13))));
const keyGroups = [
  ['Letters', range(4, [...'ABCDEFGHIJKLMNOPQRSTUVWXYZ'])],
  ['Numbers', range(0x1e, [...'1234567890'])],
  ['Editing & punctuation', range(0x28, [
    'Enter', 'Escape', 'Backspace', 'Tab', 'Space', 'Minus', 'Equals', 'Left bracket',
    'Right bracket', 'Backslash', 'Non-US #', 'Semicolon', 'Apostrophe', 'Grave accent',
    'Comma', 'Period', 'Slash', 'Caps Lock',
  ])],
  ['Function keys', functionKeys],
  ['Navigation', range(0x46, [
    'Print Screen', 'Scroll Lock', 'Pause', 'Insert', 'Home', 'Page Up', 'Delete',
    'End', 'Page Down', 'Right arrow', 'Left arrow', 'Down arrow', 'Up arrow',
  ])],
  ['Keypad', range(0x53, ['Num Lock', 'Keypad /', 'Keypad *', 'Keypad −', 'Keypad +',
    'Keypad Enter', ...[...'1234567890'].map(n => 'Keypad ' + n), 'Keypad decimal'])],
  ['Other keys', range(0x64, ['Non-US backslash', 'Menu', 'Power', 'Keypad equals'])],
];
const keyboardNames = new Map(keyGroups.flatMap(([, entries]) => entries));

let selected = 0;
let saved = DEFAULT_MAP.slice();
let draft = saved.slice();
let revision = 0;
let device = null;
let session = 0;
let phase = 'offline';
const supported = window.isSecureContext && Boolean(navigator.hid);

function dirtyAt(index) {
  const i = index * 2;
  return draft[i] !== saved[i] || draft[i + 1] !== saved[i + 1];
}

function announce(message, error = false) {
  $('status').textContent = message;
  $('status').classList.toggle('error', error);
}

function offlineHint() {
  if (!supported) return 'To connect, open this page over HTTPS or localhost in desktop Chrome or Edge.';
  return 'Connect a pad to read its saved keymap.';
}

function reportChanges() {
  const count = positions.filter((_, i) => dirtyAt(i)).length;
  if (count) {
    const noun = count === 1 ? 'key' : 'keys';
    announce(phase === 'ready' ? 'Unsaved changes to ' + count + ' ' + noun + '.' :
      (supported ? 'Draft for ' + count + ' ' + noun + '. Connect a pad to save it.' : offlineHint()));
  } else {
    announce(phase === 'ready' ? 'Showing the keymap stored on your pad.' : offlineHint());
  }
}

// Preserve only edits the user actually made when a pad is (re)connected, or
// when another editor saved newer assignments on the same pad.
function loadSaved(state, keepEdits) {
  const merged = state.map.slice();
  if (keepEdits) {
    positions.forEach((_, i) => {
      if (dirtyAt(i)) merged.set(draft.subarray(i * 2, i * 2 + 2), i * 2);
    });
  }
  saved = state.map;
  draft = merged;
  revision = state.revision;
}

function bindingLabels(index) {
  const mods = draft[index * 2];
  const usage = draft[index * 2 + 1];
  if (!usage) return ['Unassigned'];
  if (mods === MEDIA) return [mediaKeys.get(usage)];
  return [...modifiers.filter(([bit]) => mods & bit).map(([, label]) => label), keyboardNames.get(usage)];
}

const caps = positions.map((position, index) => {
  const button = document.createElement('button');
  button.type = 'button';
  button.className = 'pad-key';
  button.setAttribute('aria-controls', 'fields');
  const number = document.createElement('span');
  number.className = 'key-number';
  number.textContent = '0' + (index + 1);
  const binding = document.createElement('span');
  binding.className = 'key-binding';
  const mods = document.createElement('span');
  mods.className = 'cap-mods';
  const key = document.createElement('span');
  key.className = 'cap-usage';
  binding.append(mods, key);
  button.append(number, binding);
  button.addEventListener('click', () => { selected = index; render(); });
  $('keys').append(button);
  return { button, mods, key };
});

function setOptions(mode) {
  if ($('usage').dataset.mode === mode) return;
  $('usage').dataset.mode = mode;
  const groups = mode === 'media' ? [['Media', mediaKeys]] : keyGroups;
  const nodes = groups.map(([label, keys]) => {
    const group = document.createElement('optgroup');
    group.label = label;
    for (const [code, name] of keys) group.append(new Option(name, String(code)));
    return group;
  });
  $('usage').replaceChildren(...nodes);
}

function render() {
  const busy = phase === 'connecting' || phase === 'saving' || phase === 'closing';
  const online = phase === 'ready' || phase === 'saving';
  const dirty = !sameMap(draft, saved);
  $('connect').disabled = !supported || busy;
  $('connect').textContent = online ? 'Disconnect' : phase === 'connecting' ? 'Connecting…' : 'Connect pad';
  $('connection-state').textContent = online ? 'Connected' : 'Disconnected';
  $('connection-state').classList.toggle('online', online);
  $('save').disabled = phase !== 'ready' || !dirty;
  $('save').textContent = phase === 'saving' ? 'Saving…' : 'Save to pad';
  $('discard').hidden = !dirty;
  $('discard').disabled = busy;
  $('fields').disabled = busy;

  caps.forEach(({ button, mods, key }, i) => {
    const labels = bindingLabels(i);
    const chord = labels.join(' + ');
    const symbols = { Ctrl: 'Ctrl', Shift: '⇧', Alt: 'Alt', 'Cmd/Win': '⌘/⊞' };
    mods.textContent = labels.slice(0, -1).map(label => symbols[label]).join(' ');
    const usage = labels.at(-1);
    key.textContent = usage === 'Unassigned' ? 'Off' : usage;
    key.classList.toggle('long', key.textContent.length > 4);
    button.setAttribute('aria-label', positions[i] + ', ' + chord);
    button.setAttribute('aria-pressed', String(i === selected));
  });
  $('selected-number').textContent = 'Key ' + (selected + 1);
  $('editor-heading').textContent = positions[selected];
  const mods = draft[selected * 2];
  const usage = draft[selected * 2 + 1];
  const mode = !usage ? 'off' : mods === MEDIA ? 'media' : 'keyboard';
  $('action').value = mode;
  $('binding-fields').hidden = mode === 'off';
  $('modifier-fields').hidden = mode !== 'keyboard';
  $('usage-label').textContent = mode === 'media' ? 'Control' : 'Key';
  if (mode !== 'off') {
    setOptions(mode);
    $('usage').value = String(usage);
  }
  document.querySelectorAll('[data-mask]').forEach(button => {
    button.setAttribute('aria-pressed', String(Boolean(mods & Number(button.dataset.mask))));
  });
  const chord = bindingLabels(selected).map(label => {
    const cap = document.createElement('kbd');
    cap.textContent = label;
    return cap;
  });
  $('chord').replaceChildren(...chord);
}

function assign(mods, usage) {
  draft.set([mods, usage], selected * 2);
  render();
  reportChanges();
}

$('action').addEventListener('change', event => {
  switch (event.target.value) {
    case 'keyboard': assign(0, 4); break; // A
    case 'media': assign(MEDIA, 0xcd); break; // play / pause
    case 'off': assign(0, 0); break;
  }
});
$('usage').addEventListener('change', event => assign(draft[selected * 2], Number(event.target.value)));
document.querySelectorAll('[data-mask]').forEach(button => {
  button.addEventListener('click', () => assign(draft[selected * 2] ^ Number(button.dataset.mask), draft[selected * 2 + 1]));
});
$('discard').addEventListener('click', () => {
  draft = saved.slice();
  render();
  reportChanges();
});

function disconnected() {
  ++session; // ignore pending results from the old connection
  device = null;
  phase = 'offline';
  render();
  announce(sameMap(saved, draft) ? 'Pad disconnected.' : 'Pad disconnected. Your unsaved edits are still here.');
}

async function connect() {
  phase = 'connecting';
  const attempt = ++session;
  render();
  announce('Choose your MCmacro04 in the USB device picker.');
  let pad;
  try {
    const devices = await navigator.hid.requestDevice({ filters: [FILTER] });
    if (attempt !== session) return;
    pad = devices.find(supportsConfig);
    if (!pad) {
      phase = 'offline';
      render();
      announce('No compatible pad selected. Plug in a pad with the Melonite firmware and reconnect.');
      return;
    }
    device = pad;
    if (!pad.opened) await pad.open();
    const state = await readPad(pad);
    if (attempt !== session) return;
    loadSaved(state, true);
    phase = 'ready';
    render();
    reportChanges();
  } catch (error) {
    if (attempt !== session) return;
    if (pad?.opened) await pad.close().catch(() => {});
    if (attempt !== session) return;
    device = null;
    phase = 'offline';
    render();
    announce(error.name === 'NotFoundError' ? 'No pad selected.' :
      'Could not connect. ' + error.message, true);
  }
}

$('connect').addEventListener('click', async () => {
  if (phase === 'offline') return connect();
  if (phase !== 'ready') return;
  const attempt = session;
  phase = 'closing';
  render();
  try {
    await device.close();
    if (attempt === session) disconnected();
  } catch (error) {
    if (attempt !== session) return;
    phase = 'ready';
    render();
    announce('Could not close the connection. ' + error.message, true);
  }
});

$('save').addEventListener('click', async () => {
  if (phase !== 'ready' || sameMap(draft, saved)) return;
  const attempt = session;
  const target = device;
  const desired = draft.slice();
  phase = 'saving';
  render();
  announce('Writing the keymap to the pad…');
  try {
    const state = await writePad(target, revision, desired);
    if (attempt !== session) return;
    loadSaved(state, false);
    announce('Saved and verified on your pad.');
  } catch (error) {
    if (attempt !== session) return;
    // A stale revision is refused by the device. Recover the current map and
    // keep this user's edits so another tab's untouched bindings survive.
    const current = await readPad(target).catch(() => null);
    if (attempt !== session) return;
    if (current && sameMap(current.map, desired) && current.status === 0) {
      loadSaved(current, false);
      announce('Saved and verified on your pad.');
    } else if (current && current.revision !== revision) {
      loadSaved(current, true);
      announce('The pad changed in another session. Review your edits and save again.', true);
    } else {
      announce('Save failed. ' + error.message, true);
    }
  } finally {
    if (attempt === session) {
      phase = 'ready';
      render();
    }
  }
});

navigator.hid?.addEventListener('disconnect', event => {
  if (event.device === device) disconnected();
});

render();
announce(offlineHint());
