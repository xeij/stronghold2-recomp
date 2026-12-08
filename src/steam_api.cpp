// steam_api.dll, which the game's SteamLib and ffonlinelib import: a stand-in
// that reports Steam as not running, so the game plays offline (no lobbies,
// achievements or workshop). Every function is cdecl.
#include "win32.h"

namespace scimitar::imports {
using namespace scimitar::win32;

W32(steam_api, SteamAPI_RestartAppIfNecessary) { ret(c, 0, 0); }  // no relaunch through Steam
W32(steam_api, SteamAPI_Init) {
    trace("SteamAPI_Init: Steam is not running");
    ret(c, 0, 0);
}
W32(steam_api, SteamAPI_Shutdown) { ret(c, 0, 0); }
W32(steam_api, SteamAPI_RunCallbacks) { ret(c, 0, 0); }
W32(steam_api, SteamAPI_RegisterCallback) { ret(c, 0, 0); }
W32(steam_api, SteamAPI_UnregisterCallback) { ret(c, 0, 0); }
W32(steam_api, SteamAPI_RegisterCallResult) { ret(c, 0, 0); }
W32(steam_api, SteamAPI_UnregisterCallResult) { ret(c, 0, 0); }
// The interfaces: none without Steam.
W32(steam_api, SteamFriends) { ret(c, 0, 0); }
W32(steam_api, SteamMatchmaking) { ret(c, 0, 0); }
W32(steam_api, SteamNetworking) { ret(c, 0, 0); }
W32(steam_api, SteamUGC) { ret(c, 0, 0); }
W32(steam_api, SteamUser) { ret(c, 0, 0); }
W32(steam_api, SteamUserStats) { ret(c, 0, 0); }
W32(steam_api, SteamUtils) { ret(c, 0, 0); }

}  // namespace scimitar::imports
