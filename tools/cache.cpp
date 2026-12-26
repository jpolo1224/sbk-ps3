// cache <trace.bin> <map.bin> [instructions a picture] [most]: what a PS3's caches make of what the game's code runs and touches.
// trace.bin comes from a program made with LIFT_TRACE (ps3/src/runtime.cpp), map.bin from the converter (address, place in our code).
// The PS3's processor: 32 KB for code (2 ways), 32 KB for data (4 ways, stores go through), 512 KB for both (8 ways), lines of 128 bytes.
// Memory is some 500 cycles away, the large cache 40; a store waits only when the queue is full, so it is counted by itself.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
using namespace std; using u32 = uint32_t; using u64 = uint64_t;
struct Cache {
    u32 sets, ways; vector<u32> tag; vector<u64> used; u64 now = 0;
    Cache(u32 size, u32 w) : sets(size / 128 / w), ways(w), tag(size / 128, ~0u), used(size / 128, 0) {}
    bool touch(u32 line, bool take) {
        u32* t = &tag[line % sets * ways]; u64* u = &used[line % sets * ways]; u32 old = 0; now++;
        for (u32 i = 0; i < ways; i++) { if (t[i] == line) { u[i] = now; return true; } if (u[i] < u[old]) old = i; }
        if (take) { t[old] = line; u[old] = now; } return false;
    }
};
static u32 be(const uint8_t* p) { return u32(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static vector<uint8_t> file(const char* n) { vector<uint8_t> v; FILE* f = fopen(n, "rb"); if (!f) { fprintf(stderr, "no %s\n", n); exit(1); } uint8_t b[65536]; size_t k; while ((k = fread(b, 1, sizeof b, f))) v.insert(v.end(), b, b + k); fclose(f); return v; }
struct Of { u64 runs = 0, code1 = 0, code2 = 0, data1 = 0, data2 = 0, store2 = 0; double cost() const { return double(code2 + data2) * 500 + double(code1 + data1) * 40; } };
int main(int c, char** v) {
    if (c < 3) return 1;
    const auto t = file(v[1]), m = file(v[2]); const double each = c > 3 ? atof(v[3]) : 0; const int most = c > 4 ? atoi(v[4]) : 30;
    map<u32, pair<u32, pair<u32, u32>>> block; vector<uint8_t> is_store;   // where a block begins: its place in our code, its length there and in the game's
    vector<pair<u32, u32>> all; vector<u32> words; for (size_t i = 0; i + 12 <= m.size(); i += 12) all.push_back({be(&m[i]), be(&m[i + 4])}), words.push_back(be(&m[i + 8]));
    for (size_t i = 0; i < all.size();) { size_t k = i + 1; while (k < all.size() && !(all[k].second & 1)) k++; const u32 from = all[i].second & ~1u, to = (all[k - 1].second & ~1u) + 4 * words[k - 1]; block[all[i].first] = {from, {to - from, u32(k - i)}}; i = k; }
    Cache I(32 << 10, 2), D(32 << 10, 4), L(512 << 10, 8); const u32 n = u32(t.size() / 4 - 1), at = be(&t[0]) / 4;
    map<u32, Of> by; map<u32, pair<u64, u64>> where; Of sum; u64 ran = 0, unknown = 0; map<u32, u64> calls; Of* cur = &sum; Of none; double warm = .25, clock = 0; map<pair<u32, u32>, u64> single; map<u32, double> asked; u64 asks = 0, fresh = 0, late = 0; double lateBy = 0; u32 block_ = 0, nth = 0;
    map<pair<u32, u32>, vector<int>> tried; if (const char* f = getenv("ASK")) if (FILE* a = fopen(f, "r")) { unsigned b, k; int by; while (fscanf(a, "%x %u %d", &b, &k, &by) == 3) tried[{b, k}].push_back(by); fclose(a); }   // block, which of its accesses, how far on
    for (int turn = 0; turn < 1; turn++) for (u32 q = 0; q < n; q++) {
        const u32 x = be(&t[4 + 4 * ((at + q) % n)]); const bool count = q > n * warm; if (!x) continue;
        if (x >> 24 == 0x7F) { if (count) calls[x & 0xFFFFFF]++; continue; }
        if (x >> 30 == 1) {     // only asked for: it comes while the game goes on
            const u32 l = (x ^ 0xC0000000u) >> 7; if (count) asks++; if (D.touch(l, true)) continue; const bool two = L.touch(l, true); if (count && !two) fresh++; asked[l] = clock + (two ? 40 : 500); continue; }
        if (!(x >> 31)) {
            const u32 pc = x | 0x80000000u; block_ = pc; nth = 0; auto b = block.find(pc); if (b == block.end()) { unknown++; cur = &none; continue; }
            cur = count ? &by[pc] : &none; const u32 from = 0x10000000u + b->second.first, len = b->second.second.first;
            clock += 2.2 * b->second.second.second; if (count) { ran += b->second.second.second; cur->runs++; }
            for (u32 l = from >> 7; l <= (from + max(len, 4u) - 1) >> 7; l++) if (!I.touch(l, true)) { if (L.touch(l, true)) cur->code1++; else cur->code2++; }
        } else {
            const u32 l = x >> 7; nth++;
            if (auto w = tried.find({block_, nth}); w != tried.end()) for (int by : w->second) {     // as if the game's code asked for it here
                const u32 a = (x + by) >> 7; if (count) asks++; if (D.touch(a, true)) continue; const bool two = L.touch(a, true); if (count && !two) fresh++; asked[a] = clock + (two ? 40 : 500); }
            if (D.touch(l, true)) { auto a = asked.find(l); if (a != asked.end()) { if (a->second > clock) { if (count) { late++; lateBy += a->second - clock; } clock = a->second; } asked.erase(a); } continue; }
            if (L.touch(l, true)) { cur->data1++; clock += 40; continue; } cur->data2++; clock += 500; if (count) { where[x >> 16].first++; single[{block_, nth}]++; }
        }
    }
    for (auto& b : by) { sum.runs += b.second.runs; sum.code1 += b.second.code1; sum.code2 += b.second.code2; sum.data1 += b.second.data1; sum.data2 += b.second.data2; }
    const double pics = each ? double(ran) / each : 1;
    printf("%llu instructions of the game (%.2f pictures), %llu pieces not known\n", (unsigned long long)ran, pics, (unsigned long long)unknown);
    printf("a picture: code %.0f from the large cache, %.0f from memory; data %.0f from the large cache, %.0f from memory: about %.2f ms of waiting\n", sum.code1 / pics, sum.code2 / pics, sum.data1 / pics, sum.data2 / pics, sum.cost() / pics / 3.2e6);
    if (asks) printf("asked for ahead %.0f times, %.0f of them from memory; %.0f not there yet, %.2f ms of waiting for those\n", asks / pics, fresh / pics, late / pics, lateBy / pics / 3.2e6);
    if (getenv("SINGLE")) { vector<pair<u64, pair<u32, u32>>> z; for (auto& e : single) z.push_back({e.second, e.first}); sort(z.rbegin(), z.rend()); for (int k = 0; k < most && k < int(z.size()); k++) printf("%08X %u %llu %llu\n", z[k].second.first, z[k].second.second, (unsigned long long)z[k].first, (unsigned long long)by[z[k].second.first].runs); return 0; }
    vector<pair<double, u32>> o; for (auto& b : by) o.push_back({b.second.cost(), b.first}); sort(o.rbegin(), o.rend());
    for (int k = 0; k < most && k < int(o.size()); k++) { const Of& b = by[o[k].second]; printf("%5.1f%%  %08X  %7.0f times  code %5.0f + %4.0f  data %5.0f + %4.0f\n", 100 * o[k].first / sum.cost(), o[k].second, b.runs / pics, b.code1 / pics, b.code2 / pics, b.data1 / pics, b.data2 / pics); }
    vector<pair<u64, u32>> w; for (auto& b : where) w.push_back({b.second.first, b.first}); sort(w.rbegin(), w.rend()); printf("data from memory, by 64 KB:"); for (int k = 0; k < 16 && k < int(w.size()); k++) printf(" %04X:%.0f", w[k].second, w[k].first / pics); puts("");
}
