// Money Matters: the players' own channel. Steam's ISteamNetworkingMessages between the host and each guest, channel
// 48434; the game's own connections are only read, to learn who is in the session. A guest sends its profile; the host
// sends the board and the profiles of everyone present. Nothing blocks, and nothing is sent outside a session.
#include "mm.h"
#include <algorithm>
#include <atomic>

namespace mm {
namespace {
constexpr int kChannel = 48434, kReliable = 8 | 32, kMost = kMostMessage;       // reliable, restart a broken session
struct alignas(8) Ident { uint8_t b[136]; };
struct Api {
    void* (*messages_of)(); void* (*sockets_of)();
    int (*send)(void*, const void*, const void*, uint32_t, int, int);
    int (*recv)(void*, int, void**, int);
    bool (*accept)(void*, const void*);
    bool (*info)(void*, uint32_t, void*);
    int (*live)(void*, uint32_t, void*, int, void*);
    void (*clear)(void*); void (*set)(void*, uint64_t); uint64_t (*get)(const void*);
    void (*release)(void*);
    void *messages, *sockets;
} g_api;
bool g_on;

struct Link { uint32_t handle; int player; };
Link g_seen[16];
int g_nseen;
ULONGLONG g_seen_at;
struct Peer { int player; uint64_t id; Ident who; ULONGLONG heard, held; int ping; bool pays; size_t took; ULONGLONG took_at; };   // took: bytes read lately
std::vector<Peer> g_peers;
ULONGLONG g_peers_at, g_send_at, g_full_at, g_joined_at, g_host_at;
unsigned g_sent;
bool g_was_online;

using PassFn = uint64_t (*)(uintptr_t, uintptr_t);
PassFn g_pass[2];
void look(uintptr_t net) {
    __try {
        const List l = at<List>(net, off::kPeers);
        int n = 0;
        for (uint64_t i = 0; i < l.n && i < 32 && n < 16; i++) {
            const uintptr_t p = at<uintptr_t>(l.p + i * 8);
            if (!p || at<uint8_t>(p, off::kPeerGone) || at<int>(p, off::kPeerSlot) < 0) continue;
            const uintptr_t link = at<uintptr_t>(p);
            if (!link || at<uintptr_t>(at<uintptr_t>(link), 0x30) != (uintptr_t)ml->game + rva::kSteamLink) continue;
            if (const uint32_t h = at<uint32_t>(link, off::kLinkHandle)) g_seen[n++] = {h, at<int>(p, off::kPeerSlot)};
        }
        g_nseen = n; g_seen_at = GetTickCount64();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_on = false;
        ml->Log(MOD, "fault 0x%08lX reading the session: no sharing until the next start", GetExceptionCode());
    }
}
template <int K> uint64_t on_pass(uintptr_t net, uintptr_t site) {
    const uint64_t r = g_pass[K](net, site);
    if (t7keys::On() && g_on && !g_off && net) look(net);
    return r;
}

Peer* peer(uint64_t id) { for (Peer& p : g_peers) if (p.id == id) return &p; return nullptr; }

void refresh_peers(ULONGLONG ms) {
    std::vector<Peer> now;
    if (ms - g_seen_at < 3000)
        for (int i = 0; i < g_nseen; i++) {
            alignas(8) uint8_t info[1024] = {};
            if (!g_api.info(g_api.sockets, g_seen[i].handle, info)) continue;
            Peer p = {};
            p.player = g_seen[i].player;
            p.id = g_api.get(info);                      // the other end, first in the struct
            if (!p.id) continue;
            if (Peer* had = peer(p.id)) { p.heard = had->heard; p.pays = had->pays; p.held = had->held; p.took = had->took; p.took_at = had->took_at; }
            alignas(8) int live[128] = {};               // SteamNetConnectionRealTimeStatus_t: state, ping
            if (g_api.live(g_api.sockets, g_seen[i].handle, live, 0, nullptr) == 1 && live[1] > 0 && live[1] < 10000) p.ping = live[1];
            g_api.clear(&p.who); g_api.set(&p.who, p.id);
            g_api.accept(g_api.messages, &p.who);
            now.push_back(p);
        }
    g_peers = now;
}

bool copy(void* msg, uint64_t* from, std::string* out) {                       // SteamNetworkingMessage_t: data, size, sender
    const int n = at<int>((uintptr_t)msg, 8);
    *from = g_api.get((uint8_t*)msg + 0x10);
    if (n <= 0 || n > kMost) return false;
    out->assign(at<const char*>((uintptr_t)msg), (size_t)n);
    return true;
}
void receive(uintptr_t site, bool guest, ULONGLONG ms) {
    void* msgs[32];
    const int n = g_api.recv(g_api.messages, kChannel, msgs, 32);
    for (int i = 0; i < n; i++) {
        uint64_t from = 0;
        std::string text;
        const bool ok = copy(msgs[i], &from, &text);
        g_api.release(msgs[i]);
        Peer* p = peer(from);
        Store s;
        if (!ok || !p || (guest && p->player != 0)) continue;
        if (ms - p->took_at > 2000) { p->took_at = ms; p->took = 0; }
        if ((p->took += text.size()) > 2 * kMost || !read_message(text, s)) continue;     // nobody has that much to say
        if (!p->heard) ml->Log(MOD, "player %d has Money Matters too", p->player);
        p->heard = ms;
        if (s.acts.empty()) { p->pays = !s.pay.game.empty(); p->held = s.pay.on ? ms : 0; }        // a cheer says nothing about it
        if (!guest) { if (site) got_guest(s, from); continue; }
        g_host_at = ms;
        std::string host = "the host";
        const List c = at<List>(site, off::kCrew);
        for (uint64_t k = 0; k < c.n && k < 32; k++) if (at<int>(c.p + k * off::kCrewSize) == 0) host = str(c.p + k * off::kCrewSize + 8);
        got_host(s, from, host);
    }
}
}  // namespace

uint64_t net_player(int player) {
    for (const Peer& p : g_peers) if (p.player == player) return p.id;
    return 0;
}
bool net_heard(int player) {
    for (const Peer& p : g_peers) if (p.player == player) return p.heard != 0;
    return false;
}
bool net_pays(int player) {
    for (const Peer& p : g_peers) if (p.player == player) return p.pays && GetTickCount64() - p.heard < 30000;
    return false;
}
bool net_host_silent() {
    const ULONGLONG ms = GetTickCount64();
    if (ms - (g_host_at ? g_host_at : g_joined_at) < 30000) return false;      // also after a rejoin it never answered
    if (g_host_at) { g_host_at = 0; g_joined_at = ms; }
    return true;
}
int net_ping(int player) {
    for (const Peer& p : g_peers) if (p.player == player) return p.ping;
    return 0;
}
void net_act(const Act& a, uint64_t except) {
    if (!g_on || !g_was_online || !g_api.messages) return;
    Store s;
    s.acts.push_back(a);
    const std::string text = write_message(nullptr, {}, &s);
    for (Peer& p : g_peers)
        if (p.id != except && (is_guest() ? p.player == 0 : p.heard != 0))
            g_api.send(g_api.messages, &p.who, text.data(), (uint32_t)text.size(), kReliable, kChannel);
}
// "no" only once it had time to answer
ULONGLONG net_held(const std::string& id) {
    for (const Peer& p : g_peers) if (std::to_string(p.id) == id) return p.held;
    return 0;
}
bool net_may_hear() { return g_on && GetTickCount64() - g_joined_at < 20000; }
bool net_host_has_mod() { return g_host_at || !g_on || GetTickCount64() - g_joined_at < 20000; }

void net_tick(uintptr_t site, bool online, bool guest) {
    if (!g_on) return;
    const ULONGLONG ms = GetTickCount64();
    if (online != g_was_online) { g_was_online = online; g_peers.clear(); g_peers_at = g_send_at = g_full_at = g_host_at = 0; g_joined_at = ms; }
    if (!online) return;
    if (!g_api.messages) {
        g_api.messages = g_api.messages_of(); g_api.sockets = g_api.sockets_of();
        if (!g_api.messages || !g_api.sockets) { g_api.messages = nullptr; return; }
    }
    if (ms >= g_peers_at) { g_peers_at = ms + 250; refresh_peers(ms); }
    receive(site, guest, ms);
    if (ms < g_send_at) return;
    unsigned version = 0;
    if (!net_ready(guest, &version)) return;             // in a moment
    // at most twice a second, big ones less, and only on news, else every 5 s; every 30 s to a host that never answered
    const bool due = ms >= g_full_at, news = version != g_sent;
    g_send_at = ms + 500;
    if (!due && !(news && (!guest || g_host_at))) return;
    if (due) g_full_at = ms + (guest && !g_host_at && ms - g_joined_at > 60000 ? 30000 : 5000);
    g_sent = version;
    const std::string text = net_text(guest);
    g_send_at = ms + send_pause(text.size());            // a host with many full cards would go over what a player's game takes in, and cheers would be lost with it
    for (Peer& p : g_peers)
        if (guest ? p.player == 0 : p.heard && ms - p.heard < 60000)
            g_api.send(g_api.messages, &p.who, text.data(), (uint32_t)text.size(), kReliable, kChannel);
}

void net_say(const std::string& text) {
    if (!g_on || !g_was_online || !g_api.messages) return;
    for (Peer& p : g_peers) if (is_guest() ? p.player == 0 : p.heard != 0) g_api.send(g_api.messages, &p.who, text.data(), (uint32_t)text.size(), kReliable, kChannel);
}
void net_host_left() { g_host_at = g_joined_at = 0; }
void net_rest(bool online) {                             // else Steam keeps them all until it is on again. Another mod may have opened the way for them
    static ULONGLONG next;
    const ULONGLONG ms = GetTickCount64();
    if (!g_on || !online || ms < next) return;
    next = ms + 1000;
    void* const from = g_api.messages ? g_api.messages : g_api.messages_of();
    void* msgs[32];
    for (int n = 32, times = 0; from && n == 32 && times < 8; times++) { n = g_api.recv(from, kChannel, msgs, 32); for (int i = 0; i < n; i++) g_api.release(msgs[i]); }
}
void net_again() {                                       // as if this player had just come in, but who had the mod is told at once
    const ULONGLONG ms = GetTickCount64();
    g_host_at = 0; g_joined_at = ms; g_send_at = g_full_at = 0; g_peers_at = ms + 250;
    for (Peer& p : g_peers) { if (p.heard) p.heard = ms; p.held = 0; p.took = 0; }
}

void net_start() {
    auto get = [](auto& f, const char* name) { return (f = (std::remove_reference_t<decltype(f)>)steam_call(name)) != nullptr; };
    g_on = get(g_api.messages_of, "SteamAPI_SteamNetworkingMessages_SteamAPI_v002") && get(g_api.sockets_of, "SteamAPI_SteamNetworkingSockets_SteamAPI_v012") &&
           get(g_api.send, "SteamAPI_ISteamNetworkingMessages_SendMessageToUser") && get(g_api.recv, "SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel") &&
           get(g_api.accept, "SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser") && get(g_api.info, "SteamAPI_ISteamNetworkingSockets_GetConnectionInfo") && get(g_api.live, "SteamAPI_ISteamNetworkingSockets_GetConnectionRealTimeStatus") &&
           get(g_api.clear, "SteamAPI_SteamNetworkingIdentity_Clear") && get(g_api.set, "SteamAPI_SteamNetworkingIdentity_SetSteamID64") &&
           get(g_api.get, "SteamAPI_SteamNetworkingIdentity_GetSteamID64") && get(g_api.release, "SteamAPI_SteamNetworkingMessage_t_Release");
    if (!g_on) { ml->Log(MOD, "Steam's messages are not there: no sharing with other players"); return; }
    int in = ml->HookCall(MOD, rva::kNetCalls[0], rva::kNetPass, (void*)&on_pass<0>, (void**)&g_pass[0]);
    in += ml->HookCall(MOD, rva::kNetCalls[1], rva::kNetPass, (void*)&on_pass<1>, (void**)&g_pass[1]);
    if (!in) { g_on = false; ml->Log(MOD, "the session cannot be read: no sharing with other players"); }
}
}  // namespace mm
