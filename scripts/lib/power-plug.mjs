// Switches a smart plug for scripts/pi400-cold-boot-capture.mjs --plug, so the
// Pi 400 can be power-cycled without anyone at the cable.
//
//   shelly:<host>  Shelly relay. Gen2+ devices answer /shelly with "gen" >= 2 and
//                  take /rpc/Switch.Set?id=0&on=true|false; Gen1 devices take
//                  /relay/0?turn=on|off.
//   kasa:<host>    TP-Link Kasa plug. Uses the python-kasa `kasa` CLI when it is
//                  on PATH, else the plug's local protocol on TCP 9999 (JSON
//                  XOR-encrypted with autokey 171, 4-byte big-endian length).
//
// <host> may carry a port (host:port), which the tests use for local mocks.

import { spawnSync } from 'node:child_process';
import net from 'node:net';

/** @param {string} spec @returns {{kind: 'shelly' | 'kasa', host: string}} */
export function parsePlug(spec) {
  const match = /^(shelly|kasa):([A-Za-z0-9.\-]+(?::\d{1,5})?)$/.exec(spec);
  if (!match) throw new Error(`--plug must be shelly:<ip> or kasa:<ip>, not "${spec}".`);
  return { kind: /** @type {'shelly' | 'kasa'} */ (match[1]), host: match[2] };
}

/** @param {string} url @returns {Promise<any>} */
async function getJson(url) {
  const response = await fetch(url, { signal: AbortSignal.timeout(5000) });
  if (!response.ok) throw new Error(`${url} answered HTTP ${response.status}`);
  return response.json();
}

/** @param {string} host @param {boolean} on */
async function shelly(host, on) {
  /** @type {any} */
  let info = {};
  try {
    info = await getJson(`http://${host}/shelly`);
  } catch {
    // Older Gen1 firmware may not serve /shelly; fall through to the Gen1 call.
  }
  if (Number(info.gen) >= 2) {
    await getJson(`http://${host}/rpc/Switch.Set?id=0&on=${on}`);
    const status = await getJson(`http://${host}/rpc/Switch.GetStatus?id=0`);
    if (status.output !== on) throw new Error(`Shelly ${host} reports output=${status.output}`);
    return `shelly gen${info.gen} ${host} Switch.Set on=${on}`;
  }
  const state = await getJson(`http://${host}/relay/0?turn=${on ? 'on' : 'off'}`);
  if (state.ison !== on) throw new Error(`Shelly ${host} reports ison=${state.ison}`);
  return `shelly gen1 ${host} relay/0 turn=${on ? 'on' : 'off'}`;
}

/** Kasa local protocol framing. @param {string} text */
export function kasaEncrypt(text) {
  const plain = Buffer.from(text, 'utf8');
  const out = Buffer.alloc(4 + plain.length);
  out.writeUInt32BE(plain.length, 0);
  let key = 171;
  for (let i = 0; i < plain.length; i += 1) {
    key ^= plain[i];
    out[4 + i] = key;
  }
  return out;
}

/** @param {Buffer} payload without the length prefix */
export function kasaDecrypt(payload) {
  const plain = Buffer.alloc(payload.length);
  let key = 171;
  for (let i = 0; i < payload.length; i += 1) {
    plain[i] = payload[i] ^ key;
    key = payload[i];
  }
  return plain.toString('utf8');
}

/** @param {string} host @param {object} command @returns {Promise<any>} */
function kasaSend(host, command) {
  const [name, port] = host.split(':');
  return new Promise((resolve, reject) => {
    const socket = net.connect({ host: name, port: Number(port ?? 9999) });
    /** @type {Buffer[]} */
    const chunks = [];
    socket.setTimeout(5000, () => socket.destroy(new Error(`Kasa ${host} timed out`)));
    socket.on('connect', () => socket.write(kasaEncrypt(JSON.stringify(command))));
    socket.on('data', (/** @type {Buffer} */ chunk) => {
      chunks.push(chunk);
      const all = Buffer.concat(chunks);
      if (all.length >= 4 && all.length >= 4 + all.readUInt32BE(0)) {
        socket.end();
        try {
          resolve(JSON.parse(kasaDecrypt(all.subarray(4, 4 + all.readUInt32BE(0)))));
        } catch (error) {
          reject(error);
        }
      }
    });
    socket.on('error', reject);
  });
}

/** @param {string} host @param {boolean} on @param {{cli?: string | null}} options */
async function kasa(host, on, options) {
  const cli =
    options.cli === undefined
      ? spawnSync('kasa', ['--version']).status === 0
        ? 'kasa'
        : null
      : options.cli;
  if (cli) {
    const run = spawnSync(cli, ['--host', host, on ? 'on' : 'off'], {
      encoding: 'utf8',
      timeout: 30000,
    });
    if (run.status !== 0)
      throw new Error(`${cli} --host ${host} ${on ? 'on' : 'off'}: ${run.stderr || run.stdout}`);
    return `kasa cli ${host} ${on ? 'on' : 'off'}`;
  }
  const reply = await kasaSend(host, { system: { set_relay_state: { state: on ? 1 : 0 } } });
  const code = reply?.system?.set_relay_state?.err_code;
  if (code !== 0) throw new Error(`Kasa ${host} set_relay_state err_code=${code}`);
  return `kasa tcp ${host} set_relay_state ${on ? 1 : 0}`;
}

/** Turn the plug on or off; resolves with a receipt line, rejects on failure.
 * @param {{kind: 'shelly' | 'kasa', host: string}} plug @param {boolean} on
 * @param {{cli?: string | null}} [options] cli: Kasa CLI path, null to force TCP */
export function setPlug(plug, on, options = {}) {
  return plug.kind === 'shelly' ? shelly(plug.host, on) : kasa(plug.host, on, options);
}
