#pragma once
// Inline definitions included after World is declared.
namespace cv::physics {
    // Implicit compliant distance constraint. The impulse accumulator is
    // reset per tick, not per solver iteration. Both compression and tension
    // are supported; damping works on relative anchor velocity.
inline void World::solve_spring(Spring& s,Body& a,Body* b,double dt){
        if(s.broken)return;
        const auto pa=a.point_from_local(s.local_a),pb=b?b->point_from_local(s.local_b):s.local_b;
        const auto delta=pb-pa;const double distance=norm(delta);
        if(distance<1e-8)return;
        const auto n=delta/distance;
        const double inv=a.point_inverse_mass(pa,n)+(b?b->point_inverse_mass(pb,n):0);
        const double velocity=dot((b?b->point_velocity(pb):Vec3{})-a.point_velocity(pa),n);
        const double scale=s.damping+dt*s.stiffness;
        if(scale<=0||inv<=1e-12)return;
        const double gamma=1/(dt*scale);
        const double bias=(distance-s.rest)*s.stiffness/scale;
        const double desired=s.impulse+(velocity+bias-gamma*s.impulse)/(inv+gamma);
        if(std::abs(desired)/dt>s.break_force){s.broken=true;s.force=0;return;}
        const double next=std::clamp(desired,-s.max_force*dt,s.max_force*dt);
        const auto j=n*(next-s.impulse);
        s.impulse=next;s.force=next/dt;
        a.add_impulse(j,pa);if(b)b->add_impulse(j*(-1),pb);
    }
inline void World::solve_rope(Rope& rope,Body& a,Body* b,double dt){
        if(rope.broken)return;
        const auto pa=a.point_from_local(rope.local_a),pb=b?b->point_from_local(rope.local_b):rope.local_b;
        const auto delta=pb-pa;
        const double distance=norm(delta);
        if(distance<1e-8)return;
        const auto axis=delta/distance;
        const double k=a.point_inverse_mass(pa,axis)+(b?b->point_inverse_mass(pb,axis):0);
        if(k<=1e-12)return;
        const double separation=dot((b?b->point_velocity(pb):Vec3{})-a.point_velocity(pa),axis);
        // No compression. Allow the remaining slack to be used during dt;
        // correct excess length gradually without a hard position teleport.
        const double gap=distance-rope.length;
        const double allowed=gap>0?-std::min(3.0,0.2*gap/dt):-gap/dt;
        const double desired=std::max(0.0,rope.tension_impulse+(separation-allowed)/k);
        const double threshold=rope.break_force>0?rope.break_force*dt:rope.max_impulse;
        if(desired>threshold){rope.broken=true;return;}
        const double next=rope.max_force>0?std::min(desired,rope.max_force*dt):desired;
        const auto impulse=axis*(next-rope.tension_impulse);
        rope.tension_impulse=next;
        a.add_impulse(impulse,pa);
        if(b)b->add_impulse(impulse*(-1),pb);
    }
inline void World::solve_pin(Pin& pin,Body& a,Body* b,double dt){
        if(pin.broken)return;
        const auto pa=a.point_from_local(pin.local_a),pb=b?b->point_from_local(pin.local_b):pin.local_b;
        const auto error=pb-pa;
        for(auto axis:std::array<Vec3,3>{{{1,0,0},{0,1,0},{0,0,1}}}){
            const double k=a.point_inverse_mass(pa,axis)+(b?b->point_inverse_mass(pb,axis):0);
            if(k<=1e-12)continue;
            const double relative=dot((b?b->point_velocity(pb):Vec3{})-a.point_velocity(pa),axis);
            const double bias=std::clamp(dot(error,axis)*0.15/dt,-3.0,3.0);
            const auto j=axis*(-(relative+bias)/k);
            const auto next=pin.accumulated+j;
            if(norm(next)>pin.max_impulse){pin.broken=true;return;}
            pin.accumulated=next;
            a.add_impulse(j*(-1),pa);if(b)b->add_impulse(j,pb);
        }
    }
} // namespace cv::physics
