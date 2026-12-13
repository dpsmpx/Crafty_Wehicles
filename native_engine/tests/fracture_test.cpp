#include "fracture.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-7){return std::abs(a-b)<e;}
int main(){
    cv::domain::Blueprint b;
    auto add=[&](const char* kind,cv::vehicle::Cell p){auto id=b.next_id;check(cv::domain::add_part(b,kind,p)==cv::domain::Fault::none,"part");return id;};
    auto a=add("cab",{0,1,0});auto bridge=add("block",{0,1,1});auto motor=add("motor",{0,1,2});
    add("wheel_drive",{-1,1,0});add("wheel_drive",{1,1,0});
    add("wheel_free",{-1,1,2});add("wheel_free",{1,1,2});
    auto original=b;
    cv::domain::Plan plan;check(cv::domain::plan(b,plan)==cv::domain::Fault::none&&plan.clusters.size()==1,"assembly");
    const auto& cluster=plan.clusters[0];
    auto body=Body::create(cluster,{2,3,4});check(bool(body),"body");
    auto pose=body->pose();pose.rotation=rotation_delta({0,1,0},0.3);
    check(body->reset(pose,{3,2,1},{5,40,9}),"moving body");
    auto d=Damage::create(b);check(bool(d),"damage");
    check(d->hit(bridge,1)&&d->health(bridge)<1&&d->health(bridge)>0,"partial hit");
    auto repaired=*d;
    check(near(repaired.repairable(bridge),1)&&near(repaired.repair(bridge,0.25),0.25)&&
          near(repaired.repairable(bridge),0.75)&&near(repaired.repair(bridge,10),0.75)&&
          repaired.health(bridge)==1&&near(d->repairable(bridge),1),"repair and copy parity");
    check(repaired.repair(999,1)==0&&repaired.repair(bridge,-1)==0&&repaired.repair(bridge,NAN)==0,"invalid repair");
    check(d->hit(bridge,10000)&&d->destroyed().contains(bridge)&&!d->hit(bridge,1),"destroyed once");
    check(!d->hit(a,-1)&&!d->hit(999,1),"invalid hit");
    check(d->repairable(bridge)==0&&d->repair(bridge,100)==0&&d->health(bridge)==0,"destroyed remains destroyed");
    auto pieces=fracture(b,cluster,*body,d->destroyed(),d->broken());
    check(pieces&&pieces->size()==3,"separate front rear and debris");
    auto reversed=cluster;std::reverse(reversed.parts.begin(),reversed.parts.end());
    const auto ordered=fracture(b,reversed,*body,d->destroyed(),d->broken());
    check(ordered&&ordered->size()==pieces->size(),"fragment permutation count");
    for(std::size_t k=0;k<pieces->size();++k){
        const auto& lhs=(*pieces)[k];const auto& rhs=(*ordered)[k];
        check(lhs.cluster.parts==rhs.cluster.parts&&lhs.cluster.wheels==rhs.cluster.wheels&&
              lhs.cluster.shapes.size()==rhs.cluster.shapes.size()&&lhs.cluster.properties.mass==rhs.cluster.properties.mass&&
              norm(lhs.body.pose().center-rhs.body.pose().center)==0&&norm(lhs.body.velocity()-rhs.body.velocity())==0,
              "fragment permutation parity");
    }
    auto invalid=cluster;invalid.shapes.front().mass=0;
    check(!fracture(b,invalid,*body,d->destroyed(),d->broken()),"invalid cell rejected");
    double total=0;Vec3 linear{},angular{};
    bool cab=false,rear=false,debris=false;
    for(const auto& p:*pieces){
        const double mass=p.cluster.properties.mass;total+=mass;
        const auto v=p.body.velocity();
        linear=linear+v*mass;
        angular=angular+p.body.angular_momentum()+cross(p.body.pose().center-body->pose().center,v*mass);
        check(norm(v-body->point_velocity(p.body.pose().center))<1e-7,"inherited point velocity");
        if(std::find(p.cluster.parts.begin(),p.cluster.parts.end(),a)!=p.cluster.parts.end())cab=p.cluster.wheels.size()==2;
        if(std::find(p.cluster.parts.begin(),p.cluster.parts.end(),motor)!=p.cluster.parts.end())rear=p.cluster.wheels.size()==2&&p.cluster.power>0;
        if(p.cluster.parts.size()==1&&p.cluster.parts[0]==bridge)debris=p.cluster.power==0;
    }
    check(cab&&rear&&debris,"fragment ownership");
    check(near(total,cluster.properties.mass),"mass conservation");
    check(norm(linear-body->velocity()*total)<1e-6,"linear momentum");
    check(norm(angular-body->angular_momentum())<1e-5,"angular momentum");
    check(!fracture(b,cluster,*body,d->destroyed(),{},2),"fragment budget");
    auto split=fracture(b,cluster,*body,{}, {bond(bridge,motor)});
    check(split&&split->size()==2,"broken bond");
    check(b==original,"immutable design");
    std::cout<<"fracture checks passed\n";
}
