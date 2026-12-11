const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const packageRoot = path.resolve(__dirname, '../packages/medici-toolbox');
const handlers = new Map();
const outgoing = [];
const spawnedVehicles = [];
let registeredCommand;

const chat = {
  register(command) { registeredCommand = command; },
};

const context = {
  Date,
  Map,
  Number,
  String,
  Math,
  print() {},
  Vector3f: class Vector3f {
    constructor(x, y, z) { Object.assign(this, { x, y, z }); }
  },
  Vehicle: class Vehicle {
    constructor(hash, position, rotation) {
      spawnedVehicles.push({ hash, position, rotation });
    }
  },
  jcmp: {
    events: { Call(name) { return name === 'chat:service' ? [chat] : []; } },
    network: {
      AddHandler(name, handler) { handlers.set(name, handler); },
      Invoke(player, name, ...args) { outgoing.push({ player, name, args }); },
    },
  },
};

const source = fs.readFileSync(path.join(packageRoot, 'main.js'), 'utf8');
vm.runInNewContext(source, context, { filename: 'medici-toolbox/main.js' });
assert.ok(registeredCommand, 'registers /toolbox with chat');
assert.equal(registeredCommand.name, 'toolbox');

const player = (id = 1) => ({
  networkId: id,
  position: { x: 10, y: 20, z: 30 },
  rotation: { x: 0, y: 0, z: 0 },
  health: 55,
  invulnerable: false,
  GiveWeapon(hash, ammo, equip) { this.weapon = { hash, ammo, equip }; },
});

const alice = player(1);
registeredCommand.execute({ player: alice });
assert.equal(outgoing.at(-1).name, 'toolbox/open', 'chat command asks the client to open UI');

handlers.get('toolbox/spawn-vehicle')(alice, 28454791);
assert.equal(spawnedVehicles.length, 1);
assert.equal(spawnedVehicles[0].hash, 28454791);
assert.equal(spawnedVehicles[0].position.x, 15);

const invalidHashPlayer = player(2);
handlers.get('toolbox/spawn-vehicle')(invalidHashPlayer, -1);
assert.equal(spawnedVehicles.length, 1, 'rejects invalid vehicle hashes');
assert.match(outgoing.at(-1).args[0], /unsigned 32-bit/);

const weaponPlayer = player(3);
handlers.get('toolbox/give-weapon')(weaponPlayer, 2307691279, 120);
assert.deepEqual(weaponPlayer.weapon, { hash: 2307691279, ammo: 120, equip: true });

const healPlayer = player(4);
handlers.get('toolbox/heal')(healPlayer);
assert.equal(healPlayer.health, 100);

const invulnerablePlayer = player(5);
handlers.get('toolbox/toggle-invulnerable')(invulnerablePlayer);
assert.equal(invulnerablePlayer.invulnerable, true);

const teleportPlayer = player(6);
handlers.get('toolbox/teleport')(teleportPlayer, 1, 2, 3);
assert.equal(teleportPlayer.position.x, 1);
assert.equal(teleportPlayer.position.y, 2);
assert.equal(teleportPlayer.position.z, 3);

const badTeleportPlayer = player(7);
handlers.get('toolbox/teleport')(badTeleportPlayer, 1, Infinity, 3);
assert.deepEqual(badTeleportPlayer.position, { x: 10, y: 20, z: 30 }, 'rejects invalid coordinates');

const throttledPlayer = player(8);
handlers.get('toolbox/heal')(throttledPlayer);
const before = outgoing.length;
handlers.get('toolbox/heal')(throttledPlayer);
assert.equal(outgoing.length, before + 1, 'throttled request only produces a rejection response');
assert.match(outgoing.at(-1).args[0], /Slow down/);

console.log('Medici Toolbox smoke tests passed.');
