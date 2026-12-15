#include "physics_world.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
Body box(Vec3 p,Vec3 half,Vec3 speed={}){
    auto b=Body::box(p,half,10);check(bool(b),"body");check(b->reset({p,{}},speed),"reset");return std::move(*b);
}
template<class Check>
static bool reference_axes(const Box& a,const Box& b,Check check){
    if(a.kind==ShapeKind::box&&b.kind==ShapeKind::box){
        for(auto axis:a.axes)if(!check(axis))return false;
        for(auto axis:b.axes)if(!check(axis))return false;
        for(auto x:a.axes)for(auto y:b.axes)if(!check(cross(x,y)))return false;
    }else{
        // SAT for two centrally symmetric convex polyhedra: face normals
        // and cross products of unique edge directions (opposites omitted).
        struct Directions {std::array<Vec3,13> faces{},edges{};std::size_t count{};};
        const auto directions=[](const Box& s){
            Directions d;
            if(s.kind==ShapeKind::box){d.count=3;for(std::size_t i=0;i<3;++i)d.faces[i]=d.edges[i]=s.axes[i];}
            else{
                d.count=13;d.faces[0]=d.edges[0]=s.axes[1];
                for(std::size_t i=0;i<12;++i){
                    auto n=prism_normals()[i];d.faces[i+1]=radial_world(s,n);
                    d.edges[i+1]=radial_world(s,{-n.z,0,n.x});
                }
            }
            return d;
        };
        auto x=directions(a),y=directions(b);
        for(std::size_t i=0;i<x.count;++i)if(!check(x.faces[i]))return false;
        for(std::size_t j=0;j<y.count;++j)if(!check(y.faces[j]))return false;
        for(std::size_t i=0;i<x.count;++i)for(std::size_t j=0;j<y.count;++j)if(!check(cross(x.edges[i],y.edges[j])))return false;
    }
    return true;
}
inline std::optional<BoxContact> reference_narrow(const Box& a,const Box& b){
    const auto delta=b.center-a.center;
    double depth=1e100;Vec3 normal{};
    const auto check=[&](Vec3 axis){
        double length=norm(axis);if(length<1e-9)return true;
        axis=axis/length;
        const double signed_distance=dot(delta,axis);
        const double overlap=radius(a,axis)+radius(b,axis)-std::abs(signed_distance);
        if(overlap<=0)return false;
        if(overlap<depth){depth=overlap;normal=axis*(signed_distance<0?-1:1);}
        return true;
    };
    if(!reference_axes(a,b,check))return std::nullopt;
    return BoxContact{normal,(support(a,normal)+support(b,normal*(-1)))*0.5,depth};
}
inline std::optional<SweepHit> reference_sweep(const Box& a,const Box& b,Vec3 da,Vec3 db){
    const auto relative=db-da,delta=b.center-a.center;
    double enter=-1e100,exit=1;Vec3 normal{};
    const auto check=[&](Vec3 axis){
        const double len=norm(axis);if(len<1e-9)return true;
        axis=axis/len;
        const double p=dot(delta,axis),v=dot(relative,axis),r=radius(a,axis)+radius(b,axis);
        if(std::abs(v)<1e-12)return std::abs(p)<=r;
        double lo=(-r-p)/v,hi=(r-p)/v;
        if(lo>hi)std::swap(lo,hi);
        if(lo>enter){enter=lo;normal=axis*(v>0?-1:1);}
        exit=std::min(exit,hi);return enter<=exit;
    };
    if(!reference_axes(a,b,check)||enter<-1e-9||enter>1||exit<0||norm(normal)<0.5||dot(relative,normal)>=0)return std::nullopt;
    const double t=std::max(0.0,enter);
    auto aa=a,bb=b;aa.center=aa.center+da*t;bb.center=bb.center+db*t;
    return SweepHit{t,normal,(support(aa,normal)+support(bb,normal*(-1)))*0.5};
}
int main(){
    constexpr double dt=1.0/120;
    {
        const auto equal=[](Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        std::vector<Box> shapes;
        for(auto kind:{ShapeKind::box,ShapeKind::prism24})for(double angle:{0.0,0.17,0.71}){
            const auto q=rotation_delta({0.3,1,0.2},angle);
            auto shape=kind==ShapeKind::box?make_box({0,2,0},{0.6,0.8,0.4},q):make_cylinder({0,2,0},0.6,0.8,q);
            check(shape.has_value(),"SAT fixture");shapes.push_back(*shape);
        }
        unsigned contacts=0,misses=0,sweeps=0;
        for(const auto& a:shapes)for(auto b:shapes){
            std::vector<Vec3> old_axes,new_axes;
            reference_axes(a,b,[&](Vec3 axis){old_axes.push_back(axis);return true;});
            separating_axes(a,b,[&](Vec3 axis){new_axes.push_back(axis);return true;});
            check(std::equal(old_axes.begin(),old_axes.end(),new_axes.begin(),new_axes.end(),equal),"SAT axis exact order");
            for(std::size_t stop:{std::size_t(1),std::size_t(3),old_axes.size()}){
                std::size_t count=0;
                check(!separating_axes(a,b,[&](Vec3 axis){
                    check(count<old_axes.size()&&equal(axis,old_axes[count]),"SAT early axis parity");return ++count<stop;
                })&&count==stop,"SAT early exit count");
            }
            for(Vec3 offset:std::array<Vec3,6>{{{0,0,0},{0.5,0.1,0.2},{1.1,0,0},{2,0,0},{0,1.7,0},{-0.8,0.3,-0.6}}}){
                b.center=a.center+offset;
                const auto expected=reference_narrow(a,b),actual=intersect_narrow(a,b);
                check(bool(expected)==bool(actual),"SAT overlap parity");
                if(actual){
                    ++contacts;
                    check(actual->depth==expected->depth&&equal(actual->normal,expected->normal)&&equal(actual->point,expected->point),"SAT contact exact parity");
                }else ++misses;
                for(Vec3 travel:std::array<Vec3,3>{{{2,0,0},{-2,0,0},{0,1,0.5}}}){
                    const auto old=reference_sweep(a,b,travel,{}),now=sweep(a,b,travel,{});
                    check(bool(old)==bool(now),"linear sweep parity");
                    if(now){
                        ++sweeps;
                        check(now->fraction==old->fraction&&equal(now->normal,old->normal)&&equal(now->point,old->point),"linear sweep exact contact");
                    }
                }
            }
        }
        check(contacts&&misses&&sweeps,"SAT fixture exercises hits and misses");
    }
    {
        const auto equal_vec=[](Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        const auto equal_box=[&](const Box& a,const Box& b){
            return equal_vec(a.center,b.center)&&equal_vec(a.half,b.half)&&a.kind==b.kind&&
                std::equal(a.axes.begin(),a.axes.end(),b.axes.begin(),equal_vec);
        };
        MassBox one;one.center={-1,0,0};one.half={0.2,0.3,0.4};one.mass=2;
        MassBox two=one;two.center={1,0,0};two.axes={{{0,0,-1},{0,1,0},{1,0,0}}};
        auto compound=Body::compound({one,two});
        auto cylinder=Body::cylinder({2,3,4},0.5,0.7,2);
        auto single=Body::box({1,2,3},{0.5,0.6,0.7},2);
        check(compound&&cylinder&&single,"shape fixtures");
        Compound reused;std::vector<Aabb> aabbs;
        for(const auto* body:{&*compound,&*cylinder,&*single})for(const auto pose:{body->pose(),Pose{{3,4,5},rotation_delta({0,1,0},0.37)}}){
            collider_into(reused,*body,pose,&aabbs);
            check(reused.boxes.size()==body->local_cells().size()&&aabbs.size()==reused.boxes.size(),"compound scratch active length");
            const auto q=pose.rotation;
            const std::array<Vec3,3> axes{rotate(q,{1,0,0}),rotate(q,{0,1,0}),rotate(q,{0,0,1})};
            for(std::size_t i=0;i<body->local_cells().size();++i){
                auto orientation=axes;
                if(!body->local_axes().empty())for(std::size_t k=0;k<3;++k)orientation[k]=rotate(q,body->local_axes()[i][k]);
                const Box reference{pose.center+rotate(q,body->local_cells()[i]),body->local_half_extents()[i],orientation,body->shape_kind()};
                const auto direct=collider_cell_at(*body,pose,i);
                check(direct&&equal_box(*direct,reference)&&equal_box(reused.boxes[i],reference),"direct collider exact legacy parity");
                const auto bb=bounds(reference);
                check(equal_vec(aabbs[i].low,bb.low)&&equal_vec(aabbs[i].high,bb.high),"scratch bounds parity");
            }
            check(!collider_cell_at(*body,pose,body->local_cells().size()),"out of range cell rejected");
        }
        World target;
        check(target.add_body(1,box({0,2,0},{0.5,0.5,0.5}))&&target.add_obstacle(100,{8,2,0},{0.5,0.5,0.5}),"merge target");
        World collision_source;
        check(collision_source.add_body(7,box({0,2,0},{0.5,0.5,0.5})),"overlap source");
        check(!target.absorb(std::move(collision_source))&&target.bodies().size()==1&&collision_source.bodies().size()==1,"overlap rollback");
        World blocked_source;
        check(blocked_source.add_body(8,box({8,2,0},{0.5,0.5,0.5})),"static overlap source");
        check(!target.absorb(std::move(blocked_source))&&target.bodies().size()==1&&blocked_source.bodies().size()==1,"static overlap rollback");
        World clear_source;
        check(clear_source.add_body(7,box({3,2,0},{0.5,0.5,0.5}))&&clear_source.add_body(8,box({5,2,0},{0.25,0.25,0.25})),"clear source");
        auto merged=target.absorb(std::move(clear_source));
        check(merged&&merged->ids.at(7)==2&&merged->ids.at(8)==3&&target.bodies().size()==3&&clear_source.bodies().empty(),"clear merge and stable remap");
        check(target.body(2)->pose().center.x==3&&target.body(3)->pose().center.x==5,"merge preserves poses");
    }
    auto a=make_box({0,2,0},{0.1,0.1,0.1}),b=make_box({1,2,0},{0.05,1,1});
    auto h=sweep(*a,*b,{2,0,0},{});
    check(h&&std::abs(h->fraction-0.425)<1e-8&&h->normal.x>0.99,"linear TOI");
    check(!sweep(*a,*b,{-2,0,0},{})&&!sweep(*a,*b,{0,0,2},{}),"misses");
    auto barrel=make_cylinder({0,2,0},0.1,0.2);check(barrel&&sweep(*barrel,*b,{2,0,0},{}),"prism sweep");
    World fast;check(fast.add_body(1,box({0,2,0},{0.1,0.1,0.1},{240,0,0}))&&fast.add_obstacle(2,{1,2,0},{0.05,1,1}),"thin wall");
    auto r=fast.step(dt,{});
    check(r&&r->ccd_contacts==1&&fast.body(1)->pose().center.x<0.86&&std::abs(fast.body(1)->velocity().x)<1e-7,"no tunneling");
    check(!r->impacts.empty()&&r->impacts[0].impulse>0,"continuous impact report");
    World discrete;discrete.enable_ccd(false);
    check(discrete.add_body(1,box({0,2,0},{0.1,0.1,0.1},{240,0,0}))&&discrete.add_obstacle(2,{1,2,0},{0.05,1,1})&&discrete.step(dt,{})&&discrete.body(1)->pose().center.x>1.5,"discrete baseline");
    World pair;check(pair.set_material({0,1}),"elastic");
    check(pair.add_body(1,box({-1,2,0},{0.1,0.1,0.1},{240,0,0}))&&pair.add_body(2,box({1,2,0},{0.1,0.1,0.1},{-240,0,0})),"fast pair");
    r=pair.step(dt,{});check(r&&r->ccd_contacts==1&&pair.body(1)->velocity().x<-239&&pair.body(2)->velocity().x>239,"dynamic CCD");
    // Offset support must use the true overlapping face, not the midpoint
    // of two independent support centers (which can lie outside the overlap).
    auto platform=make_box({0,0,0},{2,0.5,2});
    auto load=make_box({1.7,0.99,0.2},{0.5,0.5,0.5});
    auto overlap=intersect(*platform,*load);check(bool(overlap),"support overlap");
    auto manifold=face_manifold(*platform,*load,*overlap);
    check(manifold.size()==4,"four support points");
    for(const auto& p:manifold)
        check(p.point.x>=1.2-1e-8&&p.point.x<=2+1e-8&&std::abs(p.point.y-0.495)<1e-8&&p.normal.y>0.99,"clipped overlap");
    auto reverse=intersect(*load,*platform);
    check(reverse&&face_manifold(*load,*platform,*reverse).size()==4,"reverse manifold");
    auto yawed=make_box({1.7,0.99,0.2},{0.5,0.5,0.5},rotation_delta({0,1,0},0.3));
    auto rotated_hit=intersect(*platform,*yawed);
    check(rotated_hit&&face_manifold(*platform,*yawed,*rotated_hit).size()>=3,"rotated support");
    World support;check(support.add_obstacle(2,{0,0,0},{2,0.5,2})&&support.add_body(1,box({0.7,0.99,0.2},{0.5,0.5,0.5})),"platform load");
    auto sr=support.step(dt,{0,-9.81,0});
    check(sr&&sr->contacts==4,"world uses support manifold");
    for(int i=0;i<240;++i)check(bool(support.step(dt,{0,-9.81,0})),"support tick");
    check(std::abs(support.body(1)->pose().center.y-1)<0.06&&norm(support.body(1)->velocity())<0.2,"supported load remains stable");
    // Prescribed translation contributes relative surface velocity without
    // changing platform motion in response to a dynamic load.
    World lift;
    check(!lift.add_kinematic_box(2,{0,0,0},{2,0.5,2},{4,0,0}),"kinematic speed bound");
    check(lift.add_kinematic_box(2,{0,0,0},{2,0.5,2},{0,0.5,0})&&lift.add_body(1,box({0,0.99,0},{0.5,0.5,0.5})),"lift load");
    for(int i=0;i<240;++i)check(bool(lift.step(dt)),"lift tick");
    check(std::abs(lift.obstacles().at(2).center.y-1)<1e-8&&std::abs(lift.body(1)->pose().center.y-2)<0.08,"lift carries load");
    check(!lift.set_kinematic_velocity(2,{0,4,0})&&!lift.set_kinematic_velocity(1,{})&&lift.set_kinematic_velocity(2,{}),"stop validation");
    for(int i=0;i<120;++i)check(bool(lift.step(dt)),"stopped lift");
    check(norm(lift.body(1)->velocity())<0.2,"load settles on stopped lift");
    check(lift.remove_obstacle(2)&&!lift.kinematic_velocity(2)&&!lift.remove_obstacle(2)&&lift.id_available(2),"remove platform");
    for(int i=0;i<60;++i)check(bool(lift.step(dt)),"fall after removal");
    check(lift.body(1)->pose().center.y<1.5,"removed support falls");
    World conveyor;
    check(conveyor.add_kinematic_box(2,{0,0,0},{4,0.5,4},{1,0,0})&&conveyor.add_body(1,box({0,0.99,0},{0.5,0.5,0.5})),"conveyor");
    for(int i=0;i<240;++i)check(bool(conveyor.step(dt)),"conveyor tick");
    check(conveyor.body(1)->pose().center.x>1&&std::abs(conveyor.body(1)->velocity().x-1)<0.2,"friction carries load");
    World moving_wall;
    check(moving_wall.add_kinematic_box(2,{1,2,0},{0.05,1,1},{-3,0,0})&&moving_wall.add_body(1,box({0,2,0},{0.1,0.1,0.1},{240,0,0})),"moving wall");
    r=moving_wall.step(dt,{});
    check(r&&r->ccd_contacts==1&&std::abs(moving_wall.body(1)->velocity().x+3)<1e-6&&moving_wall.body(1)->pose().center.x<0.826,"relative CCD against moving wall");
    Ground g;World resting;
    for(BodyId id=1;id<=32;++id)check(resting.add_body(id,box({double(id)*3,0.5,0},{0.5,0.5,0.5})),"resting props");
    for(int i=0;i<240;++i)check(bool(resting.step(dt,{0,-9.81,0},&g)),"settle");
    r=resting.step(dt,{0,-9.81,0},&g);
    check(r&&r->sleeping==32&&r->skipped_integrations==32&&r->ground_reports.size()==32,"sleep savings");
    for(const auto& [id,report]:r->ground_reports){(void)id;check(report.contacts==0&&report.normal_impulse==0,"sleep report is zero");}
    check(resting.body(1)->add_impulse({20,0,0},resting.body(1)->pose().center)&&!resting.body(1)->sleeping(),"external wake");
    r=resting.step(dt,{0,-9.81,0},&g);check(r&&r->sleeping==31,"isolated wake");
    auto* victim=resting.body(2);check(victim->sleeping(),"sleeping victim");
    check(resting.add_body(100,box({3.5,0.5,0},{0.2,0.2,0.2},{400,0,0})),"incoming body");
    r=resting.step(dt,{0,-9.81,0},&g);check(r&&!victim->sleeping()&&victim->velocity().x>0,"collision wakes");
    Ground lower;lower.height=-2;
    r=resting.step(dt,{0,-9.81,0},&lower);check(r&&r->sleeping==0&&resting.body(3)->velocity().y<0,"support removed");
    World attached;check(attached.add_body(1,box({0,0.5,0},{0.5,0.5,0.5}))&&attached.anchor(1,{0,0.5,0}),"anchored");
    for(int i=0;i<240;++i)check(bool(attached.step(dt,{0,-9.81,0},&g)),"linked tick");
    check(!attached.body(1)->sleeping(),"no linked sleep");
    World stress;
    for(BodyId id=1;id<=64;++id)check(stress.add_body(id,box({double(id%8)*3,0.5,double(id/8)*3},{0.5,0.5,0.5})),"64 bodies");
    for(int i=0;i<240;++i)check(bool(stress.step(dt,{0,-9.81,0},&g)),"stress");
    r=stress.step(dt,{0,-9.81,0},&g);check(r&&r->skipped_integrations==64&&r->box_tests==0&&r->sweep_tests==0,"bounded sparse workload");
    stress.enable_sleep(false);check(!stress.body(1)->sleeping(),"disable sleep");
    // Resting crates on a stationary support can sleep; support removal
    // wakes them. A stopped kinematic support must never qualify.
    World shelf;check(shelf.add_obstacle(100,{0,1,0},{2,0.5,2})&&shelf.add_body(1,box({0,2,0},{0.5,0.5,0.5})),"shelf");
    for(int i=0;i<360;++i)check(bool(shelf.step(dt,{0,-9.81,0},&g)),"shelf settling");
    r=shelf.step(dt,{0,-9.81,0},&g);
    check(r&&r->static_sleeping==1&&r->skipped_integrations==1,"shelf sleep");
    check(shelf.remove_obstacle(100)&&!shelf.body(1)->sleeping(),"shelf removal wakes");
    check(shelf.step(dt,{0,-9.81,0},&g)&&shelf.body(1)->velocity().y<0,"fall after removal");
    World paused;
    check(paused.add_kinematic_box(100,{0,1,0},{2,0.5,2},{})&&paused.add_body(1,box({0,2,0},{0.5,0.5,0.5})),"paused platform");
    for(int i=0;i<180;++i)check(bool(paused.step(dt,{0,-9.81,0},&g)),"paused support tick");
    check(!paused.body(1)->sleeping(),"kinematic support stays awake");
    World pile;check(pile.add_body(1,box({0,0.5,0},{0.5,0.5,0.5}))&&pile.add_body(2,box({0,1.49,0},{0.5,0.5,0.5})),"stack");
    bool extra=false;
    for(int i=0;i<240;++i){
        auto tick=pile.step(dt,{0,-9.81,0},&g);check(bool(tick),"stack tick");extra|=tick->solver_passes==24;
    }
    check(extra&&pile.body(2)->pose().center.y>1.3&&finite(pile.body(2)->velocity()),"stack remains supported");
    World sparse;
    check(sparse.add_body(1,box({0,2,0},{0.1,0.1,0.1},{240,0,0}))&&sparse.add_obstacle(1000,{1,2,0},{0.05,1,1}),"sparse fast body");
    for(BodyId id=1001;id<=1200;++id)check(sparse.add_obstacle(id,{double(id-1000)*5,2,0},{0.25,0.25,0.25}),"sparse obstacles");
    r=sparse.step(dt,{});
    check(r&&r->ccd_contacts==1&&r->sweep_broad_checks<10&&r->sweep_tests==1,"CCD sweep prunes sparse map");
    // Deliberately use a wide lower box: a partly overhanging crate
    // must not be put to sleep using a guessed support polygon.
    World stacks;
    check(stacks.add_body(1,box({0,0.5,0},{1,0.5,1}))&&stacks.add_body(2,box({0,1.49,0},{0.5,0.5,0.5}))&&
          stacks.add_body(3,box({8,0.5,0},{0.5,0.5,0.5})),"group fixture");
    for(int i=0;i<720;++i)check(bool(stacks.step(dt,{0,-9.81,0},&g)),"group settle");
    r=stacks.step(dt,{0,-9.81,0},&g);
    if(!r||r->sleeping_groups!=1||r->group_sleeping!=2||r->skipped_integrations!=3){
        if(r)std::cerr<<"stack groups="<<r->sleeping_groups<<" members="<<r->group_sleeping<<" skipped="<<r->skipped_integrations<<" contacts="<<r->contacts<<" passes="<<r->solver_passes<<'\n';
        for(auto id:{1u,2u}){
            const auto* b=stacks.body(id);
            const auto p=b->pose().center;
            std::cerr<<"body "<<id<<" center "<<p.x<<","<<p.y<<","<<p.z<<" speed "<<norm(b->velocity())<<" angular "<<norm(b->angular_velocity())<<" asleep "<<b->sleeping()<<'\n';
        }
    }
    check(r&&r->sleeping_groups==1&&r->group_sleeping==2&&r->skipped_integrations==3,"whole stack sleeps");
    check(stacks.body(2)->add_impulse({10,0,0},stacks.body(2)->pose().center),"disturb top");
    r=stacks.step(dt,{0,-9.81,0},&g);
    check(r&&r->group_wakes==1&&!stacks.body(1)->sleeping()&&!stacks.body(2)->sleeping()&&stacks.body(3)->sleeping(),"group wake isolated");
    World removal;
    check(removal.add_body(1,box({0,0.5,0},{1,0.5,1}))&&removal.add_body(2,box({0,1.49,0},{0.5,0.5,0.5})),"removal fixture");
    for(int i=0;i<720;++i)check(bool(removal.step(dt,{0,-9.81,0},&g)),"removal settle");
    check(removal.body(2)->sleeping(),"removal stack asleep");
    check(removal.add_body(3,box({8,0.5,0},{0.5,0.5,0.5}))&&removal.remove_bodies({3}),"remove unrelated body");
    r=removal.step(dt,{0,-9.81,0},&g);
    check(r&&r->group_wakes==0&&r->sleeping_groups==1&&removal.body(2)->sleeping(),"unrelated removal preserves sleeping stack");
    check(removal.add_body(3,box({8,3,0},{0.25,0.25,0.25})),"reuse removed id");
    r=removal.step(dt,{0,-9.81,0},&g);
    check(r&&r->group_wakes==0&&removal.body(2)->sleeping()&&removal.body(3)->velocity().y<0,"reused id integrates independently");
    check(removal.body(2)->sleeping()&&removal.remove_bodies({1}),"remove base");
    r=removal.step(dt,{0,-9.81,0},&g);
    check(r&&r->group_wakes==1&&!removal.body(2)->sleeping()&&removal.body(2)->velocity().y<0,"fall after base removed");
    // A long thin box rotates across a peg although both endpoint
    // orientations are clear. A center-only linear sweep cannot see it.
    auto rotor=make_box({0,3,0},{2,0.12,0.12});
    auto peg=make_box({1.25,3,1.25},{0.12,0.3,0.12});
    const Pose start{{0,3,0},{}},finish{{0,3,0},rotation_delta({0,-1,0},std::acos(-1.0)*0.5)};
    ShapeMotion moving{*rotor,start,finish},fixed{*peg,{peg->center,{}},{peg->center,{}}};
    check(!intersect(moving.at(0),*peg)&&!intersect(moving.at(1),*peg),"clear angular endpoints");
    std::size_t probes=0;bool exhausted=false;
    auto ah=angular_sweep(moving,fixed,probes,exhausted);
    check(ah&&!exhausted&&ah->fraction>0.1&&ah->fraction<0.9&&probes<=64,"angular sweep across peg");
    const auto q=pose_between(start,finish,0.5).rotation;
    check(std::abs(rotation_distance(start.rotation,q)-std::acos(-1.0)*0.25)<1e-8,"rotation interpolation");
    World rotor_world;
    auto rb=Body::box(start.center,{2,0.12,0.12},10);
    check(bool(rb),"rotor body");
    const double inertia=10*(4+0.12*0.12)/3;
    check(rb->reset(start,{}, {0,-inertia*std::acos(-1.0)*0.5/dt,0})&&rotor_world.add_body(1,std::move(*rb))&&rotor_world.add_obstacle(100,peg->center,peg->half),"rotor fixture");
    r=rotor_world.step(dt,{});
    check(r&&r->angular_ccd==1&&r->angular_probes>0&&rotation_distance(start.rotation,rotor_world.body(1)->pose().rotation)<1.4,"world angular clipping");
    // Repeated fast/idle ticks, changed topology and indexing toggles
    // must not expose any prior tick's sweep events or BVH bounds.
    {
        World reused;
        std::vector<MassBox> cells;
        for(int i=0;i<12;++i){
            MassBox cell;cell.center={0,0,double(i)*0.4};cell.half={0.05,0.2,0.15};cell.mass=1;
            cells.push_back(cell);
        }
        const auto configure=[&](World& w,double target_x,double speed,bool index,bool ccd){
            w.enable_shape_index(index);w.enable_ccd(ccd);w.enable_sleep(false);
            check(w.add_body(1,box({0,2,0},{0.1,0.1,0.1},{speed,0,0})),"scratch carrier");
            auto target=Body::compound(cells,{target_x,2,0});
            check(target&&w.add_body(2,std::move(*target)),"scratch compound");
            check(w.add_obstacle(100,{30,2,0},{0.5,0.5,0.5}),"scratch static obstacle");
        };
        bool built=false;
        for(unsigned pass=0;pass<8;++pass){
            const bool index=pass%3!=1,ccd=pass!=3;
            const double speed=pass==2?0:240;
            const double target_x=pass==4?10:1;
            World fresh;configure(fresh,target_x,speed,index,ccd);configure(reused,target_x,speed,index,ccd);
            auto actual=reused.step(dt,{}),expected=fresh.step(dt,{});
            check(actual&&expected,"scratch repeat step");
            built|=actual->swept_index_builds>0;
            check(actual->ccd_contacts==expected->ccd_contacts&&actual->contacts==expected->contacts&&
                actual->sweep_tests==expected->sweep_tests&&actual->swept_shape_checks==expected->swept_shape_checks&&
                actual->swept_index_builds==expected->swept_index_builds&&actual->normal_impulse==expected->normal_impulse&&
                actual->impacts.size()==expected->impacts.size(),"scratch report parity");
            if(!index)check(actual->swept_index_builds==0,"disabled index never reused");
            if(!ccd||speed==0)check(actual->ccd_contacts==0,"idle or disabled CCD no stale event");
            for(BodyId id:{1u,2u}){
                const auto* a=reused.body(id);const auto* b=fresh.body(id);
                const auto p=a->pose().center,q=b->pose().center,v=a->velocity(),z=b->velocity();
                check(p.x==q.x&&p.y==q.y&&p.z==q.z&&v.x==z.x&&v.y==z.y&&v.z==z.z,"scratch trajectory parity");
            }
            check(reused.remove_bodies({1,2})&&reused.remove_obstacle(100),"scratch topology removal");
            check(reused.step(dt,{}).has_value(),"empty world scratch reset");
        }
        check(built,"swept compound BVH exercised");
    }
    // Joint ranges must preserve type order, tolerate empty ranges and
    // skip broken historical slots after removing and reusing body IDs.
    {
        World reused;
        const auto configure=[](World& w,unsigned mode){
            w.enable_ccd(false);w.enable_sleep(false);
            check(w.add_body(1,box({0,3,0},{0.2,0.2,0.2},{0.25,0,0}))&&
                  w.add_body(2,box({2,3,0},{0.2,0.2,0.2})),"solver range bodies");
            if(mode&1)check(w.anchor(1,{0,3,0}),"solver pin");
            if(mode&2)check(w.rope(1,2,{0,3,0},{2,3,0},1.5).has_value(),"solver rope");
            if(mode&4)check(w.spring(1,2,{0,3,0},{2,3,0},1.5,100,2,1000,10000).has_value(),"solver spring");
            if(mode&8)check(w.actuator(1,2,JointKind::hinge,{1,3,0},{0,1,0},-1,1,1,100).has_value(),"solver actuator");
        };
        for(unsigned mode:{15u,0u,1u,2u,4u,8u,10u,5u,15u}){
            World fresh;configure(fresh,mode);configure(reused,mode);
            for(unsigned tick=0;tick<5;++tick){
                auto actual=reused.step(dt,{}),expected=fresh.step(dt,{});
                check(actual&&expected&&actual->solver_passes==expected->solver_passes&&
                    actual->contacts==expected->contacts&&actual->normal_impulse==expected->normal_impulse,"joint range report parity");
                for(BodyId id:{1u,2u}){
                    const auto* a=reused.body(id);const auto* b=fresh.body(id);
                    const auto p=a->pose().center,q=b->pose().center,v=a->velocity(),z=b->velocity();
                    const auto ar=a->pose().rotation,br=b->pose().rotation;
                    check(p.x==q.x&&p.y==q.y&&p.z==q.z&&v.x==z.x&&v.y==z.y&&v.z==z.z&&
                          ar.w==br.w&&ar.x==br.x&&ar.y==br.y&&ar.z==br.z,"joint range trajectory parity");
                }
            }
            check(reused.remove_bodies({1,2})&&reused.step(dt,{}).has_value(),"empty solver after topology removal");
        }
    }
    // Geometry slots survive ordinary ticks but every active shape and
    // AABB must be rebuilt when body counts, types or IDs change.
    {
        World reused;
        const auto configure=[](World& w,unsigned mode){
            w.enable_ccd(mode!=2);w.enable_shape_index(mode!=1);w.enable_sleep(false);
            check(w.add_body(40,box({0,2,0},{0.1,0.1,0.1},{mode==2?0.0:240.0,0,0})),"geometry carrier");
            if(mode==0||mode==3){
                std::vector<MassBox> cells;
                for(int i=0;i<12;++i){
                    MassBox cell;cell.center={0,0,double(i)*0.4};cell.half={0.05,0.2,0.15};cell.mass=1;
                    cells.push_back(cell);
                }
                auto target=Body::compound(cells,{1,2,0});
                check(target&&w.add_body(70,std::move(*target)),"geometry compound");
                check(w.add_obstacle(5,{30,2,0},{0.5,0.5,0.5}),"geometry distant obstacle");
            }else{
                check(w.add_obstacle(5,{1,2,0},{0.05,1,1}),"geometry static target");
                if(mode==2)check(w.add_obstacle(70,{20,2,0},{0.2,0.2,0.2}),"geometry former dynamic ID");
            }
        };
        for(unsigned mode:{0u,1u,2u,3u,1u,0u}){
            World fresh;configure(fresh,mode);configure(reused,mode);
            for(unsigned tick=0;tick<3;++tick){
                auto actual=reused.step(dt,{}),expected=fresh.step(dt,{});
                check(actual&&expected&&actual->contacts==expected->contacts&&
                    actual->broad_pairs==expected->broad_pairs&&actual->box_tests==expected->box_tests&&
                    actual->ccd_contacts==expected->ccd_contacts&&actual->sweep_tests==expected->sweep_tests&&
                    actual->shape_aabb_checks==expected->shape_aabb_checks&&
                    actual->normal_impulse==expected->normal_impulse,"geometry report parity");
                for(const auto& [id,b]:fresh.bodies()){
                    const auto* c=reused.body(id);check(c!=nullptr,"geometry live ID");
                    const auto p=b.pose().center,q=c->pose().center,v=b.velocity(),z=c->velocity();
                    check(p.x==q.x&&p.y==q.y&&p.z==q.z&&v.x==z.x&&v.y==z.y&&v.z==z.z,"geometry trajectory parity");
                }
            }
            check(reused.remove_bodies(mode==0||mode==3?std::set<BodyId>{40,70}:std::set<BodyId>{40}),"geometry body removal");
            check(reused.remove_obstacle(5),"geometry obstacle removal");
            if(mode==2)check(reused.remove_obstacle(70),"geometry former dynamic removal");
            // Do not step the empty world: retain the previous slots for
            // the next configuration and exercise their reassignment.
        }
        check(reused.step(dt,{}).has_value(),"geometry empty world");
    }
    {
        // IDs in the dynamic and static ranges are intentionally interleaved.
        // A wheel-only sweep hits a wall outside the chassis path.
        World wheels;
        check(wheels.add_body(40,box({0,2,0},{0.1,0.1,0.1},{240,0,0}))&&
              wheels.add_obstacle(5,{1,2,2},{0.05,0.5,0.5}),"wheel lookup fixture");
        auto wheel=make_box({0,2,2},{0.1,0.1,0.1});check(wheel.has_value(),"wheel lookup geometry");
        const std::vector<WheelSideSweep> requests{{5,40,*wheel},{40,999,*wheel},{40,5,*wheel}};
        auto report=wheels.step(dt,{},nullptr,requests);
        check(report&&report->ccd_contacts==1&&wheels.body(40)->pose().center.x<1,"wheel lookup skips invalid IDs and finds static target");
    }
    std::cout<<"sleep, stack and CCD checks passed\n";
}
