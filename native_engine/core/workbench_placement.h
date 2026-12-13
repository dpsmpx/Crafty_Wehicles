#pragma once
// Inline definitions included after Workbench is declared.
namespace cv::editor {
inline void Workbench::invalidate(){placement_pending_.reset();group_candidate_.reset();group_base_.reset();group_preview_copy_=false;group_preview_erase_=false;group_removed_.clear();dirty_=true;}

inline std::string Workbench::stage_group(const std::set<Selection>& selection,Cell delta,bool copy,unsigned rotation,Cell pivot){
        invalidate();
        auto candidate=editor_;
        const auto result=candidate.transform_group(selection,delta,copy,rotation,pivot);
        if(result!=Fault::none)return std::string("Group preview rejected: ")+fault_text(result);
        if(candidate.design()==editor_.design())return "Group transform has no changes";
        group_base_=editor_.design();group_candidate_=std::move(candidate);group_preview_copy_=copy;
        return "Group preview ready; confirm to apply";
    }

inline std::string Workbench::stage_erase(){
        if(placement_pending_)return "Confirm or cancel placement first";
        auto selection=group_;if(selection.empty()&&selected_)selection.insert(*selected_);
        if(selection.empty())return "Select an element first";
        invalidate();
        auto candidate=editor_;
        const auto result=candidate.erase_group(selection);
        if(result!=Fault::none)return std::string("Group preview rejected: ")+fault_text(result);
        const auto& before=editor_.design();const auto& after=candidate.design();
        if(before==after)return "Group transform has no changes";
        bool cab=false;
        const auto removed=[&](const auto& old,const auto& next,ObjectKind kind){
            std::set<Id> remaining;for(const auto& item:next)remaining.insert(item.id);
            unsigned count=0;for(const auto& item:old)if(!remaining.contains(item.id)){
                group_removed_.insert({kind,item.id});++count;
            }
            return count;
        };
        const auto parts=removed(before.blocks.parts,after.blocks.parts,ObjectKind::part);
        const auto nodes=removed(before.nodes,after.nodes,ObjectKind::node);
        const auto beams=removed(before.beams,after.beams,ObjectKind::beam);
        const auto flex=removed(before.flex,after.flex,ObjectKind::flex);
        for(const auto& part:before.blocks.parts)if(part.kind=="cab"&&group_removed_.contains({ObjectKind::part,part.id}))cab=true;
        group_base_=before;group_candidate_=std::move(candidate);group_preview_erase_=true;dirty_=true;
        return "GROUP ERASE1\t"+std::to_string(parts)+"\t"+std::to_string(nodes)+"\t"+
            std::to_string(beams)+"\t"+std::to_string(flex)+"\t"+std::to_string(cab);
    }

inline std::string Workbench::stage_placement(Cell at){
        placement_pending_=at;placement_fault_=editor_.placement_fault(part_,at,orientation_,mirror_);dirty_=true;
        return placement_fault_==Fault::none?"Preview ready; choose PLACE":std::string("Placement rejected: ")+fault_text(placement_fault_);
    }

inline std::string Workbench::confirm_placement(){
        if(tool_!=Tool::part||!placement_pending_)return "No placement preview";
        const auto at=*placement_pending_;
        const auto result=place(at);
        if(result==Fault::none)invalidate();
        else{placement_fault_=result;dirty_=true;}
        return fault_text(result);
    }

inline std::string Workbench::tap_place(Cell at){return precise_placement_?stage_placement(at):apply(place(at));}

inline void Workbench::clear_selection(){selected_.reset();beam_start_.reset();group_.clear();invalidate();}

inline std::string Workbench::apply(Fault f){
        if(f==Fault::none){invalidate();return "OK";}
        return fault_text(f);
    }

inline Fault Workbench::place(Cell p){return mirror_?editor_.add_mirrored(part_,p,orientation_):editor_.add_part(part_,p,orientation_);}
} // namespace cv::editor
