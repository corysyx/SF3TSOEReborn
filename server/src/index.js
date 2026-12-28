// The meeting place: introduces friends to each other, so that nobody has to send a join code. It carries no match; that goes
// straight between the two PCs. What the messages mean: docs/online/meeting-place.md.
//
// Kept for good: each player's name, number, a hash of their key, and who their friends are. Join codes hold an internet
// address, so they stay with the open connection only, go to friends only, and are never written to a log.
import { DurableObject } from "cloudflare:workers";

const kProtocol = "1";
const kMostPlayers = 5000;
const kMostFriends = 50;
const kMostOnline = 500;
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

  // What's known of a connection: id (0 until it said hello), version, code (of the match they made), busy (it's full).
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
    if (typeof message !== "string" || message.length > 400 || !this.allowed(ws)) return ws.close(1008, "too much");
    const [kind, ...words] = message.split("\t");
    if (kind === "hello") return this.hello(ws, words);
    const { id } = this.who(ws);
    if (!id) return ws.close(1008, "say hello first");
    if (kind === "open" && isCode(words[0])) return this.setMatch(ws, words[0], false);
    if (kind === "busy") return this.setMatch(ws, this.who(ws).code, true);
    if (kind === "closed") return this.setMatch(ws, undefined, false);
    if (kind === "add") return this.add(ws, id, words[0]);
    if (kind === "accept") return this.accept(id, Number(words[0]));
    if (kind === "remove") return this.remove(id, Number(words[0]));
    if (kind === "reply" && isCode(words[1])) return this.reply(id, Number(words[0]), words[1]);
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
  }

  freeTag(name) {
    for (let i = 0; i < 50; ++i) {
      const tag = 1 + (crypto.getRandomValues(new Uint32Array(1))[0] % 9999);
      if (!this.sql.exec("SELECT 1 FROM players WHERE name = ? COLLATE NOCASE AND tag = ?", name, tag).toArray().length) return tag;
    }
    return undefined;
  }

  setMatch(ws, code, busy) {
    const who = this.who(ws);
    if (who.code === code && Boolean(who.busy) === busy) return;
    ws.serializeAttachment({ ...who, code, busy });
    this.tellFriendsOf(who.id);
  }

  add(ws, id, text) {
    const parts = /^(.{1,15})#([0-9]{1,4})$/.exec((text ?? "").trim());
    const other =
      parts && this.sql.exec("SELECT id FROM players WHERE name = ? COLLATE NOCASE AND tag = ?", parts[1].trimEnd(), Number(parts[2])).toArray()[0];
    if (!other) return this.send(ws, "sorry", "nobody");
    if (other.id === id) return this.send(ws, "sorry", "yourself");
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
  }

  remove(id, other) {
    this.sql.exec("DELETE FROM friends WHERE (asker = ? AND asked = ?) OR (asker = ? AND asked = ?)", id, other, other, id);
    this.tell(id);
    this.tell(other);
  }

  // From the one who joins to the one who made the match, when the two PCs can't reach each other at once.
  reply(id, other, code) {
    const agreed = this.sql
      .exec("SELECT 1 FROM friends WHERE agreed = 1 AND ((asker = ? AND asked = ?) OR (asker = ? AND asked = ?))", id, other, other, id)
      .toArray().length;
    const ws = agreed && this.connectionOf(other);
    if (ws && this.who(ws).code) this.send(ws, "reply", code);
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
      return [friend.id, MeetingPlace.label(friend), state, now, now === "open" ? who.code : ""].join("\t");
    });
    this.send(ws, ["friends", ...lines].join("\n"));
  }

  tellFriendsOf(id) {
    for (const friend of this.friendsOf(id)) if (friend.agreed) this.tell(friend.id);
  }

  gone(ws) {
    const { id } = this.who(ws);
    ws.serializeAttachment({ id: 0 });
    if (id) this.tellFriendsOf(id);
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
