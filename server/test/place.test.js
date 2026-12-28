// The real server code in Cloudflare's own runtime (miniflare), with pretend games.
import assert from "node:assert/strict";
import { fileURLToPath } from "node:url";
import { after, before, test } from "node:test";
import { Miniflare } from "miniflare";

const kCode = "AAAA-BBBB-CCCC-DDDD-EEEE-FFFF-GGGG-HHHH";
let mf;
before(async () => {
  mf = new Miniflare({
    modules: true,
    scriptPath: fileURLToPath(new URL("../src/index.js", import.meta.url)),
    compatibilityDate: "2026-06-01",
    durableObjects: { PLACE: { className: "MeetingPlace", useSQLite: true } },
  });
});
after(() => mf.dispose());

const wait = (ms) => new Promise((done) => setTimeout(done, ms));
let next = 1;
async function game(name, { key = String(next++).padStart(64, "0"), version = "8", hello = true } = {}) {
  const answer = await mf.dispatchFetch("http://x/play", { headers: { Upgrade: "websocket" } });
  const ws = answer.webSocket;
  const player = { ws, key, got: [], friends: [], closed: false, say: (...words) => ws.send(words.join("\t")) };
  ws.addEventListener("message", ({ data }) => {
    player.got.push(data);
    const [first, ...lines] = data.split("\n");
    if (first === "friends") player.friends = lines.map((line) => line.split("\t"));
    if (first.startsWith("welcome")) [, player.id, player.label] = first.split("\t");
  });
  ws.addEventListener("close", () => (player.closed = true));
  ws.accept();
  if (hello) player.say("hello", "1", key, name, version);
  await until(() => !hello || player.label || player.closed);
  return player;
}
async function until(ready) {
  for (let i = 0; i < 200 && !ready(); ++i) await wait(10);
  assert.ok(ready(), String(ready));
}
async function friends(a, b) {
  a.say("add", b.label);
  await until(() => b.friends.some((f) => f[2] === "asks"));
  b.say("accept", a.id);
  await until(() => a.friends.some((f) => f[0] === b.id && f[2] === "friend"));
}

test("two friends find each other's match, and the reply gets back", async () => {
  const cory = await game("CorySyx"), dujean = await game("Dujean");
  assert.match(cory.label, /^CorySyx#\d{4}$/);
  cory.say("open", kCode);
  cory.say("add", dujean.label.toLowerCase());
  await until(() => dujean.friends.length === 1 && cory.friends.length === 1);
  // Not agreed yet: neither whether they're online nor the code.
  assert.deepEqual(dujean.friends[0], [cory.id, cory.label, "asks", "away", ""]);
  assert.deepEqual(cory.friends[0], [dujean.id, dujean.label, "asked", "away", ""]);
  dujean.say("reply", cory.id, kCode);
  dujean.say("accept", cory.id);
  await until(() => dujean.friends[0][2] === "friend");
  assert.deepEqual(dujean.friends[0], [cory.id, cory.label, "friend", "open", kCode]);
  assert.ok(!cory.got.some((m) => m.startsWith("reply")));
  dujean.say("reply", cory.id, kCode);
  await until(() => cory.got.includes(`reply\t${kCode}`));
  cory.say("busy");
  await until(() => dujean.friends[0][3] === "playing" && dujean.friends[0][4] === "");
  cory.say("closed");
  await until(() => dujean.friends[0][3] === "here");
  cory.ws.close();
  await until(() => dujean.friends[0][3] === "away");
});

test("the asker can't accept for the other, and strangers see nothing", async () => {
  const a = await game("Asker"), b = await game("Asked"), stranger = await game("Stranger");
  a.say("add", b.label);
  await until(() => b.friends.length === 1);
  a.say("accept", b.id);
  b.say("open", kCode);
  stranger.say("reply", b.id, kCode);
  await wait(100);
  assert.equal(a.friends[0][2], "asked");
  assert.ok(![...a.got, ...stranger.got].some((m) => m.includes(kCode)));
  assert.ok(!b.got.some((m) => m.startsWith("reply")));
  b.say("remove", a.id);
  await until(() => a.friends.length === 0 && b.friends.length === 0);
});

test("both asking makes friends; another version is said and gets no code", async () => {
  const a = await game("Old", { version: "7" }), b = await game("New");
  a.say("add", b.label);
  await until(() => b.friends.length === 1);
  b.say("add", a.label);
  await until(() => a.friends[0][2] === "friend" && b.friends[0][2] === "friend");
  a.say("open", kCode);
  await wait(100);
  assert.deepEqual(b.friends[0].slice(3), ["other", ""]);
});

test("the same key is the same player; a new connection takes over", async () => {
  const a = await game("Same"), b = await game("Mate");
  await friends(a, b);
  const again = await game("Same", { key: a.key });
  assert.equal(again.label, a.label);
  await until(() => a.closed && again.friends.length === 1);
  await wait(100);
  assert.equal(b.friends[0][3], "here"); // the old one's end didn't make them look away
  const renamed = await game("Renamed", { key: a.key });
  assert.match(renamed.label, /^Renamed#/);
  assert.equal(renamed.id, a.id);
  await until(() => b.friends[0][1] === renamed.label);
  const other = await game("Same");
  assert.notEqual(other.id, a.id);
});

test("wrong things are turned away", async () => {
  const a = await game("Careful");
  a.say("add", "Nobody#0001");
  await until(() => a.got.includes("sorry\tnobody"));
  a.say("add", a.label);
  await until(() => a.got.includes("sorry\tyourself"));
  a.say("add", "'; DROP TABLE players; --#1");
  a.say("open", "http://bad");
  a.say("accept", "x");
  a.say("nonsense");
  const b = await game("<b>bad\u0001");
  assert.match(b.label, /^Player#/);
  assert.equal((await game("x", { key: "short" })).closed, true);
  const early = await game("", { hello: false });
  early.say("open", kCode);
  await until(() => early.closed);
  const old = await game("", { hello: false });
  old.say("hello", "0", "1".repeat(64), "Old", "8");
  await until(() => old.closed && old.got.includes("sorry\told"));
  for (let i = 0; i < 60; ++i) a.say("nonsense");
  await until(() => a.closed);
  assert.equal((await mf.dispatchFetch("http://x/")).status, 200);
  assert.equal((await mf.dispatchFetch("http://x/play")).status, 426);
});
