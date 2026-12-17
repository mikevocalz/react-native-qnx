// scripts/lib/power-plug.mjs against local mock Shelly and Kasa plugs.
import assert from 'node:assert/strict';
import http from 'node:http';
import net from 'node:net';
import { kasaDecrypt, kasaEncrypt, parsePlug, setPlug } from '../../scripts/lib/power-plug.mjs';

assert.deepEqual(parsePlug('shelly:192.168.2.50'), { kind: 'shelly', host: '192.168.2.50' });
assert.deepEqual(parsePlug('kasa:10.0.0.7:9999'), { kind: 'kasa', host: '10.0.0.7:9999' });
assert.throws(() => parsePlug('tasmota:1.2.3.4'), /shelly:<ip> or kasa:<ip>/);
assert.throws(() => parsePlug('shelly:1.2.3.4/x'), /--plug/);
assert.equal(kasaDecrypt(kasaEncrypt('{"a":1}').subarray(4)), '{"a":1}');

/** A mock Shelly of the given generation; records request paths.
 * @param {number} gen @returns {Promise<{host: string, paths: string[], close: () => void}>} */
async function mockShelly(gen) {
  /** @type {string[]} */
  const paths = [];
  let on = true;
  const server = http.createServer((request, response) => {
    const url = new URL(String(request.url), 'http://mock');
    paths.push(url.pathname + url.search);
    /** @type {unknown} */
    let body;
    if (url.pathname === '/shelly') body = gen >= 2 ? { gen } : { type: 'SHSW-1' };
    else if (gen >= 2 && url.pathname === '/rpc/Switch.Set') {
      const was = on;
      on = url.searchParams.get('on') === 'true';
      body = { was_on: was };
    } else if (gen >= 2 && url.pathname === '/rpc/Switch.GetStatus') body = { id: 0, output: on };
    else if (gen === 1 && url.pathname === '/relay/0') {
      on = url.searchParams.get('turn') === 'on';
      body = { ison: on };
    }
    response.writeHead(body === undefined ? 404 : 200, { 'content-type': 'application/json' });
    response.end(JSON.stringify(body ?? {}));
  });
  await new Promise((resolve) => server.listen(0, '127.0.0.1', () => resolve(undefined)));
  const address = /** @type {net.AddressInfo} */ (server.address());
  return { host: `127.0.0.1:${address.port}`, paths, close: () => server.close() };
}

const gen1 = await mockShelly(1);
try {
  const plug = parsePlug(`shelly:${gen1.host}`);
  assert.match(await setPlug(plug, false), /gen1 .* turn=off/);
  assert.match(await setPlug(plug, true), /turn=on/);
  assert.deepEqual(
    gen1.paths.filter((p) => p.startsWith('/relay')),
    ['/relay/0?turn=off', '/relay/0?turn=on']
  );
} finally {
  gen1.close();
}

const gen2 = await mockShelly(2);
try {
  const plug = parsePlug(`shelly:${gen2.host}`);
  assert.match(await setPlug(plug, false), /gen2 .* on=false/);
  assert.match(await setPlug(plug, true), /on=true/);
  assert.deepEqual(
    gen2.paths.filter((p) => p.startsWith('/rpc/Switch.Set')),
    ['/rpc/Switch.Set?id=0&on=false', '/rpc/Switch.Set?id=0&on=true']
  );
  assert.equal(gen2.paths.filter((p) => p.startsWith('/relay')).length, 0);
} finally {
  gen2.close();
}

// A mock Kasa plug speaking the XOR protocol on a local port.
/** @type {unknown[]} */
const kasaCommands = [];
const kasaServer = net.createServer((socket) => {
  let data = Buffer.alloc(0);
  socket.on('data', (/** @type {Buffer} */ chunk) => {
    data = Buffer.concat([data, chunk]);
    if (data.length < 4 || data.length < 4 + data.readUInt32BE(0)) return;
    const command = JSON.parse(kasaDecrypt(data.subarray(4)));
    kasaCommands.push(command);
    socket.end(kasaEncrypt(JSON.stringify({ system: { set_relay_state: { err_code: 0 } } })));
  });
});
await new Promise((resolve) => kasaServer.listen(0, '127.0.0.1', () => resolve(undefined)));
try {
  const port = /** @type {net.AddressInfo} */ (kasaServer.address()).port;
  const plug = parsePlug(`kasa:127.0.0.1:${port}`);
  assert.match(await setPlug(plug, false, { cli: null }), /kasa tcp .* 0$/);
  assert.match(await setPlug(plug, true, { cli: null }), /kasa tcp .* 1$/);
  assert.deepEqual(kasaCommands, [
    { system: { set_relay_state: { state: 0 } } },
    { system: { set_relay_state: { state: 1 } } },
  ]);
} finally {
  kasaServer.close();
}

// A plug that does not confirm the switch is an error, not a silent pass.
await assert.rejects(setPlug(parsePlug('shelly:127.0.0.1:1'), false));

console.log('power-plug.test.mjs passed');
