#include "workbench.h"
#include <iostream>
#include <cstdlib>
namespace e=cv::editor;
namespace f=cv::frame;
namespace d=cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    for(unsigned yaw=0;yaw<24;++yaw){
        e::Editor mirror;
        check(mirror.add_mirrored("block",{3,2,1},yaw)==f::Fault::none,"mirror all orientations");
        const auto& parts=mirror.design().blocks.parts;check(parts.size()==2&&parts[1].anchor.x==-3,"reflected anchor");
        auto a=d::bases[parts[0].yaw],b=d::bases[parts[1].yaw];
        check(b.z==d::Cell{-a.z.x,a.z.y,a.z.z}&&b.y==d::Cell{-a.y.x,a.y.y,a.y.z},"reflected orientation");
    }
    e::Editor ed;
    check(ed.add_mirrored("block",{2,0,0},0)==f::Fault::none,"pair");
    check(ed.add_part("block",{-3,0,0})==f::Fault::none,"obstacle");
    const auto before=ed.design();
    check(ed.placement_fault("block",{3,0,0},0,true)!=f::Fault::none&&ed.design()==before,"mirrored preview collision read only");
    check(ed.placement_fault("block",{4,0,0},0,true)==f::Fault::none&&ed.design()==before,"valid mirrored preview read only");
    check(ed.add_mirrored("block",{3,0,0},0)!=f::Fault::none&&ed.design()==before,"atomic mirror");
    check(ed.add_mirrored("block",{0,0,0},0)==f::Fault::none&&ed.design().blocks.parts.size()==4,"center once");
    e::Editor group;
    check(group.add_part("block",{0,1,0})==f::Fault::none&&group.add_part("block",{0,1,3})==f::Fault::none,"blocks");
    check(group.add_port(1,{0,1,0},{0,0,1})==f::Fault::none&&group.add_port(2,{0,1,3},{0,0,-1})==f::Fault::none,"ports");
    check(group.add_beam(1,2)==f::Fault::none,"beam");
    const std::set<e::Selection> both{{e::ObjectKind::part,1},{e::ObjectKind::part,2}};
    const auto original=group.design();
    check(group.transform_group({{e::ObjectKind::part,1}},{1,0,0},false)!=f::Fault::none&&group.design()==original,"boundary move rejected");
    check(group.transform_group(both,{4,0,0},true)==f::Fault::none,"copy");
    check(group.design().blocks.parts.size()==4&&group.design().nodes.size()==4&&group.design().beams.size()==2,"copy closure");
    const auto& clone=group.design().beams.back();check(clone.a>2&&clone.b>2,"remapped endpoints");
    check(group.undo()&&group.design()==original,"one undo");
    check(group.transform_group(both,{2,0,0},false)==f::Fault::none&&group.design().nodes.front().quarter.x==8,"translate ports");
    check(group.erase_group(both)==f::Fault::none&&group.design().blocks.parts.empty()&&group.design().nodes.empty()&&group.design().beams.empty(),"cascade group");
    check(group.undo()&&group.design().beams.size()==1,"group undo");
    // Rotating the complete hybrid group moves ports and normals as well as
    // block anchors. Selecting the beam alone includes its attached endpoints.
    e::Editor rotated;
    check(rotated.add_part("block",{0,4,0})==f::Fault::none&&rotated.add_part("block",{0,4,3})==f::Fault::none,"rotation blocks");
    check(rotated.add_port(1,{0,4,0},{0,0,1})==f::Fault::none&&rotated.add_port(2,{0,4,3},{0,0,-1})==f::Fault::none,"rotation ports");
    check(rotated.add_beam(1,2)==f::Fault::none,"rotation beam");
    const auto unrotated=rotated.design();
    for(unsigned angle=0;angle<24;++angle){
        check(rotated.set_design(unrotated)==f::Fault::none,"reset rotation fixture");
        check(rotated.transform_group({{e::ObjectKind::beam,1}},{},false,angle,{0,4,0})==f::Fault::none,"all orientations preserve hybrid topology");
        const auto& result=rotated.design();
        check(result.blocks.parts[1].anchor==cv::vehicle::add(d::Cell{0,4,0},cv::vehicle::transform(d::bases[angle],{0,0,3})),"rotated anchor");
        check(result.blocks.parts[0].yaw==angle&&result.nodes[0].port->normal==d::bases[angle].z&&result.beams==unrotated.beams,"port direction and link identity");
        auto encoded=rotated.save();e::Editor restoredRotation;check(encoded&&restoredRotation.load(*encoded)&&restoredRotation.design()==result,"rotated design roundtrip");
    }
    check(rotated.set_design(unrotated)==f::Fault::none,"reset rotation");
    check(rotated.transform_group(both,{},false,1,{0,4,0})==f::Fault::none&&rotated.undo()&&rotated.design()==unrotated,"atomic rotate undo");
    check(rotated.redo()&&rotated.design().blocks.parts[1].anchor==d::Cell{3,4,0},"atomic rotate redo");
    check(rotated.set_design(unrotated)==f::Fault::none&&rotated.add_part("block",{3,4,0})==f::Fault::none,"rotation obstacle");
    const auto blockedRotation=rotated.design();
    check(rotated.transform_group(both,{},false,1,{0,4,0})!=f::Fault::none&&rotated.design()==blockedRotation,"overlap rollback");
    check(rotated.transform_group({{e::ObjectKind::part,1}},{},false,1,{0,4,0})!=f::Fault::none&&rotated.design()==blockedRotation,"external beam boundary rejected");
    auto rover=cv::engineering::preset("rover");check(bool(rover),"rover");
    check(ed.set_design(*rover)==f::Fault::none,"draft");
    auto wheel=std::find_if(rover->blocks.parts.begin(),rover->blocks.parts.end(),[](const auto& p){return p.kind=="wheel_drive";})->id;
    auto cab=std::find_if(rover->blocks.parts.begin(),rover->blocks.parts.end(),[](const auto& p){return p.kind=="cab";})->id;
    auto config=ed.tuning(wheel,"wheel_config");check(config.has_value(),"defaults");
    (*config)["ride_height"]=45.0;
    (*config)["spring"]=150.0;check(ed.set_tuning(wheel,"wheel_config",*config)==f::Fault::none,"spring and ride height");
    check(std::get<double>(ed.tuning(wheel,"wheel_config")->at("ride_height"))==45.0,"ride height persists");
    {auto invalid=*config;invalid["ride_height"]=61.0;check(ed.set_tuning(wheel,"wheel_config",invalid)!=f::Fault::none,"reject excessive height");}
    const auto good=ed.design();(*config)["spring"]=151.0;
    check(ed.set_tuning(wheel,"wheel_config",*config)!=f::Fault::none&&ed.design()==good,"invalid tuning rollback");
    {
        auto draft=*rover;
        std::erase_if(draft.blocks.parts,[](const auto& p){return p.kind=="block"&&p.anchor.z==-1&&p.anchor.x!=0;});
        for(auto& p:draft.blocks.parts)if(p.kind=="block"&&p.anchor.z==-1&&p.anchor.x==0)p.kind="paired_axle";
        e::Editor pair;check(pair.set_design(draft)==f::Fault::none&&pair.test_drive(),"paired axle fixture");
        d::Index ix;check(d::index(pair.design().blocks,ix)==d::Fault::none,"paired axle index");
        const auto left=ix.occupancy.at({-2,0,-1}),right=ix.occupancy.at({2,0,-1}),unrelated=ix.occupancy.at({2,0,0});
        check(pair.axle_partner(left)==right&&pair.axle_partner(right)==left&&!pair.axle_partner(unrelated),"only same crossmember pairs");
        auto right_cfg=*pair.tuning(right,"wheel_config");right_cfg["drive"]=65.0;right_cfg["steering"]=-50.0;
        check(pair.set_tuning(right,"wheel_config",right_cfg)==f::Fault::none,"independent partner roles");
        auto cfg=*pair.tuning(left,"wheel_config");cfg["ride_height"]=25.0;cfg["spring"]=120.0;cfg["travel"]=110.0;cfg["damping"]=130.0;
        const auto previous=pair.design();
        check(pair.set_axle_tuning(left,unrelated,cfg)!=f::Fault::none&&pair.design()==previous,"reject wrong axle partner");
        auto invalid=cfg;invalid["ride_height"]=61.0;
        check(pair.set_axle_tuning(left,right,invalid)!=f::Fault::none&&pair.design()==previous,"atomic invalid pair rollback");
        check(pair.set_axle_tuning(left,right,cfg)==f::Fault::none,"apply pair");
        const auto changed=pair.design();const auto after=*pair.tuning(right,"wheel_config");
        for(const auto* key:{"spring","travel","damping","ride_height"})check(after.at(key)==cfg.at(key),"paired suspension value");
        check(after.at("drive")==right_cfg.at("drive")&&after.at("steering")==right_cfg.at("steering"),"preserve partner roles");
        check(pair.undo()&&pair.design()==previous&&pair.redo()&&pair.design()==changed,"single undo and redo for axle pair");
        auto saved=pair.save();e::Editor copy;check(saved&&copy.load(*saved)&&copy.design()==changed&&copy.axle_partner(left)==right,"paired settings serialization");
    }
    auto trans=ed.tuning(cab,"transmission");check(bool(trans),"gear defaults");
    (*trans)["mode"]=std::string("manual");(*trans)["profile"]=std::string("crawl");
    check(ed.set_tuning(cab,"transmission",*trans)==f::Fault::none,"transmission");
    const auto axle=ed.design();(*trans)["steering_mode"]=std::string("differential");
    check(ed.set_tuning(cab,"transmission",*trans)==f::Fault::none,"differential configuration");
    auto diff=ed.save();e::Editor diffCopy;check(diff&&diffCopy.load(*diff)&&diffCopy.design()==ed.design(),"differential roundtrip");
    (*trans)["steering_mode"]=std::string("invalid");const auto goodDiff=ed.design();
    check(ed.set_tuning(cab,"transmission",*trans)!=f::Fault::none&&ed.design()==goodDiff,"reject invalid steering mode");
    check(ed.undo()&&ed.design()==axle,"undo differential");
    (*trans)["steering_mode"]=std::string("axle");(*trans)["tire_model"]=std::string("rotational");
    check(ed.set_tuning(cab,"transmission",*trans)==f::Fault::none,"rotational tire configuration");
    auto spin=ed.save();e::Editor spinCopy;check(spin&&spinCopy.load(*spin)&&spinCopy.design()==ed.design(),"rotational roundtrip");
    const auto goodSpin=ed.design();(*trans)["tire_model"]=std::string("invalid");
    check(ed.set_tuning(cab,"transmission",*trans)!=f::Fault::none&&ed.design()==goodSpin,"invalid tire model rollback");
    check(ed.undo()&&ed.design()==axle,"undo rotational model");
    auto v=ed.test_drive();check(v&&v->shift(1),"runtime manual gear");
    auto stats=cv::engineering::inspect(ed.design());check(stats&&stats->support_valid&&stats->support_margin>0&&stats->track==4&&stats->wheelbase==2,"support hull");
    auto bytes=ed.save();e::Editor restored;check(bytes&&restored.load(*bytes)&&restored.design()==ed.design(),"settings save");
    std::cout<<"group construction and tuning checks passed\n";
}
