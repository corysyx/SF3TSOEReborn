// The real server code in Cloudflare's own runtime (miniflare), with pretend games.
import assert from "node:assert/strict";
import { fileURLToPath } from "node:url";
import { after, before, test } from "node:test";
import { Miniflare } from "miniflare";

const kCode = "AAAA-BBBB-CCCC-DDDD-EEEE-FFFF-GGGG-HHHH";
const kMatch = "U0YzUzAwMDI_-x";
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
  const player = { ws, key, got: [], friends: [], matches: [], closed: false, say: (...words) => ws.send(words.join("\t")) };
  ws.addEventListener("message", ({ data }) => {
    player.got.push(data);
    const [first, ...lines] = data.split("\n");
    if (first === "friends") player.friends = lines.map((line) => line.split("\t"));
    if (first === "matches") player.matches = lines.map((line) => line.split("\t"));
    if (first.startsWith("welcome")) [, player.id, player.label] = first.split("\t");
  });
  ws.addEventListener("close", () => (player.closed = true));
  ws.accept();
  if (hello) player.say("hello", "2", key, name, version);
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

test("anybody sees an open match, and gets its code by picking it", async () => {
  const cory = await game("CorySyx"), dujean = await game("Dujean"), third = await game("Third");
  assert.match(cory.label, /^CorySyx#\d{4}$/);
  cory.say("open", kCode, "all", kMatch);
  await until(() => dujean.matches.length === 1 && third.matches.length === 1);
  assert.deepEqual(dujean.matches[0], [cory.id, cory.label, kMatch]);
  assert.equal(cory.matches.length, 0); // not one's own
  const late = await game("Late");
  await until(() => late.matches.length === 1);
  assert.ok(![dujean, third, late].some((p) => p.got.some((m) => m.includes(kCode))));
  third.say("reply", cory.id, kCode); // without having picked
  dujean.say("pick", cory.id);
  await until(() => dujean.got.includes(`go\t${cory.id}\t${kCode}`));
  assert.ok(dujean.got.includes(`other\t${cory.id}\t${cory.label}`));
  await until(() => cory.got.includes(`other\t${dujean.id}\t${dujean.label}`));
  assert.ok(!cory.got.some((m) => m.startsWith("reply")));
  dujean.say("reply", cory.id, kCode);
  await until(() => cory.got.includes(`reply\t${kCode}`));
  cory.say("busy");
  await until(() => third.matches.length === 0);
  third.say("pick", cory.id);
  await until(() => third.got.includes(`gone\t${cory.id}`));
  assert.ok(!third.got.some((m) => m.includes(kCode)));
  // From the lobby: only the one they're playing.
  third.say("befriend", cory.id);
  dujean.say("befriend", cory.id);
  await until(() => cory.friends.length === 1 && cory.friends[0][2] === "asks");
  cory.say("befriend", dujean.id);
  await until(() => dujean.friends[0]?.[2] === "friend" && cory.friends[0][2] === "friend");
  assert.equal(dujean.friends[0][3], "playing");
  cory.say("open", kCode, "all", kMatch);
  await until(() => third.matches.length === 1);
  cory.ws.close();
  await until(() => third.matches.length === 0 && dujean.friends[0][3] === "away");
});

test("a match for friends only", async () => {
  const a = await game("Host"), b = await game("Mate2"), stranger = await game("Stranger");
  a.say("open", kCode, "friends", kMatch);
  stranger.say("pick", a.id);
  await until(() => stranger.got.includes(`gone\t${a.id}`));
  assert.equal(b.matches.length, 0);
  await friends(b, a);
  await until(() => b.matches.length === 1);
  assert.equal(stranger.matches.length, 0);
  b.say("pick", a.id);
  await until(() => b.got.includes(`go\t${a.id}\t${kCode}`));
  a.say("remove", b.id);
  await until(() => b.matches.length === 0 && b.friends.length === 0);
  a.say("closed");
});

test("adding by name alone", async () => {
  const a = await game("Asker"), one = await game("Twin"), two = await game("TWIN"), only = await game("Only One");
  a.say("add", "only one");
  await until(() => only.friends.length === 1);
  assert.deepEqual(only.friends[0], [a.id, a.label, "asks", "away"]);
  assert.deepEqual(a.friends[0], [only.id, only.label, "asked", "away"]);
  a.say("accept", only.id); // the asker can't for the other
  await wait(50);
  assert.equal(a.friends[0][2], "asked");
  a.say("add", "Twin");
  await until(() => a.got.includes("sorry\tmany"));
  two.ws.close();
  await wait(50);
  a.say("add", "Twin"); // the one who's online
  await until(() => one.friends.length === 1);
  a.say("add", two.label);
  await until(() => a.friends.length === 3);
  a.say("add", "asker");
  await until(() => a.got.includes("sorry\tyourself"));
});

test("both asking makes friends; another version isn't shown", async () => {
  const a = await game("Old", { version: "7" }), b = await game("New");
  a.say("add", b.label);
  await until(() => b.friends.length === 1);
  b.say("add", a.label);
  await until(() => a.friends[0][2] === "friend" && b.friends[0][2] === "friend");
  a.say("open", kCode, "all", kMatch);
  b.say("pick", a.id);
  await until(() => b.got.includes(`gone\t${a.id}`));
  assert.equal(b.friends[0][3], "other");
  assert.equal(b.matches.length, 0);
  a.ws.close();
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
  a.say("open", "http://bad", "all", kMatch);
  a.say("open", kCode, "all", "not base64!");
  a.say("pick", "x");
  a.say("befriend", "1");
  a.say("accept", "x");
  a.say("nonsense");
  const b = await game("<b>bad\u0001");
  assert.match(b.label, /^Player#/);
  assert.equal((await game("x", { key: "short" })).closed, true);
  const early = await game("", { hello: false });
  early.say("open", kCode, "all", kMatch);
  await until(() => early.closed);
  const old = await game("", { hello: false });
  old.say("hello", "0", "1".repeat(64), "Old", "8");
  await until(() => old.closed && old.got.includes("sorry\told"));
  for (let i = 0; i < 60; ++i) a.say("nonsense");
  await until(() => a.closed);
  assert.equal((await mf.dispatchFetch("http://x/")).status, 200);
  assert.equal((await mf.dispatchFetch("http://x/play")).status, 426);
});

test("fifty long matches fit, and the list stays small enough for the game", async () => {
  const long = "A".repeat(1000), players = [];
  for (let i = 0; i < 52; ++i) players.push(await game(`Many${i}`));
  for (const p of players) p.say("open", kCode, "all", long);
  const looker = await game("Looker");
  await until(() => looker.matches.length === 50);
  assert.ok(looker.got.at(-1).length < 60 * 1024);
  for (const p of players) p.ws.close();
  await until(() => looker.matches.length === 0);
});
