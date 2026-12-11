// Private-server sandbox toolbox for JC3:MP. Install only on a password-protected server you control.
// This package does not edit campaign save files or unlock vanilla campaign progression.

const MAX_HASH = 0xFFFFFFFF;
const ACTION_COOLDOWN_MS = 450;
const lastActionAt = new Map();

function reply(player, message) {
  jcmp.network.Invoke(player, 'toolbox/result', String(message).slice(0, 180));
}

function allowed(player) {
  if (!player || typeof player.networkId !== 'number') return false;
  const now = Date.now();
  const previous = lastActionAt.get(player.networkId) || 0;
  if (now - previous < ACTION_COOLDOWN_MS) {
    reply(player, 'Slow down a moment.');
    return false;
  }
  lastActionAt.set(player.networkId, now);
  return true;
}

function validHash(value) {
  return typeof value === 'number' && Number.isInteger(value) && value > 0 && value <= MAX_HASH;
}

function validCoordinate(value) {
  return typeof value === 'number' && Number.isFinite(value) && Math.abs(value) <= 50000;
}

jcmp.network.AddHandler('toolbox/spawn-vehicle', (player, modelHash) => {
  if (!allowed(player)) return;
  if (!validHash(modelHash)) return reply(player, 'Vehicle model hash must be an unsigned 32-bit integer.');

  try {
    const p = player.position;
    const spawnAt = new Vector3f(p.x + 5, p.y, p.z);
    new Vehicle(modelHash, spawnAt, player.rotation);
    reply(player, 'Spawn request sent. Unsupported or DLC-only models may not appear.');
  } catch (error) {
    print('[medici-toolbox] vehicle spawn failed: ' + String(error));
    reply(player, 'Vehicle spawn failed. Check the model hash and server log.');
  }
});

jcmp.network.AddHandler('toolbox/give-weapon', (player, modelHash, ammo) => {
  if (!allowed(player)) return;
  if (!validHash(modelHash)) return reply(player, 'Weapon model hash must be an unsigned 32-bit integer.');
  if (typeof ammo !== 'number' || !Number.isInteger(ammo) || ammo < 1 || ammo > 9999) {
    return reply(player, 'Ammo must be a whole number from 1 to 9999.');
  }

  try {
    player.GiveWeapon(modelHash, ammo, true);
    reply(player, 'Weapon request sent. Unsupported models may be ignored by the game.');
  } catch (error) {
    print('[medici-toolbox] weapon request failed: ' + String(error));
    reply(player, 'Weapon request failed. Check the model hash and server log.');
  }
});

jcmp.network.AddHandler('toolbox/heal', player => {
  if (!allowed(player)) return;
  try {
    player.health = 100;
    reply(player, 'Health set to 100.');
  } catch (error) {
    print('[medici-toolbox] heal failed: ' + String(error));
    reply(player, 'Could not change health on this server build.');
  }
});

jcmp.network.AddHandler('toolbox/toggle-invulnerable', player => {
  if (!allowed(player)) return;
  try {
    player.invulnerable = !player.invulnerable;
    reply(player, 'Invulnerability ' + (player.invulnerable ? 'ON' : 'OFF') + '.');
  } catch (error) {
    print('[medici-toolbox] invulnerability toggle failed: ' + String(error));
    reply(player, 'Could not toggle invulnerability on this server build.');
  }
});

jcmp.network.AddHandler('toolbox/teleport', (player, x, y, z) => {
  if (!allowed(player)) return;
  if (![x, y, z].every(validCoordinate)) {
    return reply(player, 'Coordinates must be finite numbers between -50000 and 50000.');
  }
  try {
    player.position = new Vector3f(x, y, z);
    reply(player, 'Teleport request sent.');
  } catch (error) {
    print('[medici-toolbox] teleport failed: ' + String(error));
    reply(player, 'Teleport failed. Check the coordinates and server log.');
  }
});

const chat = jcmp.events.Call('chat:service')[0];
if (chat && typeof chat.register === 'function') {
  chat.register({
    name: 'toolbox',
    description: 'Open the private-server Medici sandbox toolbox.',
    usage: '/toolbox',
    execute: ({ player }) => {
      jcmp.network.Invoke(player, 'toolbox/open');
      return { ok: true, message: 'Opening the toolbox.' };
    },
  });
  print('[medici-toolbox] loaded; use /toolbox to open.');
} else {
  print('[medici-toolbox] chat service not found; package requires the bundled chat package.');
}
