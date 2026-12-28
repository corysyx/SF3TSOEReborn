# Matches without codes: the meeting place

A small server shows every player the open matches. When somebody picks one, it passes the join codes (`link.h`) between the
two PCs. The fight itself never goes through it: that stays straight between them. Joining with a code by hand still works,
also when the server is down.

## For players

1. Start `sf3tsoereborn.exe`. It goes online by itself.
2. In the game's own menus: one creates a Player Match, anybody else searches and sees it.

Friends are extra: Esc, Online tab, type their name; or LT in the lobby for the other player there. The tick "Only friends can
find my matches" does that. Whoever picks your match gets your internet address, and you theirs, as with a code; merely
looking at the list doesn't give it. "Go online by itself" (`online_friends`) turns all of it off.

## How it works

- The game opens a match (`OfferSession`) -> `Meeting` has the link host -> the server gets the code and what a search shows
  (`PackSession`, no address in it) -> everybody with the same `kOnlineVersion` gets the list, without codes.
- The game's search lists them (`OpenSessions`). Joining one (`PickSession`) asks the server for its code, and the link connects.
- Meanwhile `XNetGetConnectStatus` says "pending", as on Xbox Live: the game keeps knocking without counting its tries
  (`0x826AA010`). Connected: 2. Not coming: 3, and the game gives up by itself.
- Connecting takes 0.1 to 0.2 seconds in the test; between homes more, up to a few seconds when the host's router has to be
  opened from both sides.
- A link holds one other player, so a match is off the list while someone is in it, although its lobby has eight places.
- Messages, tab-separated. From the game: `hello 2 key name version`, `open code all|friends session`, `busy`, `closed`,
  `pick id`, `reply id code`, `befriend id`, `add name`, `accept id`, `remove id`, `ping`. From the server: `welcome id label`,
  `matches` and `friends` (a line for each), `other id label`, `go id code`, `gone id`, `reply code`, `sorry why`, `pong`.
- `meeting.*` decides (standard library only), `meeting_socket.*` is the connection (WinHTTP; Windows only),
  `meeting_place.*` runs both, `play_online.*` ties them to the game.
- The file `online-key` next to the game is who you are to the server. It's secret: never commit, send or log it.
- The ping in the search is a guess (50) until connected.

## The server (`server/`)

A Cloudflare Worker with one Durable Object; free plan. It stores names, friendships and a hash of each key. Join codes are
held only while the match is open, are sent only to a player who picks it, and are never logged.

Put online by the owner: Cloudflare, Workers & Pages, Create, Connect GitHub, this repository; name `sf3-online`, Advanced
settings: path `/server`, deploy command `npx wrangler deploy`, preview builds off. The first build takes `main` and fails.
Then Settings, Builds: production branch `online`, and push a commit to `online` ("Retry build" takes `main` again). End
that commit's message with `skip-checks: true` instead of `[skip ci]`, which Cloudflare may obey as well. Its address goes into `online_server` in
`src/online/play_online.cpp`, ours is
`https://sf3-online.syxofficial.workers.dev`. Empty = codes only.

## Tests

- `cd server && npm ci && npm test`: the server's rules.
- `tests/host` (`meeting_test`): the deciding part.
- `tests/meeting/run.mjs <pair.exe> [runner]`: three players, the real connection code, the real link and the real server code.

## Invites

The server knows nothing of invites, so it didn't have to change. Who is invited goes at the end of what the host shows of their match (`TakeInvites` in
`src/online/meeting.cpp`): player and time, 4 bytes each, how many, and `\1INV`. The PC of the invited friend finds itself in there. Only an
invite from a friend shows. Everybody who can see the match could read who is invited (a number, no name).

On Join, the game gets the console's own notice that an invite was accepted (`0x02000002`), asks for it (`XInviteGetAcceptedInfo`, answered in
`DirectMessage`), leaves what it's in and goes to that match with its own code (`0x8221A390` and on). **Not yet seen in the real game.** If
it fails, joining by hand works as before.
