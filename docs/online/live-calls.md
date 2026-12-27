# What the game asks Xbox Live for

From a recording on 2026-12-27 (Windows, original game without the title update, no DLC, `online_enabled` on), before
hosting was answered. `app 0xFB` messages go through `XMsgStartIORequest`. Addresses are for the vanilla `default.xex`.

## Opening an online menu

| Call | Answer | Needed |
| --- | --- | --- |
| Notification `0x02000001`, value `0x001510F0` | ours (`live_signal.h`) | yes |
| `XamUserGetSigninInfo` | ours: state 2, `dwInfoFlags` bit 0 set (checked at `0x8247E4C0`) | yes |
| `XamUserCheckPrivilege` 0xFE | granted | yes |

## Ranked match

1. `XamUserGetXUID`, `XamUserGetName`, `XNetGetTitleXnAddr` (toolkit: 127.0.0.1, result 4). Works on one PC only.
2. `XNetStartup`, then a UDP socket with protocol 0xFE bound to **port 1000**, and `WSARecvFrom`.
3. `XSessionSearchEx` (`0x000B001C`): procedure 3, 50 results, 2 properties, 2 contexts, results buffer `0x10304` bytes.
4. Nobody found, so the game hosts: 7 properties, contexts `0x800A` = 0 and `0x800B` = 0, then `XSessionCreate`
   (`0x000B0010`), flags `0x43F`, **2 public slots**. Session info goes to `0x8335E430`, the nonce to `0x8335E470`.
5. `XNetQosListen` with flag 1 (listen). The toolkit fails it (`0x65B`), and `0x8247B648` then gives up:
   "Failed to host game".

## Player match

The same, except: search procedure 0; context `0x800A` = 1; property `0x10000027` in place of `0x1000002D`; create flags
`0x2F`, **8 public slots**, so this is a lobby. Message `0x00058006` (app 0xFC) also appears once; its use is unknown.

## State of the host object (`0x8335E430`, state word at `+0xDC`)

1 = creating; 2 = hosting; 0 = failed. `0x8247B520` moves it on: when the create finishes it calls `XNetQosListen`, and a
result of 0 gives state 2. Listen flag `0x10` is used when closing (`0x8247B4F0`).

## Hosting, second recording (works in the game)

After `XNetQosListen` = 0 the host object reaches state 2. The game then adds itself with `XSessionJoin` (`0x000B0012`,
one local player) and asks for the XUIDs of all four users. Player match opens its lobby (context `0x8001` = 13).
On leaving: `XSessionLeave` (`0x000B0013`; the toolkit fails it with `0x80004005`, and the game carries on), then
`XSessionDelete` (`0x000B0011`).

## The gap that matters most

The toolkit's `NetDll_WSARecvFrom` always returns -1 ("we're not going to be receiving packets any time soon"), and
`WSAGetOverlappedResult`, `WSAEventSelect` and `WSACancelOverlappedIO` are empty. Sending works. So no copy can hear
another until we supply receiving: [plan for part 2](../superpowers/plans/2026-12-27-online-2-two-copies-one-pc.md).

## How the game receives packets

This is Microsoft's XRNM library, statically linked. `0x826A15E8` calls `WSARecvFrom` with one buffer, an
overlapped at object `+0x1A0`, and no event or completion routine. It expects -1 with error 997 (waiting), or 0 with the
packet. Errors 10040 and 10054 make it ask again; any other error ends receiving. The worker at `0x826B5C40` looks at the
overlapped's first word; when it isn't `0x103`, `0x826A1758` calls `WSAGetOverlappedResult` and asks for the next packet.
Closing (`0x826A0DF8`) waits for the outstanding receive to end, so closing the socket must end it.

It treats 127.0.0.1 as "this console" and skips connecting (`0x826A9E4C`), so no player may have that address.
