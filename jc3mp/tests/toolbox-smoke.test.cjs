const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const packageRoot = path.resolve(__dirname, '../packages/medici-toolbox');
const handlers = new Map();
const outgoing = [];
const spawnedVehicles = [];
const spawnedObjects = [];
let registeredCommand;
let now = 1000;

const chat = { register(command) { registeredCommand = command; } };

const context = {
  Date: { now: () => now },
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
      Object.assign(this, { hash, position, rotation, destroyed: false });
      this.handling = { car: { topSpeedKph: 200 }, Apply: () => { this.handlingApplied = true; } };
      this.Repair = () => { this.repaired = true; };
      this.Respawn = () => { this.respawned = true; };
      this.SetOccupant = (seat, player) => { this.occupant = { seat, player }; };
      this.Destroy = () => { this.destroyed = true; };
      spawnedVehicles.push(this);
    }
  },
  GameObject: class GameObject {
    constructor(model, position, rotation) {
      Object.assign(this, { model, position, rotation, destroyed: false });
      this.Destroy = () => { this.destroyed = true; };
      this.ApplyForce = (direction, dt) => { this.force = { direction, dt }; };
      spawnedObjects.push(this);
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
  respawnPosition: { x: 0, y: 0, z: 0 },
  weapons: [],
  GiveWeapon(hash, ammo, equip) {
    this.weapon = { hash, ammo, equip };
    this.weapons.push({ modelHash: hash, magazineAmmo: 30, reserveAmmo: ammo, slotIndex: 1 });
  },
  RemoveWeapon(hash) {
    this.removedHash = hash;
    const before = this.weapons.length;
    this.weapons = this.weapons.filter(item => item.modelHash !== hash);
    return this.weapons.length < before;
  },
  Respawn() { this.respawned = true; },
  get vehicle() { return this.currentVehicle || null; },
});

const alice = player(1);
registeredCommand.execute({ player: alice });
assert.equal(outgoing.at(-1).name, 'toolbox/open', 'chat command asks the client to open UI');

handlers.get('toolbox/spawn-vehicle')(alice, 28454791);
assert.equal(spawnedVehicles.length, 1);
assert.equal(spawnedVehicles[0].hash, 28454791);
assert.equal(spawnedVehicles[0].position.x, 15);
now += 1000;
handlers.get('toolbox/vehicle-action')(alice, 'tune', 0x123456, true, false);
assert.equal(spawnedVehicles[0].primaryColor, 0x123456);
assert.equal(spawnedVehicles[0].nitroEnabled, true);
assert.equal(spawnedVehicles[0].turboJumpEnabled, false);
now += 1000;
handlers.get('toolbox/vehicle-action')(alice, 'speed', 350);
assert.equal(spawnedVehicles[0].handling.car.topSpeedKph, 350);
assert.equal(spawnedVehicles[0].handlingApplied, true);
now += 1000;
handlers.get('toolbox/vehicle-action')(alice, 'enter');
assert.equal(spawnedVehicles[0].occupant.seat, 0);
assert.equal(spawnedVehicles[0].occupant.player, alice);
now += 1000;
spawnedVehicles[0].position = { x: 0, y: 0, z: 0 };
handlers.get('toolbox/vehicle-action')(alice, 'bring');
assert.equal(spawnedVehicles[0].position.x, 15);
now += 1000;
handlers.get('toolbox/vehicle-action')(alice, 'respawn');
assert.equal(spawnedVehicles[0].respawned, true);
now += 1000;
handlers.get('toolbox/vehicle-action')(alice, 'repair');
assert.equal(spawnedVehicles[0].repaired, true);
now += 1000;
handlers.get('toolbox/vehicle-action')(alice, 'destroy');
assert.equal(spawnedVehicles[0].destroyed, true);

const invalidHashPlayer = player(2);
now += 1000;
handlers.get('toolbox/spawn-vehicle')(invalidHashPlayer, -1);
assert.equal(spawnedVehicles.length, 1, 'rejects invalid vehicle hashes');
assert.match(outgoing.at(-1).args[0], /unsigned 32-bit/);

