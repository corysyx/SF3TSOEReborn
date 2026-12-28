// The meeting place: shows every player the open matches, and introduces the two PCs when somebody picks one. It carries no
// match; that goes straight between them. What the messages mean: docs/online/meeting-place.md.
//
// Kept for good: each player's name, number, a hash of their key, and who their friends are. Join codes hold an internet
// address, so they stay with the open connection only, go only to somebody who picks that match, and are never logged.
import { DurableObject } from "cloudflare:workers";

const kProtocol = "2";
const kMostPlayers = 5000;
const kMostFriends = 50;
const kMostOnline = 500;
const kMostShown = 50; // matches in a list
const kMostMessages = 40; // from one connection in kPerSeconds
const kPerSeconds = 10;

export default {
  async fetch(request, env) {
    if (new URL(request.url).pathname !== "/play") return new Response("Third Strike online: the server is running.\n");
    if (request.headers.get("Upgrade")?.toLowerCase() !== "websocket") return new Response("Not a game.\n", { status: 426 });
    return env.PLACE.get(env.PLACE.idFromName("everyone")).fetch(request);
  },
};

const readName = (text) => (/^[A-Za-z0-9][A-Za-z0-9 _.-]{0,14}$/.test(text ?? "") ? text.trimEnd() : null);
// 32 letters and digits in groups of four, as src/online/join_code.cpp writes them.
const isCode = (text) => /^[0-9A-Z-]{32,48}$/.test(text ?? "");
// What the game shows of a match, packed by src/online/live_session.cpp. No address in it. It fits in what may be kept with a
// connection.
const isSession = (text) => /^[A-Za-z0-9_-]{8,1000}$/.test(text ?? "");

async function hashOf(key) {
  const bytes = new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(key)));
  return [...bytes].map((byte) => byte.toString(16).padStart(2, "0")).join("");
}

