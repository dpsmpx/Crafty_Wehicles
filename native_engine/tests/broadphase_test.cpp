#include "workbench.h"
#include <iostream>
#include <cstdlib>
#include <chrono>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    std::vector<Aabb> boxes;
    for(int i=0;i<128;++i)boxes.push_back({{double(i),0,0},{double(i)+0.4,0.4,0.4}});
    BoxIndex index,reference;index.reset(boxes);
    std::size_t fast=0,slow=0;std::vector<std::size_t> a,b;
    for(int i=0;i<128;++i){
        const Aabb q{{double(i)-0.25,-0.1,-0.1},{double(i)+0.25,0.5,0.5}};
        index.query(q,boxes,a,fast);reference.query(q,boxes,b,slow);
        check(a==b,"exact candidate parity");
    }
    check(fast<slow/3,"hierarchy reduces sparse AABB checks");
    // Refit after a complete spatial permutation, without changing
    // stable shape IDs. Exact query results must still match brute force.
    std::reverse(boxes.begin(),boxes.end());check(index.refit(boxes),"refit");
    for(int i=0;i<128;++i){
        const Aabb q{{double(i)-0.25,-0.1,-0.1},{double(i)+0.25,0.5,0.5}};
        index.query(q,boxes,a,fast);reference.query(q,boxes,b,slow);
        check(a==b,"refit candidate parity");
    }
    // Enclosing queries retain original stable IDs while skipping leaf tests.
    const Aabb all{{-1,-1,-1},{129,1,1}};
    std::size_t contained_checks=0,reference_checks=0;
    index.query(all,boxes,a,contained_checks);reference.query(all,boxes,b,reference_checks);
    check(a==b&&a.size()==128&&contained_checks==1,"contained subtree parity");
    const Aabb partial{{20,-1,-1},{100,1,1}};
    index.query(partial,boxes,a,contained_checks);reference.query(partial,boxes,b,reference_checks);
    check(a==b,"mixed contained and partial subtrees");
    boxes.pop_back();check(!index.refit(boxes),"refit topology size guard");
    index.query(all,boxes,a,contained_checks);reference.query(all,boxes,b,reference_checks);
    check(a==b&&a.size()==127,"size mismatch falls back safely");
    boxes.clear();index.query(all,boxes,a,contained_checks);check(a.empty(),"empty mismatch clears output");
    auto fixture=[](){
        World w;
        std::vector<MassBox> cells;
        for(int z=0;z<8;++z)for(int x=0;x<16;++x){
            MassBox s;s.center={double(x),0,double(z)};s.half={0.45,0.45,0.45};s.mass=1;cells.push_back(s);
        }
        auto l=Body::compound(cells,{0,3,0}),r=Body::compound(cells,{0.8,3,0});
        check(l&&r&&w.add_body(1,std::move(*l))&&w.add_body(2,std::move(*r)),"compound fixture");
        for(unsigned i=100;i<120;++i)check(w.add_obstacle(i,{double(i),3,0},{0.5,0.5,0.5}),"static cache fixture");
        w.enable_ccd(false);return w;
    };
    auto accelerated=fixture(),baseline=fixture();baseline.enable_shape_index(false);baseline.enable_static_cache(false);
    {
        Compound reused;
        std::vector<Aabb> cached_bounds;
        const auto* compound_body=accelerated.body(1);
        auto single=Body::box({3,2,1},{0.5,0.25,0.75},10);
        check(bool(single),"single body bounds fixture");
        const auto verify=[&](const Body& body,const Pose& pose){
            collider_into(reused,body,pose,&cached_bounds);
            check(reused.boxes.size()==body.local_cells().size()&&cached_bounds.size()==reused.boxes.size(),"cached bounds count");
            auto total=bounds(reused.boxes.front());
            for(std::size_t k=0;k<reused.boxes.size();++k){
                const auto expected=bounds(reused.boxes[k]);
                check(norm(cached_bounds[k].low-expected.low)==0&&norm(cached_bounds[k].high-expected.high)==0,"exact per-shape AABB");
                total=unite(total,expected);
            }
            check(norm(total.low-reused.bounds.low)==0&&norm(total.high-reused.bounds.high)==0,"exact union AABB");
            const auto reference_collider=collider_at(body,pose);
            check(reference_collider.boxes.size()==reused.boxes.size()&&norm(reference_collider.bounds.low-total.low)==0&&
                  norm(reference_collider.bounds.high-total.high)==0,"value API bounds parity");
        };
        verify(*compound_body,compound_body->pose());
        const auto shape_capacity=reused.boxes.capacity(),bounds_capacity=cached_bounds.capacity();
        for(unsigned pass=0;pass<4;++pass){
            verify(*single,{{double(pass),4,-2},rotation_delta({0,1,0},0.25*pass)});
            verify(*compound_body,{{double(pass),3,0},rotation_delta({0,0,1},0.2*pass)});
            check(reused.boxes.capacity()==shape_capacity&&cached_bounds.capacity()==bounds_capacity,"CCD scratch capacity reused across topology");
        }
    }
    std::size_t n=0,m=0;
    const auto start=std::chrono::steady_clock::now();
    for(int i=0;i<8;++i){
        auto x=accelerated.step(1.0/120,{}),y=baseline.step(1.0/120,{});
        check(x&&y&&x->contacts==y->contacts&&x->box_tests==y->box_tests,"solver contact parity");
        n+=x->shape_aabb_checks;m+=y->shape_aabb_checks;
        for(auto id:{1u,2u}){
            const auto* p=accelerated.body(id),*q=baseline.body(id);
            check(norm(p->pose().center-q->pose().center)<1e-10&&norm(p->velocity()-q->velocity())<1e-10&&
                  norm(p->angular_momentum()-q->angular_momentum())<1e-10,"simulation parity");
        }
        check(i==0?x->static_cache_misses==20:x->static_cache_hits==20,"static bounds reuse");
        check(i==0?x->index_rebuilds==2:x->index_refits==2,"persistent hierarchy");
        check(x->total_ms>=0&&x->integrate_ms>=0&&x->ccd_ms>=0&&x->contacts_ms>=0&&x->solve_ms>=0&&
              x->total_ms+1e-8>=x->integrate_ms+x->ccd_ms+x->contacts_ms+x->solve_ms,"stage timings");
    }
    check(n<m/2,"compound broad phase savings");
    check(accelerated.remove_obstacle(100)&&accelerated.add_obstacle(100,{99,3,0},{1,1,1}),"replace obstacle");
    auto rr=accelerated.step(1.0/120,{});check(rr&&rr->static_cache_misses==1,"cache invalidation");
    // Fast compound target plus many irrelevant compounds. A swept
    // hierarchy is built only for the target that reaches a shape query.
    auto ccd_fixture=[](){
        World w;
        auto projectile=Body::box({0,3,0},{0.2,0.2,0.2},10);
        check(projectile&&projectile->reset({{0,3,0},{}},{240,0,0})&&w.add_body(1,std::move(*projectile)),"CCD projectile");
        std::vector<MassBox> cells;
        for(int z=-6;z<=6;++z){
            MassBox s;s.center={0,0,double(z)};s.half={0.1,0.4,0.4};s.mass=5;cells.push_back(s);
        }
        for(unsigned id=2;id<=18;++id){
            auto body=Body::compound(cells,{id==2?1.0:double(id)*20,3,0});
            check(body&&w.add_body(id,std::move(*body)),"CCD compound");
        }
        return w;
    };
    auto swept_fast=ccd_fixture(),swept_reference=ccd_fixture();
    swept_reference.enable_shape_index(false);
    auto sx=swept_fast.step(1.0/120,{}),sy=swept_reference.step(1.0/120,{});
    check(sx&&sy&&sx->ccd_contacts==1&&sx->ccd_contacts==sy->ccd_contacts&&sx->sweep_tests==sy->sweep_tests,"lazy CCD index contact parity");
    check(sx->swept_index_builds==1&&sy->swept_index_builds==0,"only queried compound builds swept hierarchy");
    check(sx->contacts==sy->contacts&&sx->box_tests==sy->box_tests,"discrete contact parity after CCD");
    for(unsigned id=1;id<=18;++id){
        const auto* p=swept_fast.body(id);const auto* q=swept_reference.body(id);
        check(norm(p->pose().center-q->pose().center)<1e-10&&norm(p->velocity()-q->velocity())<1e-10&&
              norm(p->angular_momentum()-q->angular_momentum())<1e-10,"lazy CCD simulation parity");
    }
    World rotor;
    std::vector<MassBox> blades;
    for(double x:{-1.5,1.5}){
        MassBox s;s.center={x,0,0};s.half={0.5,0.12,0.12};s.mass=5;blades.push_back(s);
    }
    Tensor inertia;auto rb=Body::compound(blades,{0,3,0},&inertia);
    check(rb&&rb->reset({{0,3,0},{}},{},{0,-inertia.yy*std::acos(-1.0)*60,0})&&rotor.add_body(1,std::move(*rb))&&
          rotor.add_obstacle(100,{1.25,3,1.25},{0.12,0.3,0.12}),"compound rotor");
    auto rot=rotor.step(1.0/120,{});
    check(rot&&rot->angular_ccd==1&&rot->angular_probes<=4096&&rotation_distance({},rotor.body(1)->pose().rotation)<1.4,"compound angular clip");
    auto map=cv::maps::stress_yard();check(cv::maps::valid(map),"stress map");
    auto bytes=cv::maps::encode(map);cv::maps::Definition decoded;
    check(bytes&&cv::maps::decode(*bytes,decoded)&&cv::maps::encode(decoded)==bytes,"stress map roundtrip");
    auto d=cv::engineering::preset("rover");check(bool(d),"rover");
    auto v=cv::maps::instantiate(map,*d);auto g=cv::maps::ground(map);
    check(v&&g&&v->world().body_count()==37,"stress bodies");
    for(int i=0;i<240;++i){
        auto tick=v->step(1.0/120,{},*g);check(bool(tick),"stress tick");
        for(const auto& [id,body]:v->world().bodies()){(void)id;check(finite(body.pose().center)&&finite(body.velocity()),"finite stress state");}
    }
    std::cout<<"AABB checks indexed="<<n<<" reference="<<m<<" query indexed="<<fast<<" reference="<<slow
             <<" fixture+stress ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<'\n';
}