const weaponPlayer = player(3);
now += 1000;
handlers.get('toolbox/give-weapon')(weaponPlayer, 2307691279, 120);
assert.deepEqual(weaponPlayer.weapon, { hash: 2307691279, ammo: 120, equip: true });
now += 1000;
handlers.get('toolbox/get-inventory')(weaponPlayer);
const inventoryMessage = outgoing.findLast(item => item.name === 'toolbox/inventory');
assert.equal(JSON.parse(inventoryMessage.args[0])[0].hash, 2307691279);
now += 1000;
handlers.get('toolbox/refill-weapons')(weaponPlayer);
assert.equal(weaponPlayer.weapons[0].magazineAmmo, 999);
assert.equal(weaponPlayer.weapons[0].reserveAmmo, 9999);
now += 1000;
handlers.get('toolbox/remove-weapon')(weaponPlayer, 2307691279);
assert.equal(weaponPlayer.removedHash, 2307691279);
weaponPlayer.GiveWeapon(12345, 60, true);
now += 1000;
handlers.get('toolbox/remove-all-weapons')(weaponPlayer);
assert.equal(weaponPlayer.weapons.length, 0);

const healPlayer = player(4);
now += 1000;
handlers.get('toolbox/get-status')(healPlayer);
const statusMessage = outgoing.findLast(item => item.name === 'toolbox/status');
const statusSnapshot = JSON.parse(statusMessage.args[0]);
assert.deepEqual(statusSnapshot.position, { x: 10, y: 20, z: 30 });
assert.equal(statusSnapshot.health, 55);
assert.equal(statusSnapshot.invulnerable, false);
now += 1000;
handlers.get('toolbox/heal')(healPlayer);
assert.equal(healPlayer.health, 100);

const invulnerablePlayer = player(5);
now += 1000;
handlers.get('toolbox/toggle-invulnerable')(invulnerablePlayer);
assert.equal(invulnerablePlayer.invulnerable, true);
now += 1000;
handlers.get('toolbox/respawn')(invulnerablePlayer);
assert.equal(invulnerablePlayer.respawned, true);
now += 1000;
handlers.get('toolbox/set-respawn')(invulnerablePlayer);
assert.equal(invulnerablePlayer.respawnPosition.x, 10);
now += 1000;
handlers.get('toolbox/set-skin')(invulnerablePlayer, 'rebel_skin_01');
assert.equal(invulnerablePlayer.skin, 'rebel_skin_01');

const teleportPlayer = player(6);
now += 1000;
handlers.get('toolbox/teleport')(teleportPlayer, 1, 2, 3);
assert.equal(teleportPlayer.position.x, 1);
assert.equal(teleportPlayer.position.y, 2);
assert.equal(teleportPlayer.position.z, 3);

const badTeleportPlayer = player(7);
now += 1000;
handlers.get('toolbox/teleport')(badTeleportPlayer, 1, Infinity, 3);
assert.deepEqual(badTeleportPlayer.position, { x: 10, y: 20, z: 30 }, 'rejects invalid coordinates');

const objectPlayer = player(8);
now += 1000;
handlers.get('toolbox/spawn-object')(objectPlayer, 'glowstick_yellow');
assert.equal(spawnedObjects.length, 1);
assert.equal(spawnedObjects[0].model, 'glowstick_yellow');
now += 1000;
handlers.get('toolbox/force-last-object')(objectPlayer, 1, 2, 3, 0.5);
assert.equal(spawnedObjects[0].force.direction.y, 2);
assert.equal(spawnedObjects[0].force.dt, 0.5);
now += 1000;
handlers.get('toolbox/clear-objects')(objectPlayer);
assert.equal(spawnedObjects[0].destroyed, true);

const throttledPlayer = player(9);
now += 1000;
handlers.get('toolbox/heal')(throttledPlayer);
const before = outgoing.length;
handlers.get('toolbox/heal')(throttledPlayer);
assert.equal(outgoing.length, before + 1, 'throttled request only produces a rejection response');
assert.match(outgoing.at(-1).args[0], /Slow down/);

console.log('Medici Toolbox smoke tests passed.');
