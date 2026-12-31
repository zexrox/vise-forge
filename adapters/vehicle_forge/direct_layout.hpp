// Read-only PE layout contract for a verified native conversion, independent
// of runner versions and installation paths. No image is loaded by this check.
#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace vehicle_forge {
using Header = std::array<unsigned char,4096>;
struct DirectLayout {
    std::uint32_t original{}, generated{}, stamp{};
    explicit operator bool() const noexcept { return original && generated && stamp; }
};

inline DirectLayout direct_layout(const Header& original, const Header& host) noexcept {
    const auto get = [](const Header& h, std::size_t offset, std::size_t n = 4) {
        std::uint32_t value{};
        if (offset <= h.size() - n) std::memcpy(&value,h.data()+offset,n);
        return value;
    };
    struct Image {
        std::uint32_t count{}, stamp{}, size{}, table{}, preferred{}, high{};
    };
    const auto read = [&](const Header& h) -> Image {
        const auto pe = get(h,60);
        if (get(h,0,2)!=0x5a4d || pe < 64 || pe > h.size()-264 ||
            get(h,pe)!=0x4550 || get(h,pe+4,2)!=0x8664 || get(h,pe+24,2)!=0x20b) return {};
        const auto count=get(h,pe+6,2), opt=get(h,pe+20,2);
        const auto start=pe+24+opt;
        if (opt < 240 || !count || start>h.size() || count>(h.size()-start)/40) return {};
        return {count,get(h,pe+8),get(h,pe+80),start,get(h,pe+48),get(h,pe+52)};
    };
    const auto a=read(original), b=read(host);
    if (!a.count || !a.stamp || !a.size || a.stamp!=b.stamp ||
        a.preferred!=b.preferred || a.high!=b.high || b.count<=a.count ||
        b.size<=a.size || b.size-a.size>128u*1024u*1024u) return {};
    for (std::uint32_t i=0;i<a.count;++i) {
        const auto x=a.table+40*i,y=b.table+40*i;
        // Name, virtual extent and RVA must match for every original section.
        if (std::memcmp(original.data()+x,host.data()+y,16)!=0 ||
            get(original,x+12)>=a.size || get(original,x+8)>a.size-get(original,x+12)) return {};
    }
    bool imports=false, unwind=false, arrays=false;
    auto end=a.size;
    for (auto i=a.count;i<b.count;++i) {
        const auto off=b.table+i*40, va=get(host,off+12), bytes=get(host,off+8);
        if (va<end || va>=b.size || !bytes || bytes>b.size-va) return {};
        const std::string_view name(reinterpret_cast<const char*>(host.data()+off),8);
        if (!name.starts_with(".nv")) return {};
        imports |= name.starts_with(std::string_view(".nvi\0",5));
        unwind |= name.starts_with(std::string_view(".nvpd\0",6));
        arrays |= name.starts_with(std::string_view(".nvsr\0",6));
        end=va+bytes;
    }
    if (!imports || !unwind || !arrays || b.size-end>=4096) return {};
    return {a.size,b.size,b.stamp};
}
} // namespace vehicle_forge
