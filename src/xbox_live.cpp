#include <cstring>
#include <string>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "online/live_intercept.h"
#include "online/live_player.h"
#include "online/play_online.h"

// kernel/xam.cpp (or wherever your other XAM stubs live)

REXCVAR_DEFINE_STRING(user_name, "Player", "Game",
                      "Display name reported to the game as the signed-in "
                      "Xbox LIVE profile's username.");

enum XUSER_SIGNIN_STATE {
    eXUserSigninState_NotSignedIn      = 0,
    eXUserSigninState_SignedInLocally  = 1,
    eXUserSigninState_SignedInToLive   = 2,
};

uint32_t XamUserGetSigninState(uint32_t dwUserIndex)
{
    REXLOG_TRACE("XamUserGetSigninState called, userIndex={}", dwUserIndex);

    const uint32_t state = dwUserIndex == 0 ? eXUserSigninState_SignedInToLive : eXUserSigninState_NotSignedIn;
    sf3tsoereborn::online::LogCall("XamUserGetSigninState", {dwUserIndex}, state);
    return state;
}


// XUSER_SIGNIN_INFO as the game reads it (40 bytes, big-endian guest layout).
// Fields are rex::be<> so writes land in the byte order the recompiled game
// loads them in. The game caches per-user Live state from this struct every
// frame (sub_82209B88); without it filled, UserSigninState stays 0 =
// NotSignedIn and every Xbox LIVE menu is gated behind the sign-in wall.
struct XUSER_SIGNIN_INFO {
    rex::be<uint64_t> xuid;               // 0x00
    rex::be<uint32_t> dwInfoFlags;        // 0x08 (bit0 = LIVE enabled, bit1 = sponsored/guest account)
    rex::be<uint32_t> UserSigninState;    // 0x0C
    rex::be<uint32_t> dwGuestNumber;      // 0x10
    rex::be<uint32_t> dwSponsorUserIndex; // 0x14
    char              szUserName[16];     // 0x18
};
static_assert(sizeof(XUSER_SIGNIN_INFO) == 40, "XUSER_SIGNIN_INFO layout mismatch");

uint32_t XamUserGetSigninInfo(uint32_t dwUserIndex, uint32_t dwFlags, XUSER_SIGNIN_INFO* pInfo)
{
    REXLOG_TRACE("XamUserGetSigninInfo called, userIndex={}, flags={}", dwUserIndex, dwFlags);

    if (!pInfo)
        return 0x80070057; // E_INVALIDARG

    memset(pInfo, 0, sizeof(*pInfo));
    sf3tsoereborn::online::LogCall("XamUserGetSigninInfo", {dwUserIndex, dwFlags}, dwUserIndex != 0 ? 0x525 : 0);

    if (dwUserIndex != 0)
        return 0x00000525; // ERROR_NO_SUCH_USER

    // Signed-in-to-Live profile. dwInfoFlags bit1 = 0 so the game treats this as
    // a real (non-sponsored) account and gates privileges through
    // XamUserCheckPrivilege, which we already grant.
    // Bit0 = the account can use Xbox LIVE. The online menus test it as well as the
    // sign-in state (0x8247E4C0) and show "Sign In Required" without it. Set only
    // with online_enabled, so normal play still stops at that message.
    pInfo->xuid            = sf3tsoereborn::online::Enabled()
                                 ? sf3tsoereborn::online::PlayerXuid(sf3tsoereborn::online::ThisIdentity())
                                 : 0xE000BABECAFE0001ull;
    pInfo->dwInfoFlags     = sf3tsoereborn::online::Enabled() ? 1 : 0;
    pInfo->UserSigninState = eXUserSigninState_SignedInToLive;
    pInfo->dwGuestNumber   = 0;
    pInfo->dwSponsorUserIndex = 0;
    std::string userName = sf3tsoereborn::online::ThisPlayerName();
    strncpy(pInfo->szUserName, userName.c_str(), sizeof(pInfo->szUserName) - 1);

    return 0;
}


uint32_t XUserCheckPrivilege(uint32_t dwUserIndex, uint32_t dwPrivilege, uint32_t* pfResult)
{
    REXLOG_TRACE("XUserCheckPrivilege called, userIndex={}, privilege={}", dwUserIndex, dwPrivilege);
    *pfResult = 1;
    uint32_t ret = 0;
    sf3tsoereborn::online::LogCall("XamUserCheckPrivilege", {dwUserIndex, dwPrivilege}, ret);
    REXLOG_TRACE("XUserCheckPrivilege returning, pfResult={}, ret={}", *pfResult, ret);
    return ret;
}

REX_HOOK(__imp__XamUserCheckPrivilege, XUserCheckPrivilege);
REX_HOOK(__imp__XamUserGetSigninState, XamUserGetSigninState);
REX_HOOK(__imp__XamUserGetSigninInfo, XamUserGetSigninInfo);

