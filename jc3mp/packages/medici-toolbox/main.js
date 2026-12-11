// Private-server sandbox toolbox for JC3:MP. Install only on a password-protected server you control.
// This package does not edit campaign save files or unlock vanilla campaign progression.

const MAX_HASH = 0xFFFFFFFF;
const MAX_COORDINATE = 50000;
const ACTION_COOLDOWN_MS = 450;
const MAX_TOOLBOX_OBJECTS = 25;
const lastActionAt = new Map();
const lastVehicleByPlayer = new Map();
const objectsByPlayer = new Map();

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
  return typeof value === 'number' && Number.isFinite(value) && Math.abs(value) <= MAX_COORDINATE;
}

function validModelName(value) {
  return typeof value === 'string' && /^[a-zA-Z0-9_-]{1,80}$/.test(value);
}

function lastVehicle(player) {
  const vehicle = lastVehicleByPlayer.get(player.networkId);
  if (!vehicle || vehicle.destroyed) {
    lastVehicleByPlayer.delete(player.networkId);
    return null;
  }
  return vehicle;
}

jcmp.network.AddHandler('toolbox/spawn-vehicle', (player, modelHash) => {
  if (!allowed(player)) return;
  if (!validHash(modelHash)) return reply(player, 'Vehicle model hash must be an unsigned 32-bit integer.');
  try {
    const p = player.position;
    const vehicle = new Vehicle(modelHash, new Vector3f(p.x + 5, p.y, p.z), player.rotation);
    lastVehicleByPlayer.set(player.networkId, vehicle);
    reply(player, 'Spawn request sent. Unsupported or DLC-only models may not appear.');
  } catch (error) {
    print('[medici-toolbox] vehicle spawn failed: ' + String(error));
    reply(player, 'Vehicle spawn failed. Check the model hash and server log.');
  }
});

