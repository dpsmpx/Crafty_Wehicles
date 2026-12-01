#pragma once
#include "frame_json.h"
namespace cv::net {
// A patch is the difference between a retained canonical base and a proposed
// draft. Merge by stable element ID, not array index. Identical concurrent
// changes are idempotent; different edits of one element conflict.
template<class T>
bool merge_elements(const std::vector<T>& base,const std::vector<T>& local,const std::vector<T>& remote,std::vector<T>& out){
    std::map<frame::Id,std::array<const T*,3>> rows;
    const auto index=[&](const std::vector<T>& list,unsigned column){
        for(const auto& item:list){auto& row=rows[item.id];if(row[column])return false;row[column]=&item;}
        return true;
    };
    if(!index(base,0)||!index(local,1)||!index(remote,2))return false;
    const auto same=[](const T* a,const T* b){return (!a&&!b)||(a&&b&&*a==*b);};
    for(const auto& [id,row]:rows){
        (void)id;
        const auto* b=row[0];const auto* l=row[1];const auto* r=row[2];
        const T* selected=nullptr;
        if(same(l,b))selected=r;
        else if(same(r,b)||same(l,r))selected=l;
        else return false;
        if(selected)out.push_back(*selected);
    }
    return true;
}
inline std::optional<frame::Design> merge_drafts(const frame::Design& base,const frame::Design& local,const frame::Design& remote){
    frame::Design candidate,canonical;
    if(!merge_elements(base.blocks.parts,local.blocks.parts,remote.blocks.parts,candidate.blocks.parts)||
       !merge_elements(base.nodes,local.nodes,remote.nodes,candidate.nodes)||
       !merge_elements(base.beams,local.beams,remote.beams,candidate.beams)||
       !merge_elements(base.flex,local.flex,remote.flex,candidate.flex))return std::nullopt;
    candidate.blocks.next_id=std::max({base.blocks.next_id,local.blocks.next_id,remote.blocks.next_id});
    // Individually independent changes can still overlap spatially or
    // remove a referenced port/node. Validate the entire transaction.
    if(frame::replace(canonical,std::move(candidate))!=frame::Fault::none)return std::nullopt;
    return canonical;
}
// Remap only colliding newly added IDs, never existing elements.
template<class T>
bool remap_additions(const std::vector<T>& base,std::vector<T>& local,const std::vector<T>& remote,std::map<frame::Id,frame::Id>& remap){
    std::set<frame::Id> original;
    std::map<frame::Id,const T*> current;
    frame::Id highest=0;
    for(const auto& item:base){original.insert(item.id);highest=std::max(highest,item.id);}
    for(const auto& item:remote){current.emplace(item.id,&item);highest=std::max(highest,item.id);}
    for(const auto& item:local)highest=std::max(highest,item.id);
    for(auto& item:local){
        auto it=current.find(item.id);
        if(original.contains(item.id)||it==current.end()||item==*it->second)continue;
        if(highest>=100000000)return false;
        const auto id=++highest;remap.emplace(item.id,id);item.id=id;
    }
    return true;
}
inline std::optional<frame::Design> merge_with_new_ids(const frame::Design& base,frame::Design local,const frame::Design& remote){
    std::map<frame::Id,frame::Id> parts,nodes,beams,flex;
    if(!remap_additions(base.blocks.parts,local.blocks.parts,remote.blocks.parts,parts))return std::nullopt;
    for(auto& p:local.blocks.parts)local.blocks.next_id=std::max(local.blocks.next_id,p.id+1);
    const auto rewrite=[](frame::Id& id,const auto& mapping){auto it=mapping.find(id);if(it!=mapping.end())id=it->second;};
    for(auto& node:local.nodes)if(node.port)rewrite(node.port->part,parts);
    if(!remap_additions(base.nodes,local.nodes,remote.nodes,nodes))return std::nullopt;
    for(auto& beam:local.beams){rewrite(beam.a,nodes);rewrite(beam.b,nodes);}
    for(auto& link:local.flex){rewrite(link.a,nodes);rewrite(link.b,nodes);}
    if(!remap_additions(base.beams,local.beams,remote.beams,beams)||!remap_additions(base.flex,local.flex,remote.flex,flex))return std::nullopt;
    return merge_drafts(base,local,remote);
}
}
