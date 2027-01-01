// 复刻 kerning_em fmt2 路径（修复后偏移），对照 A(36)/V(57)
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <map>
static std::vector<uint8_t> d;
static uint16_t rd16(size_t o){ if (o+2 > d.size()) return 0; return (uint16_t)((d[o]<<8)|d[o+1]); }
static uint32_t rd32(size_t o){ if (o+4 > d.size()) return 0; return ((uint32_t)d[o]<<24)|((uint32_t)d[o+1]<<16)|((uint32_t)d[o+2]<<8)|d[o+3]; }
static int16_t rdi16(size_t o){ return (int16_t)rd16(o); }
static int cov_idx(size_t off, uint16_t gid) {
    uint16_t fmt = rd16(off), n = rd16(off+2);
    if (fmt == 1) {
        size_t lo = 0, hi = n;
        while (lo < hi) { size_t m = (lo+hi)/2; if (rd16(off+4+m*2) < gid) lo = m+1; else hi = m; }
        if (lo < n && rd16(off+4+lo*2) == gid) return (int)lo;
        return -1;
    }
    if (fmt == 2) {
        size_t lo = 0, hi = n;
        while (lo < hi) { size_t m = (lo+hi)/2; size_t r = off+4+m*6; if (rd16(r+2) < gid) lo = m+1; else hi = m; }
        if (lo < n) { size_t r = off+4+lo*6; uint16_t s = rd16(r), e = rd16(r+2);
            if (gid >= s && gid <= e) return (int)rd16(r+4) + (int)(gid - s); }
        return -1;
    }
    return -1;
}
static uint16_t cls(size_t off, uint16_t gid) {
    uint16_t fmt = rd16(off);
    if (fmt == 1) {
        uint16_t s = rd16(off+2), n = rd16(off+4);
        if (gid >= s && gid < (uint32_t)s + n) return rd16(off+6+(size_t)(gid-s)*2);
        return 0;
    }
    if (fmt == 2) {
        uint16_t n = rd16(off+2);
        size_t lo = 0, hi = n;
        while (lo < hi) { size_t m = (lo+hi)/2; size_t r = off+4+m*6; if (rd16(r+2) < gid) lo = m+1; else hi = m; }
        if (lo < n) { size_t r = off+4+lo*6; if (gid >= rd16(r) && gid <= rd16(r+2)) return rd16(r+4); }
        return 0;
    }
    return 0;
}
static size_t vr_size(uint16_t f){ size_t n=0; for (int b=0;b<16;++b) if (f>>b&1) ++n; return n*2; }
static size_t vf_off(uint16_t f, int bit){ int c=0; for (int b=0;b<bit;++b) if (f>>b&1) ++c; return (size_t)c*2; }
int main() {
    FILE* fp = fopen("C:/Windows/Fonts/times.ttf","rb");
    fseek(fp,0,SEEK_END); long n; n = ftell(fp); fseek(fp,0,SEEK_SET);
    d.resize(n); fread(d.data(),1,n,fp); fclose(fp);
    uint16_t num = rd16(4);
    size_t gpos = 0;
    for (uint16_t i = 0; i < num; ++i)
        if (!memcmp(&d[12+i*16], "GPOS", 4)) gpos = rd32(12+i*16+8);
    size_t fl = gpos + rd16(gpos+6), ll = gpos + rd16(gpos+8);
    std::vector<uint16_t> lks;
    uint16_t fc = rd16(fl);
    for (uint16_t fi = 0; fi < fc; ++fi) {
        size_t rec = fl + 2 + fi*6;
        if (memcmp(&d[rec], "kern", 4)) continue;
        size_t feat = fl + rd16(rec+4);
        for (uint16_t k = 0; k < rd16(feat+2); ++k) lks.push_back(rd16(feat+4+k*2));
    }
    uint16_t lc = rd16(ll);
    printf("kern lookups:"); for (uint16_t x : lks) printf(" %u", x); printf("\n");
    for (uint16_t li : lks) {
        if (li >= lc) continue;
        size_t lk = ll + rd16(ll+2+li*2);
        uint16_t type = rd16(lk), sc = rd16(lk+4);
        if (type != 2 && type != 9) continue;
        for (uint16_t si = 0; si < sc; ++si) {
            size_t sub = lk + rd16(lk+6+si*2);
            uint16_t it = type;
            if (it == 9) {
                if (rd16(sub) != 1) continue;
                it = rd16(sub+2);
                if (it != 2) continue;
                sub += rd32(sub+4);
            }
            uint16_t fmt = rd16(sub);
            if (fmt != 2) continue;
            size_t cov = sub + rd16(sub+2);
            size_t cd1 = sub + rd16(sub+8), cd2 = sub + rd16(sub+10);
            uint16_t c2c = rd16(sub+16);
            uint16_t vf1 = rd16(sub+4), vf2 = rd16(sub+6);
            int ai = cov_idx(cov, 36);
            printf("lookup %u fmt2: vf1=%04x vf2=%04x c2c=%u A_cov=%d A_c1=%u V_c2=%u stride=%zu\n",
                   li, vf1, vf2, c2c, ai, cls(cd1,36), cls(cd2,57),
                   vr_size(vf1)+vr_size(vf2));
            if (ai < 0) continue;
            uint16_t c1 = cls(cd1,36), c2 = cls(cd2,57);
            if (c1 >= rd16(sub+14) || c2 >= c2c) { printf("  out of range\n"); continue; }
            size_t rec = sub+16 + (size_t)c1*c2c*(vr_size(vf1)+vr_size(vf2)) + (size_t)c2*(vr_size(vf1)+vr_size(vf2)) + vf_off(vf1,2);
            printf("  xAdvance(raw)=%d -> em=%.4f\n", rdi16(rec), (float)rdi16(rec)/rd16((size_t)0*0+18));
            // upem from head
            // find head
            for (uint16_t i2 = 0; i2 < num; ++i2)
                if (!memcmp(&d[12+i2*16], "head", 4)) {
                    size_t head = rd32(12+i2*16+8);
                    printf("  em=%.4f (upem=%u)\n", (float)rdi16(rec)/rd16(head+18), rd16(head+18));
                }
        }
    }
    return 0;
}
