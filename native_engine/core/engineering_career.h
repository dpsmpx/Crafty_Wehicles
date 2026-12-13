#pragma once
#include "engineering_map_presets.h"
namespace cv::engineering {
using namespace cv::physics;
// Non-security local record identity. Preserve original precedence and
// canonical bytes; dimensions are an exact integer prefilter, never a proof
// of identity. The bounded index retains only size/hash per immutable recipe.
enum class CareerRecipeKind {bridge,delivery,crane,pulse,contract,challenge,race};
struct CareerRecipe {std::string_view key;CareerRecipeKind kind;unsigned nx,nz;};
inline constexpr CareerRecipe career_recipes[]{
    {"bridge",CareerRecipeKind::bridge,9,33},
    {"delivery",CareerRecipeKind::delivery,17,25},
    {"crane",CareerRecipeKind::crane,17,25},
    {"pulse",CareerRecipeKind::pulse,17,25},
    {"mixed_surface",CareerRecipeKind::contract,25,33},
    {"parking",CareerRecipeKind::contract,25,33},
    {"ridge_crossing",CareerRecipeKind::contract,25,33},
    {"switchback_yard",CareerRecipeKind::contract,25,33},
    {"two_cargo",CareerRecipeKind::contract,25,33},
    {"hill_haul",CareerRecipeKind::contract,25,33},
    {"recovery",CareerRecipeKind::contract,25,33},
    {"bridge_freight",CareerRecipeKind::contract,17,33},
    {"high_transfer",CareerRecipeKind::contract,25,33},
    {"combined_patrol",CareerRecipeKind::contract,17,25},
    {"combined_freight",CareerRecipeKind::contract,17,25},
    {"boulder_yard",CareerRecipeKind::contract,33,33},
    {"rock_pass",CareerRecipeKind::contract,65,65},
    {"woodland_trail",CareerRecipeKind::contract,33,33},
    {"forest_expedition",CareerRecipeKind::contract,33,33},
    {"water_proving_ground",CareerRecipeKind::contract,65,65},
    {"highland_basin",CareerRecipeKind::contract,33,33},
    {"ridge_expedition",CareerRecipeKind::contract,33,33},
    {"ravine_freight",CareerRecipeKind::contract,33,33},
    {"quarry_range",CareerRecipeKind::contract,33,33},
    {"combined_outpost",CareerRecipeKind::contract,33,33},
    {"river_valley",CareerRecipeKind::contract,65,65},
    {"river_valley_freight",CareerRecipeKind::contract,65,65},
    {"alpine_pass",CareerRecipeKind::contract,65,65},
    {"alpine_ascent",CareerRecipeKind::contract,65,65},
    {"desert_basin",CareerRecipeKind::contract,65,65},
    {"quarry_terraces",CareerRecipeKind::contract,65,65},
    {"quarry_haul",CareerRecipeKind::contract,65,65},
    {"crossing_basin",CareerRecipeKind::contract,65,65},
    {"crossing_trial",CareerRecipeKind::contract,65,65},
    {"forest_course",CareerRecipeKind::contract,65,65},
    {"forest_range",CareerRecipeKind::contract,65,65},
    {"forest_patrol",CareerRecipeKind::contract,65,65},
    {"engineering",CareerRecipeKind::challenge,9,33},
    {"freight",CareerRecipeKind::challenge,17,25},
    {"training",CareerRecipeKind::challenge,17,25},
    {"engineering_precision",CareerRecipeKind::challenge,25,33},
    {"freight_precision",CareerRecipeKind::challenge,17,25},
    {"training_precision",CareerRecipeKind::challenge,17,25},
    {"sprint",CareerRecipeKind::race,25,33},
    {"slalom",CareerRecipeKind::race,25,33},
    {"endurance",CareerRecipeKind::race,25,33},
    {"dune_rally",CareerRecipeKind::race,33,33},
    {"desert_circuit",CareerRecipeKind::race,65,65},
};
inline std::optional<maps::Definition> career_recipe_map(const CareerRecipe& r){
    switch(r.kind){
        case CareerRecipeKind::bridge:return maps::proving_ground();
        case CareerRecipeKind::delivery:return yard(false);
        case CareerRecipeKind::crane:return yard(true);
        case CareerRecipeKind::pulse:return pulse_yard();
        case CareerRecipeKind::contract:return contract(r.key);
        case CareerRecipeKind::challenge:return career_challenge(r.key);
        case CareerRecipeKind::race:return race_trial(r.key);
    }
    return std::nullopt;
}
inline std::string career_recipe_label(const CareerRecipe& r){
    return (r.kind==CareerRecipeKind::challenge?"challenge_":r.kind==CareerRecipeKind::race?"race_":"")+std::string(r.key);
}
inline std::uint64_t career_hash(std::string_view bytes){
    std::uint64_t hash=14695981039346656037ull;
    for(unsigned char c:bytes){hash^=c;hash*=1099511628211ull;}
    return hash;
}
inline std::string career_identity(std::string_view key,std::uint64_t hash){
    const char* hex="0123456789abcdef";
    std::string suffix(16,'0');
    for(std::size_t i=16;i>0;--i){suffix[i-1]=hex[hash&15u];hash>>=4;}
    return std::string(key)+"_"+suffix;
}
struct CareerLookupWork {std::size_t index_builds{},exact_compares{},recipe_builds{};};
struct CareerFingerprint {
    std::once_flag ready;
    std::size_t size{};
    std::uint64_t hash{};
    bool valid{};
};
inline std::string career_map_id(const maps::Definition& map,CareerLookupWork* work=nullptr){
    if(work)*work={};
    const auto bytes=maps::encode(map);if(!bytes)return {};
    const auto hash=career_hash(*bytes);
    static std::array<CareerFingerprint,std::size(career_recipes)> index{};
    for(std::size_t i=0;i<std::size(career_recipes);++i){
        const auto& recipe=career_recipes[i];
        if(recipe.nx!=map.terrain.nx||recipe.nz!=map.terrain.nz)continue;
        auto& entry=index[i];
        // Reuse temporary canonical bytes if this call initializes the slot.
        // On a warm hit regenerate just the candidate for exact comparison.
        std::optional<std::string> candidate_bytes;
        const auto generate=[&]{
            if(work)++work->recipe_builds;
            if(auto candidate=career_recipe_map(recipe))candidate_bytes=maps::encode(*candidate);
        };
        std::call_once(entry.ready,[&]{
            if(work)++work->index_builds;
            generate();
            if(candidate_bytes){
                entry.size=candidate_bytes->size();
                entry.hash=career_hash(*candidate_bytes);
                entry.valid=true;
            }
        });
        if(!entry.valid||entry.size!=bytes->size()||entry.hash!=hash)continue;
        if(!candidate_bytes)generate();
        if(work)++work->exact_compares;
        // A hash collision can never give a custom map an official label.
        if(candidate_bytes&&*candidate_bytes==*bytes)return career_identity(career_recipe_label(recipe),hash);
    }
    return career_identity("custom",hash);
}
// Advisory recommendations only for exact official expedition identities.
// Custom maps (including modified official maps) never inherit this advice.
struct ExpeditionAdvice {std::string_view preset,hint;};
inline ExpeditionAdvice expedition_advice(std::string_view identity){
    const auto suffix=identity.rfind('_');
    if(suffix==std::string_view::npos||identity.size()-suffix-1!=16)return {};
    const auto key=identity.substr(0,suffix);
    if(key=="river_valley_freight"||key=="quarry_haul")
        return {"tow","Attach the rear winch at the loading bay; stop before unloading."};
    if(key=="forest_range"||key=="forest_patrol")
        return {"patrol_rover","Use the separate left and right pulse groups; stop beside targets."};
    if(key=="crossing_trial"||key=="crossing_basin")
        return {"offroad","Use the graded bridge approaches and the shallow marked ford."};
    if(key=="alpine_ascent"||key=="alpine_pass")
        return {"offroad","Follow the gravel serpentine; allow the motor to cool on long climbs."};
    if(key=="race_desert_circuit"||key=="desert_basin")
        return {"offroad","Follow the gravel circuit and brake before tight turns."};
    if(key=="river_valley"||key=="quarry_terraces"||key=="forest_course")
        return {"offroad","Explore the clear driving corridors and vary speed with terrain."};
    return {};
}
struct Lesson {
    std::string_view key,preset_key;
    maps::Definition map;
};
inline std::optional<Lesson> lesson(std::string_view key){
    maps::Definition d;
    if(key=="drive"){
        auto& t=d.terrain;t.nx=t.nz=17;t.x=t.z=-16;t.spacing=2;
        t.heights.assign(17*17,0);t.materials.assign(16*16,Surface::asphalt);
        d.goals={{0,{0,1,4},2,3,100,0},{0,{0,1,9},2.5,3,0.8,0.5}};
        d.time_limit=120;
        return Lesson{"drive","rover",std::move(d)};
    }
    if(key=="reverse"||key=="steering"){
        auto& t=d.terrain;t.nx=t.nz=25;t.x=t.z=-24;t.spacing=2;
        t.heights.assign(25*25,0);t.materials.assign(24*24,Surface::asphalt);
        d.time_limit=180;
        if(key=="reverse"){
            // Behind the starting cab, then back to the original position.
            d.goals={{0,{0,1,-5},1.8,2,2,0},
                     {0,{0,1,-10},1.8,2,0.5,1},
                     {0,{0,1,0},2,2,0.5,1}};
            return Lesson{"reverse","rover",std::move(d)};
        }
        // Physical barriers plus offset targets teach steering and braking.
        d.objects={{{1000,PropKind::container,{0,1,7},{2,1,0.75},100,{}},true},
                   {{1001,PropKind::container,{0,1,15},{2,1,0.75},100,{}},true}};
        d.goals={{0,{-5,1,7},2.5,2,3,0},
                 {0,{5,1,15},2.5,2,3,0},
                 {0,{0,1,21},2,2,0.5,1}};
        return Lesson{"steering","rover",std::move(d)};
    }
    if(key=="cargo")return Lesson{"cargo","tow",yard(false)};
    if(key=="target"){
        d=pulse_yard();d.targets={{1002,25,100}};d.time_limit=120;
        return Lesson{"target","pulse_rover",std::move(d)};
    }
    return std::nullopt;
}
}
