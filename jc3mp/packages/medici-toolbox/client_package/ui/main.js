const byId = id => document.getElementById(id);
const status = byId('status');

function report(message) {
  status.textContent = String(message).toUpperCase();
}

function numberFrom(id) {
  const raw = byId(id).value.trim();
  if (!raw) return NaN;
  return Number(raw);
}

function request(eventName, ...args) {
  jcmp.network.Invoke(eventName, ...args);
  report('REQUEST SENT · CHECKING SERVER');
}

function validHash(hash) {
  return Number.isInteger(hash) && hash > 0 && hash <= 0xFFFFFFFF;
}

let currentPosition = null;
function renderStatus(json) {
  let snapshot;
  try { snapshot = JSON.parse(json); } catch (_) { return report('STATUS RESPONSE INVALID'); }
  const p = snapshot && snapshot.position;
  if (!p || ![p.x, p.y, p.z].every(Number.isFinite)) return report('STATUS RESPONSE INVALID');
  currentPosition = p;
  byId('player-status').textContent = `Health: ${snapshot.health} · Invulnerable: ${snapshot.invulnerable ? 'yes' : 'no'} · Position: ${p.x.toFixed(1)}, ${p.y.toFixed(1)}, ${p.z.toFixed(1)} · Vehicle hash: ${snapshot.vehicleHash ?? 'none'}`;
}

document.querySelectorAll('.tab').forEach(button => {
  button.addEventListener('click', () => {
    document.querySelectorAll('.tab').forEach(tab => tab.classList.remove('active'));
    document.querySelectorAll('.page').forEach(page => page.classList.remove('active'));
    button.classList.add('active');
    byId('page-' + button.dataset.page).classList.add('active');
  });
});

byId('close').addEventListener('click', () => jcmp.CallEvent('toolbox/close'));
byId('refresh-status').addEventListener('click', () => request('toolbox/get-status'));
byId('use-current-position').addEventListener('click', () => {
  if (!currentPosition) return report('REFRESH STATUS FIRST');
  byId('x').value = currentPosition.x;
  byId('y').value = currentPosition.y;
  byId('z').value = currentPosition.z;
  report('CURRENT POSITION FILLED INTO TELEPORT FIELDS');
});
byId('heal').addEventListener('click', () => request('toolbox/heal'));
byId('invulnerable').addEventListener('click', () => request('toolbox/toggle-invulnerable'));
byId('respawn').addEventListener('click', () => request('toolbox/respawn'));
byId('set-respawn').addEventListener('click', () => request('toolbox/set-respawn'));
byId('set-skin').addEventListener('click', () => request('toolbox/set-skin', byId('skin').value.trim()));
byId('refresh-inventory').addEventListener('click', () => request('toolbox/get-inventory'));
byId('refill-weapons').addEventListener('click', () => request('toolbox/refill-weapons'));
byId('remove-all-weapons').addEventListener('click', () => request('toolbox/remove-all-weapons'));

document.querySelectorAll('[data-preset]').forEach(button => {
  button.addEventListener('click', () => {
    byId(button.dataset.preset).value = button.dataset.value;
    report('SAMPLE HASH FILLED · VERIFY CONTENT SUPPORT');
  });
});

function renderInventory(json) {
  const list = byId('inventory-list');
  list.replaceChildren();
  let rows;
  try { rows = JSON.parse(json); } catch (_) { return report('INVENTORY RESPONSE INVALID'); }
  if (!Array.isArray(rows) || rows.length === 0) {
    const empty = document.createElement('p');
    empty.className = 'hint';
    empty.textContent = 'No weapons reported in your inventory.';
    list.appendChild(empty);
    return;
  }
  rows.forEach(item => {
    const row = document.createElement('div');
    row.className = 'inventory-row';
    const label = document.createElement('span');
    label.textContent = 'HASH ' + item.hash + ' · SLOT ' + item.slot + ' · ' + item.magazineAmmo + '/' + item.reserveAmmo;
    const remove = document.createElement('button');
    remove.className = 'danger small-button';
    remove.textContent = 'REMOVE';
    remove.addEventListener('click', () => request('toolbox/remove-weapon', Number(item.hash)));
    row.append(label, remove);
    list.appendChild(row);
  });
}

byId('spawn-vehicle').addEventListener('click', () => {
  const hash = numberFrom('vehicle-hash');
  if (!validHash(hash)) return report('INVALID VEHICLE HASH');
  request('toolbox/spawn-vehicle', hash);
});
byId('give-weapon').addEventListener('click', () => {
  const hash = numberFrom('weapon-hash');
  const ammo = numberFrom('ammo');
  if (!validHash(hash)) return report('INVALID WEAPON HASH');
  if (!Number.isInteger(ammo) || ammo < 1 || ammo > 9999) return report('AMMO MUST BE 1–9999');
  request('toolbox/give-weapon', hash, ammo);
});
byId('remove-weapon').addEventListener('click', () => {
  const hash = numberFrom('weapon-hash');
  if (!validHash(hash)) return report('INVALID WEAPON HASH');
  request('toolbox/remove-weapon', hash);
});
byId('tune-vehicle').addEventListener('click', () => {
  const color = numberFrom('vehicle-color');
  if (!Number.isInteger(color) || color < 0 || color > 0xFFFFFF) return report('COLOR MUST BE RGB 0–16777215');
  request('toolbox/vehicle-action', 'tune', color, byId('nitro').checked, byId('turbo').checked);
});
byId('repair-vehicle').addEventListener('click', () => request('toolbox/vehicle-action', 'repair'));
byId('respawn-vehicle').addEventListener('click', () => request('toolbox/vehicle-action', 'respawn'));
byId('enter-vehicle').addEventListener('click', () => request('toolbox/vehicle-action', 'enter'));
byId('bring-vehicle').addEventListener('click', () => request('toolbox/vehicle-action', 'bring'));
byId('destroy-vehicle').addEventListener('click', () => request('toolbox/vehicle-action', 'destroy'));
byId('set-vehicle-speed').addEventListener('click', () => {
  const speed = numberFrom('vehicle-speed');
  if (!Number.isInteger(speed) || speed < 50 || speed > 500) return report('SPEED MUST BE 50–500 KM/H');
  request('toolbox/vehicle-action', 'speed', speed);
});
byId('spawn-object').addEventListener('click', () => request('toolbox/spawn-object', byId('object-model').value.trim()));
byId('apply-force').addEventListener('click', () => {
  const force = ['force-x', 'force-y', 'force-z', 'force-dt'].map(numberFrom);
  if (!force.every(Number.isFinite) || Math.abs(force[0]) > 2500 || Math.abs(force[1]) > 2500 || Math.abs(force[2]) > 2500 || force[3] < 0 || force[3] > 2) return report('CHECK FORCE VALUES');
  request('toolbox/force-last-object', ...force);
});
byId('clear-objects').addEventListener('click', () => request('toolbox/clear-objects'));
byId('teleport').addEventListener('click', () => {
  const coords = ['x', 'y', 'z'].map(numberFrom);
  if (!coords.every(n => Number.isFinite(n) && Math.abs(n) <= 50000)) return report('CHECK ALL COORDINATES');
  request('toolbox/teleport', ...coords);
});

jcmp.events.Add('toolbox/result', message => report(message));
jcmp.events.Add('toolbox/inventory', inventoryJson => renderInventory(inventoryJson));
jcmp.events.Add('toolbox/status', statusJson => renderStatus(statusJson));
