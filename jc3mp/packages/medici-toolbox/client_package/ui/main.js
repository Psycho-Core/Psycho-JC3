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

document.querySelectorAll('.tab').forEach(button => {
  button.addEventListener('click', () => {
    document.querySelectorAll('.tab').forEach(tab => tab.classList.remove('active'));
    document.querySelectorAll('.page').forEach(page => page.classList.remove('active'));
    button.classList.add('active');
    byId('page-' + button.dataset.page).classList.add('active');
  });
});

byId('close').addEventListener('click', () => jcmp.CallEvent('toolbox/close'));
byId('heal').addEventListener('click', () => request('toolbox/heal'));
byId('invulnerable').addEventListener('click', () => request('toolbox/toggle-invulnerable'));
byId('spawn-vehicle').addEventListener('click', () => {
  const hash = numberFrom('vehicle-hash');
  if (!Number.isInteger(hash) || hash <= 0 || hash > 0xFFFFFFFF) return report('INVALID VEHICLE HASH');
  request('toolbox/spawn-vehicle', hash);
});
byId('give-weapon').addEventListener('click', () => {
  const hash = numberFrom('weapon-hash');
  const ammo = numberFrom('ammo');
  if (!Number.isInteger(hash) || hash <= 0 || hash > 0xFFFFFFFF) return report('INVALID WEAPON HASH');
  if (!Number.isInteger(ammo) || ammo < 1 || ammo > 9999) return report('AMMO MUST BE 1–9999');
  request('toolbox/give-weapon', hash, ammo);
});
byId('teleport').addEventListener('click', () => {
  const coords = ['x', 'y', 'z'].map(numberFrom);
  if (!coords.every(n => Number.isFinite(n) && Math.abs(n) <= 50000)) return report('CHECK ALL COORDINATES');
  request('toolbox/teleport', ...coords);
});

jcmp.events.Add('toolbox/result', message => report(message));
