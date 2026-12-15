#include "blueprint_domain.h"
#include <cstdlib>
#include <iostream>
using namespace cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
void add(Blueprint& b,const char* kind,Cell c,unsigned yaw=0){check(add_part(b,kind,c,yaw)==Fault::none,kind);}
Blueprint car(){
    Blueprint b;
    add(b,"cab",{0,1,0}); add(b,"motor",{0,1,1}); add(b,"block",{0,1,-1});
    for(int z=-1;z<=1;++z) for(int x:{-1,1}) add(b,z==1?"wheel_steer":"wheel_drive",{x,1,z});
    return b;
}
static void footprint_and_index_regression(){
    for(const auto& spec:specs)for(unsigned yaw=0;yaw<bases.size();++yaw){
        std::vector<Cell> expected;
        for(int x=-(spec.size.x/2);x<=spec.size.x/2;++x)
            for(int y=0;y<spec.size.y;++y)for(int z=0;z<spec.size.z;++z)
                expected.push_back(cv::vehicle::add({0,8,0},cv::vehicle::transform(bases[yaw],{x,y,z})));
        check(footprint_count(spec)==expected.size()&&footprint(spec,{0,8,0},yaw)==expected,"footprint parity all rotations");
    }
    auto b=car();
    add(b,"platform",{0,2,0});
    Index idx;check(index(b,idx)==Fault::none,"index fixture");
    std::map<std::uint32_t,std::set<std::uint32_t>> reference;
    for(const auto& part:b.parts)reference.try_emplace(part.id);
    for(const auto& [pos,id]:idx.occupancy)for(auto direction:cv::vehicle::axes){
        auto it=idx.occupancy.find(cv::vehicle::add(pos,direction));
        if(it!=idx.occupancy.end()&&it->second!=id)reference.at(id).insert(it->second);
    }
    check(idx.neighbors==reference,"symmetric adjacency exact parity");
    auto reversed=b;std::reverse(reversed.parts.begin(),reversed.parts.end());
    Index other;check(index(reversed,other)==Fault::none&&other.neighbors==reference&&other.occupancy==idx.occupancy,"unordered input parity");
    auto bad=b;bad.parts.back().anchor={16,0,16};bad.parts.back().yaw=0;
    check(index(bad,idx)==Fault::bounds&&idx.neighbors==reference,"invalid footprint preserves index");
    auto ready=car();Plan plan_out;check(plan(ready,plan_out)==Fault::none,"plan fixture");
    const auto& cluster=plan_out.clusters.front();std::size_t k=0;
    for(auto id:cluster.parts){
        const auto& part=*std::find_if(ready.parts.begin(),ready.parts.end(),[&](const auto& p){return p.id==id;});
        const auto& spec=*find_spec(part.kind);
        auto cells=footprint(spec,part.anchor,part.yaw);
        for(auto cell:cells){
            check(k<cluster.shapes.size()&&cluster.shapes[k].part==id&&cluster.shapes[k].cell==cell&&
                  cluster.shapes[k].mass==spec.mass/double(cells.size()),"shape order and mass parity");++k;
        }
    }
    check(k==cluster.shapes.size(),"shape count parity");
}
int main(){
    footprint_and_index_regression();
    check(specs.size()==78,"catalog count");
    std::set<std::string_view> ids;
    for(const auto& s:specs)check(ids.insert(s.id).second&&s.mass>0&&s.durability>0&&s.size.x%2==1,"catalog invariants");
    check(find_spec("motor_heavy")->power==1250&&find_spec("battery_large")->capacity==300,"legacy balance");
    check(find_spec("armor_long")->durability==260&&find_spec("wheel_offroad_drive")->has(Flag::drive),"metadata");
    check(std::set<Rotation>(bases.begin(),bases.end()).size()==24,"rotations");
    check(bases[0].z==Cell{0,0,1}&&bases[1].z==Cell{1,0,0}&&bases[2].z==Cell{0,0,-1},"legacy yaw");
    auto cells=footprint(*find_spec("platform"),{0,0,0},0);
    check(cells.size()==6&&std::find(cells.begin(),cells.end(),Cell{-1,0,1})!=cells.end(),"centered platform");
    auto rotated=footprint(*find_spec("beam_5"),{0,0,0},1);
    check(rotated.size()==5&&rotated.back()==Cell{4,0,0},"rotated beam");
    check(find_spec("axle_mount")->has(Flag::wheel_mount)&&find_spec("suspension_mount")->has(Flag::wheel_mount),"standalone mounts");
    const auto* paired=find_spec("paired_axle");
    check(paired&&paired->has(Flag::wheel_mount)&&paired->size==Cell{3,1,1}&&footprint(*paired,{0,0,0},0).size()==3,"paired axle catalog footprint");
    {
        Blueprint hub;add(hub,"suspension_hub",{0,1,0});
        add(hub,"wheel_free",{1,1,0});
        hub.parts.back().settings["wheel_config"]={{"ride_height",60.0},{"travel",125.0}};
        Index ix;check(index(hub,ix)==Fault::none,"explicit hub index");
        auto g=mounted_suspension_geometry(hub,ix,hub.parts.back());
        check(g.rest==hub_compliance.rest&&g.travel==hub_compliance.travel,"hub uses fixed short compliance");
        hub.parts.front().kind="block";check(index(hub,ix)==Fault::none,"legacy fixture");
        g=mounted_suspension_geometry(hub,ix,hub.parts.back());
        check(g.rest>0.9&&g.travel>0.2,"legacy wheel adjustment preserved");
        hub.parts.front().kind="suspension_hub";hub.parts.front().yaw=1;
        check(index(hub,ix)==Fault::none&&!wheel_support_direction(hub,ix,hub.parts.back()),"hub lateral face only");
    }
    auto b=car(); Plan p;
    check(plan(b,p)==Fault::none&&p.clusters.size()==1&&p.clusters[0].wheels.size()==6,"six wheel");
    check(std::abs(p.clusters[0].properties.mass-156)<1e-9,"actual legacy masses");
    auto old=b;
    check(add_part(b,"platform",{0,1,0})==Fault::overlap&&b==old,"rollback");
    check(add_part(b,"unknown",{0,2,0})==Fault::type&&b==old,"unknown id");
    check(add_part(b,"beam_5",{0,0,16})==Fault::bounds&&b==old,"bounds");
    Index i; auto invalid=b; invalid.next_id=1; check(index(invalid,i)==Fault::sequence,"sequence");
    add(b,"coupler",{0,1,2}); add(b,"trailer_hitch",{0,1,3},2); add(b,"block",{0,1,4});
    add(b,"wheel_free",{-1,1,4});add(b,"wheel_free",{1,1,4});
    check(plan(b,p)==Fault::none&&p.clusters.size()==2&&p.links.size()==1&&p.links[0].type==Edge::hitch,"trailer");
    auto rev=b; std::reverse(rev.parts.begin(),rev.parts.end());Plan other;
    check(plan(rev,other)==Fault::none&&p.owner==other.owner&&p.links[0].part_a==other.links[0].part_a,"stable plan");
    add(b,"motor",{0,2,4});check(plan(b,p)==Fault::trailer_drive,"powered trailer legacy gate");
    b=car();
    add(b,"servo_heavy",{0,2,0},4); // replaced below with explicit upward base orientation
    auto base=std::find_if(bases.begin(),bases.end(),[](auto r){return r.z==Cell{0,1,0};});
    auto head=std::find_if(bases.begin(),bases.end(),[](auto r){return r.z==Cell{0,-1,0};});
    b.parts.back().yaw=static_cast<unsigned>(base-bases.begin());
    add(b,"actuator_head",{0,3,0},static_cast<unsigned>(head-bases.begin()));
    check(plan(b,p)==Fault::none&&p.links.size()==1&&p.links[0].type==Edge::servo,"servo cluster");
    {
        auto draft=car();const auto hinge=draft.next_id;
        add(draft,"suspension_hinge",{0,1,2});
        const auto carrier=draft.next_id;
        add(draft,"suspension_carrier",{0,1,3},2);
        add(draft,"wheel_free",{-1,1,3});add(draft,"wheel_free",{1,1,3});
        check(plan(draft,p)==Fault::none&&p.links.size()==1&&p.links.front().type==Edge::passive_hinge&&
            p.owner.at(hinge)!=p.owner.at(carrier)&&p.clusters[p.owner.at(carrier)].wheels.size()==2,"passive articulated axle");
        auto invalid=draft;invalid.parts[carrier-1].yaw=0;
        check(plan(invalid,p)==Fault::actuator_direction,"mismatched passive ports rejected");
        invalid=draft;check(erase_part(invalid,carrier)&&plan(invalid,p)!=Fault::none,"missing carrier rejected");
        invalid=draft;invalid.parts.back().kind="wheel_drive";
        check(plan(invalid,p)==Fault::trailer_drive,"no implicit drivetrain through passive joint");
        add(invalid,"motor",{0,2,3});
        check(plan(invalid,p)==Fault::none,"explicit local motor on passive group");
        Settings settings{{"suspension_joint",{{"angle_deg",45.0},{"joint_strength",150.0}}}};
        check(normalize_settings("suspension_hinge",settings)&&!normalize_settings("block",settings),"typed hinge settings");
        settings["suspension_joint"]["angle_deg"]=61.0;
        check(!normalize_settings("suspension_hinge",settings),"bounded angle");
    }
    {
        auto d=car();
        const auto pivot=d.next_id;add(d,"steering_pivot",{0,1,2});
        const auto knuckle=d.next_id;add(d,"steering_knuckle",{0,1,3},2);
        add(d,"wheel_free",{1,1,3});
        check(plan(d,p)==Fault::none&&p.links.size()==1&&p.links.front().type==Edge::steering,"steering topology");
        check(p.owner.at(pivot)!=p.owner.at(knuckle),"steering independent body");
        Index steering_index;check(index(d,steering_index)==Fault::none,"steering index");
        check(!wheel_face_allowed(d.parts[pivot-1],{1,0,0}),"fixed steering pivot is not a hub");
        auto invalid=d;invalid.parts[knuckle-1].yaw=0;
        check(plan(invalid,p)==Fault::actuator_direction,"wrong steering mating face");
        invalid=d;add(invalid,"wheel_free",{-1,1,3});
        check(plan(invalid,p)==Fault::mechanism_wheels,"one wheel per knuckle");
        invalid=d;invalid.parts.back().kind="wheel_drive";
        check(plan(invalid,p)==Fault::trailer_drive,"steering no implicit drive");
        add(invalid,"motor",{0,1,4});
        check(plan(invalid,p)==Fault::none,"steering local drive");
    }
    b=car();add(b,"block",{8,0,8});check(plan(b,p)==Fault::link_tree,"disconnected");
    b=car();add(b,"wheel_free",{9,0,9});check(plan(b,p)==Fault::wheel_attachment,"orphan wheel");
    b=car(); auto next=b.next_id; check(erase_part(b,2)&&b.next_id==next&&plan(b,p)==Fault::wheel_attachment,"motor removal leaves orphan wheels");
    std::cout<<"legacy domain checks passed\n";
}
