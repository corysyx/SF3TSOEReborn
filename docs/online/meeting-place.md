# Friends without codes: the meeting place

A small server knows which friends are online and passes the existing join codes and reply codes (`link.h`) between them. The
fight itself never goes through it: that stays straight between the two PCs. Joining with a code by hand still works, also
when the server is down.

## For players

1. Start with `Online.bat`. Esc, Online tab: it says "Online as Name#1234".
2. Once: one adds the other's name with its number, the other accepts.
3. From then on in the game's own menus: one creates a Player Match, the other searches.

Only friends who both said yes learn anything of each other. A friend's game gets your internet address when you have a match
open, as with a code. The tick "Go online by itself" (`online_friends`) turns all of it off.

## How it works

- The game opens a match (`OfferSession`) -> `Meeting` has the link host -> the code goes to the server -> friends' games
  see it and join in the background -> the reply code comes back the same way -> the game's own search finds the match.
- Both opened a match: the player with the lower number keeps hosting, the other joins; each finds the other's.
- The game closes and opens its match around each fight, so a connected link is kept for three minutes without one.
- A link the player started by hand with a code is left alone.
- `meeting.*` decides (standard library only), `meeting_socket.*` is the connection (WinHTTP; Windows only),
  `meeting_place.*` runs both, `play_online.*` ties them to the game.
- The file `online-key` next to the game is who you are to the server. It's secret: never commit, send or log it.
- Limit: a link holds one friend. With three or more friends, whoever's game sees the match first takes the place, even if
  they aren't searching.

## The server (`server/`)

A Cloudflare Worker with one Durable Object; free plan. It stores names, friendships and a hash of each key. Join codes are
held only while the match is open, are sent only to accepted friends, and are never logged.

Put online by the owner: Cloudflare, Workers & Pages, Create, Connect GitHub, this repository; name `sf3-online`, Advanced
settings: path `/server`, deploy command `npx wrangler deploy`, preview builds off. The first build takes `main` and fails.
Then Settings, Builds: production branch `online`, and push a commit to `online` ("Retry build" takes `main` again). End
that commit's message with `skip-checks: true` instead of `[skip ci]`, which Cloudflare may obey as well. Its address goes into `online_server` in
`src/online/play_online.cpp`, as `https://sf3-online.<name>.workers.dev`. While that is empty, the menu has codes only.

## Tests

- `cd server && npm ci && npm test`: the server's rules.
- `tests/host` (`meeting_test`): the deciding part.
- `tests/meeting/run.mjs <pair.exe> [runner]`: two players, the real connection code, the real link and the real server code.