export class MeetingPlace extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.sql = ctx.storage.sql;
    this.sql.exec(`CREATE TABLE IF NOT EXISTS players(
        id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, tag INTEGER NOT NULL);
      CREATE UNIQUE INDEX IF NOT EXISTS by_name ON players(name COLLATE NOCASE, tag);
      CREATE TABLE IF NOT EXISTS friends(asker INTEGER NOT NULL, asked INTEGER NOT NULL, agreed INTEGER NOT NULL,
        PRIMARY KEY(asker, asked));
      CREATE INDEX IF NOT EXISTS by_asked ON friends(asked);`);
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair("ping", "pong"));
  }

  async fetch() {
    if (this.ctx.getWebSockets().length >= kMostOnline) return new Response("Full.\n", { status: 503 });
    const { 0: theirs, 1: ours } = new WebSocketPair();
    this.ctx.acceptWebSocket(ours);
    ours.serializeAttachment({ id: 0 });
    return new Response(null, { status: 101, webSocket: theirs });
  }

  // What's known of a connection: id (0 until it said hello), version; of the match they made: code, session, friends (only
  // they may see it), busy (it's full); picked: whose match they're joining.
  who(ws) {
    return ws.deserializeAttachment() ?? { id: 0 };
  }
  connectionOf(id) {
    return this.ctx.getWebSockets().find((ws) => ws.readyState === WebSocket.OPEN && this.who(ws).id === id);
  }
  player(id) {
    return this.sql.exec("SELECT id, name, tag FROM players WHERE id = ?", id).toArray()[0];
  }
  static label(player) {
    return `${player.name}#${String(player.tag).padStart(4, "0")}`;
  }
  send(ws, ...words) {
    try {
      ws.send(words.join("\t"));
    } catch {
      // It's closing; webSocketClose tells the friends.
    }
  }

  // Not over the limit, counted with the connection so that it survives a sleep.
  allowed(ws) {
    const who = this.who(ws);
    const now = Date.now();
    if (!who.since || now - who.since > kPerSeconds * 1000) {
      who.since = now;
      who.count = 0;
    }
    who.count += 1;
    ws.serializeAttachment(who);
    return who.count <= kMostMessages;
  }

  async webSocketMessage(ws, message) {
    if (typeof message !== "string" || message.length > 1400 || !this.allowed(ws)) return ws.close(1008, "too much");
    const [kind, ...words] = message.split("\t");
    if (kind === "hello") return this.hello(ws, words);
    const { id } = this.who(ws);
    if (!id) return ws.close(1008, "say hello first");
    if (kind === "open" && isCode(words[0]) && isSession(words[2]))
      return this.setMatch(ws, { code: words[0], friends: words[1] === "friends", session: words[2], busy: false });
    if (kind === "busy") return this.setMatch(ws, { busy: true });
    if (kind === "closed") return this.setMatch(ws, { code: undefined, session: undefined, busy: false });
    if (kind === "pick") return this.pick(ws, id, Number(words[0]));
    if (kind === "befriend") return this.befriend(ws, id, Number(words[0]));
    if (kind === "add") return this.add(ws, id, words[0]);
    if (kind === "accept") return this.accept(id, Number(words[0]));
    if (kind === "remove") return this.remove(id, Number(words[0]));
    if (kind === "reply" && isCode(words[1])) return this.reply(ws, id, Number(words[0]), words[1]);
  }

  async hello(ws, [protocol, key, wanted, version]) {
    if (this.who(ws).id) return;
    if (protocol !== kProtocol) {
      this.send(ws, "sorry", "old");
      return ws.close(1000, "old");
    }
    const name = readName(wanted) ?? "Player";
    if (!/^[0-9a-f]{64}$/.test(key ?? "") || !/^[0-9]{1,6}$/.test(version ?? "")) return ws.close(1008, "bad hello");
    const hash = await hashOf(key);
    let player = this.sql.exec("SELECT id, name, tag FROM players WHERE key = ?", hash).toArray()[0];
    if (!player || player.name !== name) {
      const same = player && player.name.toLowerCase() === name.toLowerCase();
      const tag = same ? player.tag : this.freeTag(name);
      const full = !player && this.sql.exec("SELECT COUNT(*) AS n FROM players").one().n >= kMostPlayers;
      if (tag === undefined || full) {
        this.send(ws, "sorry", "full");
        return ws.close(1000, "full");
      }
      if (player) this.sql.exec("UPDATE players SET name = ?, tag = ? WHERE id = ?", name, tag, player.id);
      else this.sql.exec("INSERT INTO players(key, name, tag) VALUES(?, ?, ?)", hash, name, tag);
      player = this.sql.exec("SELECT id, name, tag FROM players WHERE key = ?", hash).one();
    }
    // The same player again, for example after a lost connection: the old one goes.
    const before = this.connectionOf(player.id);
    if (before && before !== ws) {
      before.serializeAttachment({ id: 0 });
      before.close(1000, "again");
    }
    ws.serializeAttachment({ ...this.who(ws), id: player.id, version });
    this.send(ws, "welcome", player.id, MeetingPlace.label(player));
    this.tell(player.id);
    this.tellFriendsOf(player.id);
    this.showMatches([ws]);
  }

  freeTag(name) {
    for (let i = 0; i < 50; ++i) {
      const tag = 1 + (crypto.getRandomValues(new Uint32Array(1))[0] % 9999);
      if (!this.sql.exec("SELECT 1 FROM players WHERE name = ? COLLATE NOCASE AND tag = ?", name, tag).toArray().length) return tag;
    }
    return undefined;
  }

  setMatch(ws, change) {
    const before = this.who(ws);
    const who = { ...before, ...change };
    ws.serializeAttachment(who);
    const state = (one) => (one.busy ? "busy" : one.code ? "open" : "");
    if (state(before) !== state(who)) this.tellFriendsOf(who.id);
    // The code isn't part of the list, so a new one alone changes nothing there.
    if (state(before) !== state(who) || (state(who) === "open" && (before.session !== who.session || before.friends !== who.friends)))
      this.showMatches();
  }

  areFriends(one, other) {
    return Boolean(
      this.sql
        .exec("SELECT 1 FROM friends WHERE agreed = 1 AND ((asker = ?1 AND asked = ?2) OR (asker = ?2 AND asked = ?1))", one, other)
        .toArray().length,
    );
  }

  // "matches", then a line for each open one that this player may join. The whole list each time.
  showMatches(to) {
    const all = this.ctx.getWebSockets().map((ws) => ({ ws, ...this.who(ws) })).filter((one) => one.id);
    const open = all.filter((one) => one.code && !one.busy).map((one) => ({ ...one, player: this.player(one.id) }));
    for (const ws of to ?? all.map((one) => one.ws)) {
      const me = this.who(ws);
      const lines = open
        .filter((one) => one.id !== me.id && one.version === me.version && (!one.friends || this.areFriends(one.id, me.id)))
        .slice(0, kMostShown)
        .map((one) => [one.id, MeetingPlace.label(one.player), one.session].join("\t"));
      this.send(ws, ["matches", ...lines].join("\n"));
    }
  }

  // They want to join that match: only now do they get its code. Each learns who the other is.
  pick(ws, id, other) {
    const me = this.who(ws);
    const host = this.connectionOf(other);
    const match = host && other !== id ? this.who(host) : undefined;
    if (!match?.code || match.busy || match.version !== me.version || (match.friends && !this.areFriends(id, other)))
      return this.send(ws, "gone", other);
    ws.serializeAttachment({ ...me, picked: other });
    host.serializeAttachment({ ...match, guest: id });
    this.send(host, "other", id, MeetingPlace.label(this.player(id)));
    this.send(ws, "other", other, MeetingPlace.label(this.player(other)));
    this.send(ws, "go", other, match.code);
  }

  // Asks the player they're in a match with.
  befriend(ws, id, other) {
    const who = this.who(ws);
    if (other === who.picked || other === who.guest) this.ask(ws, id, other);
  }

  // "Name#0123", or just "Name" when that's clear.
  find(id, text) {
    const parts = /^(.{1,15}?)(?:#([0-9]{1,4}))?$/.exec((text ?? "").trim());
    if (!parts) return "nobody";
    const found = this.sql
      .exec("SELECT id, tag FROM players WHERE name = ? COLLATE NOCASE", parts[1].trimEnd())
      .toArray()
      .filter((one) => parts[2] === undefined || one.tag === Number(parts[2]));
    const others = found.filter((one) => one.id !== id);
    if (!others.length) return found.length ? "yourself" : "nobody";
    if (others.length === 1) return others[0].id;
    const here = others.filter((one) => this.connectionOf(one.id));
    return here.length === 1 ? here[0].id : "many";
  }

  add(ws, id, text) {
    const other = this.find(id, text);
    if (typeof other === "string") return this.send(ws, "sorry", other);
    this.ask(ws, id, other);
  }

  ask(ws, id, otherId) {
    const other = { id: otherId };
    if (this.sql.exec("SELECT 1 FROM friends WHERE asker = ? AND asked = ?", id, other.id).toArray().length) return this.tell(id);
    // They asked first: that makes it two who want it.
    if (this.sql.exec("SELECT 1 FROM friends WHERE asker = ? AND asked = ?", other.id, id).toArray().length) return this.accept(id, other.id);
    for (const one of [id, other.id]) {
      if (this.sql.exec("SELECT COUNT(*) AS n FROM friends WHERE asker = ? OR asked = ?", one, one).one().n >= kMostFriends)
        return this.send(ws, "sorry", "friends");
    }
    this.sql.exec("INSERT INTO friends(asker, asked, agreed) VALUES(?, ?, 0)", id, other.id);
    this.tell(id);
    this.tell(other.id);
  }

  accept(id, other) {
    this.sql.exec("UPDATE friends SET agreed = 1 WHERE asker = ? AND asked = ?", other, id);
    this.tell(id);
    this.tell(other);
    this.friendsChanged(id, other);
  }

  // Matches for friends only come and go with that.
  friendsChanged(...ids) {
    const both = ids.map((one) => this.connectionOf(one)).filter(Boolean);
    if (both.some((ws) => this.who(ws).friends)) this.showMatches(both);
  }

  remove(id, other) {
    this.sql.exec("DELETE FROM friends WHERE (asker = ? AND asked = ?) OR (asker = ? AND asked = ?)", id, other, other, id);
    this.tell(id);
    this.tell(other);
    this.friendsChanged(id, other);
  }

  // From the one who joins to the one who made the match, when the two PCs can't reach each other at once.
  reply(from, id, other, code) {
    const ws = this.who(from).picked === other && this.connectionOf(other);
    if (ws && this.who(ws).code && this.who(ws).guest === id) this.send(ws, "reply", code);
  }

  friendsOf(id) {
    return this.sql
      .exec(
        `SELECT p.id, p.name, p.tag, f.agreed, f.asker = ?1 AS mine FROM friends f
         JOIN players p ON p.id = CASE WHEN f.asker = ?1 THEN f.asked ELSE f.asker END
         WHERE f.asker = ?1 OR f.asked = ?1 ORDER BY p.name COLLATE NOCASE, p.tag`,
        id,
      )
      .toArray();
  }

  // The whole list each time: "friends", then a line for each. Somebody who hasn't agreed yet shows nothing but a name.
  tell(id) {
    const ws = this.connectionOf(id);
    if (!ws) return;
    const { version } = this.who(ws);
    const lines = this.friendsOf(id).map((friend) => {
      const state = friend.agreed ? "friend" : friend.mine ? "asked" : "asks";
      const connection = friend.agreed && this.connectionOf(friend.id);
      const who = connection ? this.who(connection) : undefined;
      let now = "away";
      if (who) now = who.version !== version ? "other" : who.busy ? "playing" : who.code ? "open" : "here";
      return [friend.id, MeetingPlace.label(friend), state, now].join("\t");
    });
    this.send(ws, ["friends", ...lines].join("\n"));
  }

  tellFriendsOf(id) {
    for (const friend of this.friendsOf(id)) if (friend.agreed) this.tell(friend.id);
  }

  gone(ws) {
    const { id, code } = this.who(ws);
    ws.serializeAttachment({ id: 0 });
    if (id) this.tellFriendsOf(id);
    if (code) this.showMatches();
  }
  async webSocketClose(ws, code) {
    this.gone(ws);
    try {
      ws.close(code === 1005 || code === 1006 ? 1000 : code);
    } catch {
      // It's closed already.
    }
  }
  async webSocketError(ws) {
    this.gone(ws);
  }
}
