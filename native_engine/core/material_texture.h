#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace cv::render {
// Stable internal layer numbers; not part of blueprints or network data.
enum class Material : unsigned {legacy,painted,metal,rubber,glass,grille,plastic,count};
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
    }
    return out;
}
} // namespace cv::render