jcmp.network.AddHandler('toolbox/vehicle-action', (player, action, primaryColor, nitro, turboJump) => {
  if (!allowed(player)) return;
  const vehicle = lastVehicle(player);
  if (!vehicle) return reply(player, 'Spawn a toolbox vehicle first.');
  try {
    if (action === 'repair') {
      vehicle.Repair();
      return reply(player, 'Last toolbox vehicle repaired.');
    }
    if (action === 'destroy') {
      vehicle.Destroy();
      lastVehicleByPlayer.delete(player.networkId);
      return reply(player, 'Last toolbox vehicle removed.');
    }
    if (action === 'respawn') {
      vehicle.Respawn();
      return reply(player, 'Last toolbox vehicle respawned at its original spawn point.');
    }
    if (action === 'enter') {
      vehicle.SetOccupant(0, player);
      return reply(player, 'Entering the last toolbox vehicle.');
    }
    if (action === 'bring') {
      const p = player.position;
      vehicle.position = new Vector3f(p.x + 5, p.y, p.z);
      return reply(player, 'Last toolbox vehicle moved beside you.');
    }
    if (action === 'speed') {
      if (!Number.isInteger(primaryColor) || primaryColor < 50 || primaryColor > 500) {
        return reply(player, 'Top speed must be a whole number from 50 to 500 km/h.');
      }
      if (!vehicle.handling || !vehicle.handling.car) return reply(player, 'This vehicle does not expose car handling.');
      vehicle.handling.car.topSpeedKph = primaryColor;
      vehicle.handling.Apply();
      return reply(player, 'Top speed applied to the last toolbox vehicle.');
    }
    if (action !== 'tune') return reply(player, 'Unknown vehicle action.');
    if (!Number.isInteger(primaryColor) || primaryColor < 0 || primaryColor > 0xFFFFFF) {
      return reply(player, 'Color must be a 24-bit RGB integer.');
    }
    if (typeof nitro !== 'boolean' || typeof turboJump !== 'boolean') {
      return reply(player, 'Invalid vehicle options.');
    }
    vehicle.primaryColor = primaryColor;
    vehicle.nitroEnabled = nitro;
    vehicle.turboJumpEnabled = turboJump;
    reply(player, 'Last toolbox vehicle updated.');
  } catch (error) {
    print('[medici-toolbox] vehicle action failed: ' + String(error));
    reply(player, 'Vehicle action failed on this server build.');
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

jcmp.network.AddHandler('toolbox/remove-weapon', (player, modelHash) => {
  if (!allowed(player)) return;
  if (!validHash(modelHash)) return reply(player, 'Weapon model hash must be an unsigned 32-bit integer.');
  try {
    const removed = player.RemoveWeapon(modelHash);
    reply(player, removed ? 'Weapon removed.' : 'That weapon was not in your inventory.');
  } catch (error) {
    print('[medici-toolbox] remove weapon failed: ' + String(error));
    reply(player, 'Could not remove that weapon on this server build.');
  }
});

jcmp.network.AddHandler('toolbox/get-inventory', player => {
  if (!allowed(player)) return;
  try {
    const weapons = Array.isArray(player.weapons) ? player.weapons : [];
    const snapshot = weapons.slice(0, 32).map(weapon => ({
      hash: weapon.modelHash,
      magazineAmmo: weapon.magazineAmmo,
      reserveAmmo: weapon.reserveAmmo,
      slot: weapon.slotIndex,
    }));
    jcmp.network.Invoke(player, 'toolbox/inventory', JSON.stringify(snapshot));
    reply(player, 'Inventory refreshed.');
  } catch (error) {
    print('[medici-toolbox] inventory read failed: ' + String(error));
    reply(player, 'Could not read inventory on this server build.');
  }
});

jcmp.network.AddHandler('toolbox/refill-weapons', player => {
  if (!allowed(player)) return;
  try {
    const weapons = Array.isArray(player.weapons) ? player.weapons.slice(0, 32) : [];
    let count = 0;
    for (const weapon of weapons) {
      weapon.magazineAmmo = 999;
      weapon.reserveAmmo = 9999;
      count += 1;
    }
    reply(player, 'Refilled ammo for ' + count + ' weapon(s).');
  } catch (error) {
    print('[medici-toolbox] ammo refill failed: ' + String(error));
    reply(player, 'Ammo refill failed on this server build.');
  }
});

jcmp.network.AddHandler('toolbox/remove-all-weapons', player => {
  if (!allowed(player)) return;
  try {
    const hashes = Array.isArray(player.weapons) ? player.weapons.slice(0, 32).map(weapon => weapon.modelHash) : [];
    let count = 0;
    for (const hash of hashes) if (validHash(hash) && player.RemoveWeapon(hash)) count += 1;
    reply(player, 'Removed ' + count + ' weapon(s).');
  } catch (error) {
    print('[medici-toolbox] remove-all failed: ' + String(error));
    reply(player, 'Could not clear weapons on this server build.');
  }
});

jcmp.network.AddHandler('toolbox/get-status', player => {
  if (!allowed(player)) return;
  try {
    const p = player.position;
    const vehicle = player.vehicle;
    const snapshot = {
      health: player.health,
      invulnerable: player.invulnerable,
      position: { x: p.x, y: p.y, z: p.z },
      vehicleHash: vehicle ? vehicle.modelHash : null,
    };
    jcmp.network.Invoke(player, 'toolbox/status', JSON.stringify(snapshot));
    reply(player, 'Player status refreshed.');
  } catch (error) {
    print('[medici-toolbox] status read failed: ' + String(error));
    reply(player, 'Could not read status on this server build.');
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

jcmp.network.AddHandler('toolbox/set-respawn', player => {
  if (!allowed(player)) return;
  try {
    const p = player.position;
    player.respawnPosition = new Vector3f(p.x, p.y, p.z);
    reply(player, 'Respawn point set to your current position.');
  } catch (error) {
    print('[medici-toolbox] set respawn point failed: ' + String(error));
    reply(player, 'Could not set the respawn point on this server build.');
  }
});

jcmp.network.AddHandler('toolbox/respawn', player => {
  if (!allowed(player)) return;
  try {
    player.Respawn();
    reply(player, 'Respawn requested at your respawn point.');
  } catch (error) {
    print('[medici-toolbox] respawn failed: ' + String(error));
    reply(player, 'Respawn failed on this server build.');
  }
});

jcmp.network.AddHandler('toolbox/set-skin', (player, skin) => {
  if (!allowed(player)) return;
  if (typeof skin !== 'string' || !/^[a-zA-Z0-9_-]{1,64}$/.test(skin)) {
    return reply(player, 'Skin name must contain only letters, numbers, _ or - (max 64).');
  }
  try {
    player.skin = skin;
    reply(player, 'Skin request sent. Use an exact model name supported by your game.');
  } catch (error) {
    print('[medici-toolbox] skin change failed: ' + String(error));
    reply(player, 'Could not change skin on this server build.');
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

jcmp.network.AddHandler('toolbox/spawn-object', (player, model) => {
  if (!allowed(player)) return;
  if (!validModelName(model)) return reply(player, 'Object model must be 1–80 letters, numbers, _ or -.');
  try {
    const p = player.position;
    const object = new GameObject(model, new Vector3f(p.x + 2, p.y, p.z), player.rotation);
    const objects = objectsByPlayer.get(player.networkId) || [];
    objects.push(object);
    while (objects.length > MAX_TOOLBOX_OBJECTS) {
      const oldest = objects.shift();
      try { oldest.Destroy(); } catch (_) { }
    }
    objectsByPlayer.set(player.networkId, objects);
    reply(player, 'Object spawn request sent. Unknown model names may not appear.');
  } catch (error) {
    print('[medici-toolbox] object spawn failed: ' + String(error));
    reply(player, 'Object spawn failed. Check the model name and server log.');
  }
});

jcmp.network.AddHandler('toolbox/force-last-object', (player, x, y, z, dt) => {
  if (!allowed(player)) return;
  const objects = objectsByPlayer.get(player.networkId) || [];
  const object = objects.length ? objects[objects.length - 1] : null;
  if (!object) return reply(player, 'Spawn a toolbox object first.');
  if (![x, y, z].every(value => typeof value === 'number' && Number.isFinite(value) && Math.abs(value) <= 2500)) {
    return reply(player, 'Force vector values must be between -2500 and 2500.');
  }
  if (typeof dt !== 'number' || !Number.isFinite(dt) || dt < 0 || dt > 2) {
    return reply(player, 'Force duration must be from 0 to 2 seconds.');
  }
  try {
    object.ApplyForce(new Vector3f(x, y, z), dt);
    reply(player, 'Force applied to your last toolbox object.');
  } catch (error) {
    print('[medici-toolbox] object force failed: ' + String(error));
    reply(player, 'Could not apply force to this object on this server build.');
  }
});

jcmp.network.AddHandler('toolbox/clear-objects', player => {
  if (!allowed(player)) return;
  const objects = objectsByPlayer.get(player.networkId) || [];
  let removed = 0;
  for (const object of objects) {
    try { object.Destroy(); removed += 1; } catch (_) { }
  }
  objectsByPlayer.delete(player.networkId);
  reply(player, 'Removed ' + removed + ' toolbox object(s).');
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
