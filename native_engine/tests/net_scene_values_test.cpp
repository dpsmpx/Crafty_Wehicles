// Value codec only: no World, Vehicle, Host or GL dependency.
#include "net_visual.h"
#include "net_replica.h"
#include "render_primitives.h"
#include <cstdlib>
#include <limits>
namespace n=cv::net;
namespace r=cv::render;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    n::Snapshot snapshot{7,11,{}};
    for(unsigned id=1;id<=3;++id){
        r::Instance i;i.key={r::Kind::wheel,id,0,1};i.owner=1;i.shape.center={double(id),0,0};
        snapshot.scene.instances.push_back(i);
        snapshot.scene.wheel_mounts.push_back({{double(id)+0.5,0.5,0},{double(id),0.5,0},i.shape.center,i.key});
    }
    check(n::valid(snapshot)&&n::valid_wheel_mounts(snapshot.scene));
    auto wire=n::encode_visual_snapshot(snapshot);check(bool(wire));
    auto unsorted=snapshot;std::reverse(unsorted.scene.instances.begin(),unsorted.scene.instances.end());
    std::reverse(unsorted.scene.wheel_mounts.begin(),unsorted.scene.wheel_mounts.end());
    check(n::valid(unsorted)&&n::valid_wheel_mounts(unsorted.scene));
    check(n::encode_visual_snapshot(unsorted)==wire);
    auto duplicate=snapshot;duplicate.scene.instances.push_back(duplicate.scene.instances.front());check(!n::valid(duplicate));
    duplicate=snapshot;duplicate.scene.instances.insert(duplicate.scene.instances.begin(),duplicate.scene.instances.front());check(!n::valid(duplicate));
    duplicate=snapshot;duplicate.scene.wheel_mounts.push_back(duplicate.scene.wheel_mounts.front());check(!n::valid_wheel_mounts(duplicate.scene));
    duplicate=snapshot;duplicate.scene.wheel_mounts.insert(duplicate.scene.wheel_mounts.begin(),duplicate.scene.wheel_mounts.front());check(!n::valid_wheel_mounts(duplicate.scene));
    auto missing=snapshot;missing.scene.wheel_mounts.back().key.id=99;check(!n::valid_wheel_mounts(missing.scene));
    auto bad=snapshot;bad.scene.wheel_mounts.front().mount.y=std::numeric_limits<double>::quiet_NaN();check(!n::valid_wheel_mounts(bad.scene));
    n::Replica replica(7);check(replica.receive(*wire));check(replica.current()->scene.wheel_mounts.size()==3);
    check(r::primitive(cv::physics::ShapeKind::box).indices.size()==36);
}
