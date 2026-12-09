#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace cv::render {
// Stable internal layer numbers; not part of blueprints or network data.
enum class Material : unsigned {legacy,painted,metal,rubber,glass,grille,plastic,wood,cable,foliage,asphalt,grass,gravel,mud,ice,sand,water,count};
inline constexpr unsigned material_size=64;
inline constexpr unsigned material_layers=static_cast<unsigned>(Material::count);
inline constexpr std::size_t material_pixels=material_size*material_size;
using MaterialPixels=std::array<std::uint8_t,material_pixels*material_layers>;
// Original deterministic repeatable grayscale tiles. Layer zero is byte
// identical to the previous texture, including its original seed.
// Other layers are periodic in both axes; each has its own mip chain.
inline MaterialPixels material_pixels_data(){
    MaterialPixels out{};
    std::uint32_t seed=0x5d931a7bu;
    for(std::size_t p=0;p<material_pixels;++p){
        seed=1664525u*seed+1013904223u;
        out[p]=static_cast<std::uint8_t>(64u+(seed>>25));
        const unsigned x=static_cast<unsigned>(p%material_size),y=static_cast<unsigned>(p/material_size);
        const unsigned n=(seed>>24)&31u;
        const auto put=[&](Material material,unsigned value){
            out[static_cast<unsigned>(material)*material_pixels+p]=static_cast<std::uint8_t>(value);
        };
        put(Material::painted,116+n);
        put(Material::metal,88+((y%8)<2?42:16)+n);
        put(Material::rubber,70+(((x+y)%8)<2?45:0)+n);
        put(Material::glass,132+(((x+y)%32)<3?34:0)+(n/4));
        put(Material::grille,(x%8<3||y%16<2)?184:48+n);
        put(Material::plastic,105+((x%4==0&&y%4==0)?25:0)+n);
        // Longitudinal wood grain with periodically meandering bands and
        // braided wire laid in opposite diagonal strands. Integer periods
        // divide the tile dimensions, including the wrap boundary.
        const unsigned bend=(y<32?y:64-y)/4;
        const unsigned grain=(x+bend)%16;
        put(Material::wood,grain<2?60+n:grain<5?108+n:156+n);
        const unsigned strand=(x+2*y)%16,cross=(x+64-2*(y%32))%16;
        put(Material::cable,strand<4||cross<4?164+n:65+n);
        // Original periodic needle/leaf clusters with a fine vein pattern.
        // Existing layers, including the legacy RNG sequence, are unchanged.
        const unsigned leaf=(x+2*y)%16,vein=(2*x+64-y)%16;
        put(Material::foliage,leaf<3?74+n:vein<2?168+n:108+n+((x/8+y/8)%2)*20);
        // Original seamless-period tiles. Wrapped coordinates keep the
        // spatial pattern periodic; the fine deterministic grain is shared.
        const unsigned cx=x%8,cy=y%8;
        const unsigned pebble=(cx-4u)*(cx-4u)+(cy-4u)*(cy-4u);
        const unsigned ripple=(y+(x<32?x:64-x)/8)%16;
        const unsigned crack=(x+2*y)%32;
        put(Material::asphalt,108+n+((x^y)%7==0?30:0));
        put(Material::grass,82+n+((x+3*y)%8<3?55:15));
        put(Material::gravel,pebble<10?146+n:pebble<16?108+n:65+n);
        put(Material::mud,90+n/2+((x/8+y/8)%2)*28+(ripple<4?18:0));
        put(Material::ice,crack==0||(2*x+64-y)%32==0?190+n/2:136+n/2);
        put(Material::sand,110+n/2+(ripple<3?38:ripple<7?23:0));
        put(Material::water,110+n/4+(ripple<2?36:ripple<6?18:0));
    }
    return out;
}
} // namespace cv::render
