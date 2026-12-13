#pragma once
// Inline definitions included after World is declared.
namespace cv::physics {
    // Replacement retains the old ID for exactly one fragment. Joint indices
    // are stable. Explicit endpoint bindings refer to the original part ports.
    // Unidentified external links are released rather than guessed.
inline bool World::replace_body(BodyId old,std::vector<std::pair<BodyId,Body>> pieces,const std::vector<JointBinding>& bindings,const std::vector<FlexBinding>& flexible){
        auto* source=body(old);
        if(!source||pieces.empty()||bodies_.size()-1+pieces.size()>64)return false;
        std::set<BodyId> ids;
        for(const auto& [id,p]:pieces)
            if(!id||!ids.insert(id).second||(id!=old&&!id_available(id))||p.local_cells().empty()||p.inverse_mass()<=0)return false;
        if(!ids.contains(old))return false;
        std::map<std::pair<bool,std::size_t>,JointBinding> mapping;
        for(const auto& j:bindings){
            if(j.index>=(j.actuator?actuators_.size():pins_.size())||!mapping.emplace(std::pair{j.actuator,j.index},j).second)return false;
            BodyId a=j.actuator?actuators_[j.index].a:pins_[j.index].a,b=j.actuator?actuators_[j.index].b:pins_[j.index].b;
            if(a!=old&&b!=old)return false;
            if((a==old?!ids.contains(j.a):a!=j.a)||(b==old?!ids.contains(j.b):b!=j.b))return false;
        }
        std::map<std::pair<bool,std::size_t>,FlexBinding> flex_mapping;
        for(const auto& j:flexible){
            if(j.index>=(j.rope?ropes_.size():springs_.size())||!flex_mapping.emplace(std::pair{j.rope,j.index},j).second)return false;
            const BodyId a=j.rope?ropes_[j.index].a:springs_[j.index].a,b=j.rope?ropes_[j.index].b:springs_[j.index].b;
            if(a!=old&&b!=old)return false;
            if((a==old?!ids.contains(j.a):a!=j.a)||(b==old?!ids.contains(j.b):b!=j.b))return false;
        }
        // Copy only persistent topology; contact constraints contain raw pointers.
        auto next_pins=pins_;
        auto next_actuators=actuators_;
        auto next_ropes=ropes_;
        auto next_springs=springs_;
        const auto target=[&](BodyId id)->const Body&{for(const auto& [key,p]:pieces)if(key==id)return p;return bodies_.at(id);};
        const auto remap=[&](auto& joint,bool actuator,std::size_t index){
            if(joint.broken||(joint.a!=old&&joint.b!=old))return;
            auto it=mapping.find({actuator,index});
            if(it==mapping.end()||it->second.broken){joint.broken=true;return;}
            if(joint.a==old){joint.local_a=target(it->second.a).local_point(source->point_from_local(joint.local_a));joint.a=it->second.a;}
            if(joint.b==old){joint.local_b=target(it->second.b).local_point(source->point_from_local(joint.local_b));joint.b=it->second.b;}
            if(joint.a==joint.b)joint.broken=true;
        };
        for(std::size_t i=0;i<next_pins.size();++i)remap(next_pins[i],false,i);
        for(std::size_t i=0;i<next_actuators.size();++i)remap(next_actuators[i],true,i);
        const auto remap_flex=[&](auto& joint,bool rope,std::size_t index){
            if(joint.broken||(joint.a!=old&&joint.b!=old))return;
            auto it=flex_mapping.find({rope,index});
            if(it==flex_mapping.end()){joint.broken=true;return;}
            if(joint.a==old){joint.local_a=target(it->second.a).local_point(source->point_from_local(joint.local_a));joint.a=it->second.a;}
            if(joint.b==old){joint.local_b=target(it->second.b).local_point(source->point_from_local(joint.local_b));joint.b=it->second.b;}
            if(joint.a==joint.b)joint.broken=true;
        };
        for(std::size_t i=0;i<next_ropes.size();++i)remap_flex(next_ropes[i],true,i);
        for(std::size_t i=0;i<next_springs.size();++i)remap_flex(next_springs[i],false,i);
        contacts_.clear();
        for(auto& [id,p]:pieces)bodies_.insert_or_assign(id,std::move(p));
        pins_=std::move(next_pins);actuators_=std::move(next_actuators);ropes_=std::move(next_ropes);springs_=std::move(next_springs);
        return true;
    }
} // namespace cv::physics
