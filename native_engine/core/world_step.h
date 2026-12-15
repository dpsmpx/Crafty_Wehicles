#pragma once
#include <span>
// Inline definitions included after World is declared.
namespace cv::physics {
inline std::optional<WorldReport> World::step(double dt,Vec3 gravity,const Ground* ground,
                                    const std::vector<WheelSideSweep>& wheel_sweeps){
        if(!std::isfinite(dt)||dt<=0||dt>1.0/30||!finite(gravity)||(ground&&!ground->valid()))return std::nullopt;
        // Path phase is advanced once per authoritative physics tick.
        for(auto& [id,p]:paths_){
            p.phase=std::fmod(p.phase+dt,p.motion.period);
            const double t=0.5*(1-std::cos(2*std::acos(-1.0)*p.phase/p.motion.period));
            kinematic_velocity_.at(id)=(p.start+p.motion.travel*t-obstacles_.at(id).center)/dt;
        }
        // Validate every prescribed endpoint before mutating obstacle poses.
        for(const auto& [id,v]:kinematic_velocity_)
            if(!finite(obstacles_.at(id).center+v*dt))return std::nullopt;
        using Clock=std::chrono::steady_clock;
        const auto started=Clock::now();
        const auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
        WorldReport report;
        std::map<std::pair<BodyId,BodyId>,Impact> strongest;
        const auto impact=[&](Impact event){
            if(event.severity()<=0)return;
            auto [it,inserted]=strongest.try_emplace(std::minmax(event.a,event.b),event);
            if(!inserted&&event.severity()>it->second.severity())it->second=event;
        };
        std::set<BodyId> linked,touched,disturbed;
        // Body topology is unchanged throughout step(); the map's stable
        // iteration order also identifies the quiet-time snapshot.
        auto& quiet_before=scratch_.quiet_before;quiet_before.clear();
        quiet_before.reserve(bodies_.size());
        auto& stack_pairs=scratch_.stack_pairs;stack_pairs.clear();
        std::set<BodyId> stack_blocked;
        bool stack_contact=false;
        std::set<BodyId> stack_ground;
        const auto collect=[&](const auto& links){for(const auto& l:links)if(!l.broken){linked.insert(l.a);if(l.b)linked.insert(l.b);}};
        collect(pins_);collect(actuators_);collect(ropes_);collect(springs_);
        // The collision passes precede constraint solving, and do not
        // change joint topology. Build exact unordered pair exclusions
        // once per tick rather than scanning every pin and actuator per pair.
        auto& collision_exclusions=scratch_.exclusions;collision_exclusions.clear();
        collision_exclusions.reserve(pins_.size()+actuators_.size());
        const auto collect_exclusions=[&](const auto& links){
            for(const auto& link:links)if(!link.broken&&link.b)
                collision_exclusions.emplace_back(std::min(link.a,link.b),std::max(link.a,link.b));
        };
        collect_exclusions(pins_);collect_exclusions(actuators_);
        std::sort(collision_exclusions.begin(),collision_exclusions.end());
        collision_exclusions.erase(std::unique(collision_exclusions.begin(),collision_exclusions.end()),collision_exclusions.end());
        const auto tick_excluded=[&](BodyId first,BodyId second){
            return std::binary_search(collision_exclusions.begin(),collision_exclusions.end(),
                std::pair{std::min(first,second),std::max(first,second)});
        };
        // Conservative first water solver: no cached dry support/sleep on
        // wet maps. Revalidation of individual wet islands comes later.
        const bool can_sleep=sleep_enabled_&&ground&&ground->water.empty()&&std::abs(gravity.x)<1e-9&&std::abs(gravity.z)<1e-9&&gravity.y<-0.1;
        std::set<BodyId> grouped;
        const auto wake_stack=[&](const Stack& group){
            for(const auto& [id,parent]:group){
                (void)parent;if(auto* b=body(id))b->wake();
                grouped.erase(id);stack_blocked.insert(id);
            }
            ++report.group_wakes;
        };
        // Revalidate all previously sleeping members before integration.
        // Removing a body, a support change, a new joint or an external
        // force on any member invalidates the entire saved group.
        for(const auto& group:sleeping_stacks_){
            if(can_sleep&&valid_stack(group,*ground,linked)&&
               std::all_of(group.begin(),group.end(),[&](const auto& e){return body(e.first)->sleeping();})){
                for(const auto& [id,parent]:group){(void)parent;grouped.insert(id);}
            }else wake_stack(group);
        }
        const auto wake_member=[&](BodyId id){
            if(!grouped.contains(id))return;
            for(const auto& group:sleeping_stacks_)if(group.contains(id)){wake_stack(group);break;}
        };
        for(auto& [id,b]:bodies_){
            quiet_before.push_back(b.quiet_seconds());
            if(b.sleeping()&&can_sleep&&!linked.contains(id)&&(grouped.contains(id)||b.flat_support(*ground)||static_support(b))){
                b.rest_tick();++report.skipped_integrations;report.ground_reports.emplace(id,StepReport{});continue;
            }
            if(b.sleeping())b.wake();
            auto r=ground?b.step_ground(dt,gravity,*ground):b.step(dt,gravity,std::nullopt);
            if(!r)return std::nullopt;
            report.ground_reports.emplace(id,*r);
            if(r->impact_speed>4)impact({id,0,r->impact_point,r->impact_speed,r->impact_impulse});
        }
        // Scratch owns values only. Bind tick-local references after resize,
        // and never resize geometry again while these proxies are in use.
        struct Proxy {BodyId id;Body* body;Compound& shape;std::vector<Aabb>& boxes;Vec3 velocity{};const BoxIndex* index{};};
        auto& geometry=scratch_.geometry;
        geometry.resize(bodies_.size()+obstacles_.size());
        std::vector<Proxy> proxies;
        proxies.reserve(geometry.size());
        for(auto& [id,b]:bodies_){
            auto& slot=geometry[proxies.size()];
            auto& proxy=proxies.emplace_back(Proxy{id,&b,slot.shape,slot.boxes});
            collider_into(proxy.shape,b,b.pose(),&proxy.boxes);
        }
        const auto dynamic_count=proxies.size();
        for(auto& [id,b]:obstacles_){
            const auto v=kinematic_velocity(id).value_or(Vec3{});
            b.center=b.center+v*dt;
            Aabb bb;
            if(static_cache_enabled_&&!kinematic_velocity_.contains(id)){
                auto it=static_bounds_.find(id);
                if(it==static_bounds_.end()){bb=bounds(b);static_bounds_.emplace(id,bb);++report.static_cache_misses;}
                else{bb=it->second;++report.static_cache_hits;}
            }else bb=bounds(b);
            auto& slot=geometry[proxies.size()];
            slot.shape.boxes.assign(1,b);slot.shape.bounds=bb;slot.boxes.assign(1,bb);
            proxies.push_back({id,nullptr,slot.shape,slot.boxes,v});
        }
        const auto integrated=Clock::now();
        report.integrate_ms=ms(started,integrated);
        contacts_.clear();
        auto& candidates=scratch_.candidates;candidates.clear();
        auto& shape_candidates=scratch_.shape_candidates;shape_candidates.clear();
        auto& swept_pairs=scratch_.swept_pairs;swept_pairs.clear();
        if(ccd_enabled_){
            // Reset every active value, including angular/linear flags when
            // an obstacle replaces a dynamic proxy at the same slot.
            auto& motion=scratch_.motion;motion.assign(proxies.size(),WorldStepScratch::Motion{});
            bool fast=!wheel_sweeps.empty();
            for(std::size_t k=0;k<proxies.size();++k)if(auto* b=proxies[k].body){
                const auto& a=b->previous_pose();const auto& z=b->pose();
                motion[k].delta=z.center-a.center;
                const auto q=a.rotation,r=z.rotation;
                motion[k].linear=std::abs(q.w*r.w+q.x*r.x+q.y*r.y+q.z*r.z)>0.99995;
                motion[k].from=a;motion[k].to=z;
                motion[k].angular=angular_ccd_enabled_&&!motion[k].linear&&!linked.contains(proxies[k].id)&&norm(b->angular_velocity())*dt<3.0;
                fast|=norm(motion[k].delta)>0.025||motion[k].angular;
            }else{
                motion[k].delta=proxies[k].velocity*dt;
                motion[k].from={proxies[k].shape.boxes.front().center-motion[k].delta,{}};
                motion[k].to={proxies[k].shape.boxes.front().center,{}};
                fast|=norm(motion[k].delta)>0.025;
            }
            if(fast){
                // Sweep broad phase uses the union of endpoint bounds.
                // Fixed-orientation tests are limited to significant relative
                // displacement. One earliest event per body per tick.
                auto& starts=scratch_.starts;starts.resize(proxies.size());
                auto& swept=scratch_.swept;swept.clear();
                auto& swept_boxes=scratch_.swept_boxes;swept_boxes.resize(proxies.size());
                auto& swept_indices=scratch_.swept_indices;swept_indices.resize(proxies.size());
                auto& swept_index_ready=scratch_.swept_index_ready;swept_index_ready.assign(proxies.size(),false);
                const BoxIndex swept_reference;
                swept.reserve(proxies.size());
                for(std::size_t k=0;k<proxies.size();++k){
                    const auto& p=proxies[k];
                    auto& start=starts[k];
                    auto& boxes=swept_boxes[k];
                    if(p.body){
                        collider_into(start,*p.body,p.body->previous_pose(),&boxes);
                    }else{
                        start=p.shape;
                        start.boxes.front().center=start.boxes.front().center-motion[k].delta;
                        start.bounds=bounds(start.boxes.front());
                        boxes.assign(1,start.bounds);
                    }
                    // Previous-pose per-shape bounds are consumed in place.
                    // Dynamic current bounds were already computed above;
                    // retain the original direct static CCD bounds path.
                    for(std::size_t u=0;u<p.shape.boxes.size();++u){
                        boxes[u]=motion[k].angular?angular_bounds({start.boxes[u],motion[k].from,motion[k].to}):
                            unite(boxes[u],p.body?p.boxes[u]:bounds(p.shape.boxes[u]));
                    }
                    auto total=boxes.front();for(std::size_t u=1;u<boxes.size();++u)total=unite(total,boxes[u]);
                    swept.push_back(total);
                }
                // Most distant compounds never reach narrow-phase CCD.
                // Build their swept BVH only on the first actual query.
                const auto query_swept=[&](std::size_t a,std::size_t u,std::size_t b){
                    if(shape_index_enabled_&&!swept_index_ready[b]&&swept_boxes[b].size()>8){
                        swept_indices[b].reset(swept_boxes[b]);
                        swept_index_ready[b]=true;++report.swept_index_builds;
                    }
                    // An index from a prior tick is never queried until
                    // rebuilt for the current swept bounds. The linear path
                    // also stays linear after disabling shape indexing.
                    const auto& index=swept_index_ready[b]?swept_indices[b]:swept_reference;
                    index.query(swept_boxes[a][u],swept_boxes[b],shape_candidates,report.swept_shape_checks);
                };
                auto& events=scratch_.events;events.clear();
                // Stable sweep-and-prune over swept bounds, rather than a
                // quadratic scan of all static and dynamic proxies.
                auto& order=scratch_.order;order.clear();
                order.reserve(proxies.size());for(std::size_t k=0;k<proxies.size();++k)order.push_back(k);
                std::sort(order.begin(),order.end(),[&](auto a,auto b){
                    return swept[a].low.x==swept[b].low.x?proxies[a].id<proxies[b].id:swept[a].low.x<swept[b].low.x;
                });
                for(std::size_t i=0;i<order.size();++i)for(std::size_t j=i+1;j<order.size();++j){
                    if(swept[order[j]].low.x>swept[order[i]].high.x)break;
                    ++report.sweep_broad_checks;
                    const auto a=std::min(order[i],order[j]),b=std::max(order[i],order[j]);
                    const auto& x=proxies[a];const auto& y=proxies[b];
                    if((!x.body&&!y.body)||!overlaps(swept[a],swept[b])||tick_excluded(x.id,y.id))continue;
                    const bool angular=motion[a].angular||motion[b].angular;
                    if(angular){
                        if((!motion[a].linear&&!motion[a].angular)||(!motion[b].linear&&!motion[b].angular)||
                           linked.contains(x.id)||linked.contains(y.id))continue;
                        // Compound shape pairs share a strict global SAT-probe
                        // budget; preserve earliest known event and discrete
                        // fallback when a later candidate cannot be resolved.
                        std::optional<SweepHit> earliest;
                        for(std::size_t u=0;u<starts[a].boxes.size();++u){
                            if(report.angular_probes>=4096){++report.angular_exhausted;break;}
                            query_swept(a,u,b);
                            for(auto v:shape_candidates){
                                if(report.angular_probes>=4096){++report.angular_exhausted;break;}
                                bool exhausted=false;
                                const ShapeMotion ma{starts[a].boxes[u],motion[a].from,motion[a].to};
                                const ShapeMotion mb{starts[b].boxes[v],motion[b].from,motion[b].to};
                                auto hit=angular_sweep(ma,mb,report.angular_probes,exhausted,
                                    static_cast<unsigned>(4096-report.angular_probes));
                                if(exhausted)++report.angular_exhausted;
                                if(hit&&(!earliest||hit->fraction<earliest->fraction))earliest=hit;
                            }
                        }
                        if(earliest)events.push_back({a,b,*earliest,true});
                        continue;
                    }
                    if(!motion[a].linear||!motion[b].linear||norm(motion[b].delta-motion[a].delta)<=0.05)continue;
                    std::optional<SweepHit> earliest;
                    for(std::size_t u=0;u<starts[a].boxes.size();++u){
                        query_swept(a,u,b);
                        for(auto v:shape_candidates){
                        const auto& aa=starts[a].boxes[u];const auto& bb=starts[b].boxes[v];
                        // End-overlap uses the normal discrete solver unless
                        // it is the exit side of an earlier swept crossing.
                        ++report.sweep_tests;
                        if(auto hit=sweep(aa,bb,motion[a].delta,motion[b].delta);hit&&(!earliest||hit->fraction<earliest->fraction))earliest=hit;
                        }
                    }
                    if(earliest)events.push_back({a,b,*earliest});
                }
                // Recheck the selected wheel/obstacle pair using actual
                // integrated carrier motion, not the pre-force prediction.
                // Both dynamic participants must be unlinked. Compound
                // targets share a bounded shape scan and angular probe
                // budget; preserve the earliest known valid side event.
                std::size_t wheel_probes=0,wheel_shape_checks=0;
                // The two ID-ordered ranges are still in construction order.
                // IDs cannot occur in both maps; preserve dynamic-only owner lookup.
                const auto dynamic_end=proxies.begin()+static_cast<std::ptrdiff_t>(dynamic_count);
                const auto lookup=[](auto first,auto last,BodyId id){
                    const auto it=std::lower_bound(first,last,id,[](const Proxy& p,BodyId key){return p.id<key;});
                    return it!=last&&it->id==id?it:last;
                };
                for(std::size_t k=0;k<std::min<std::size_t>(wheel_sweeps.size(),256);++k){
                    const auto& wheel=wheel_sweeps[k];
                    if(wheel.owner==wheel.obstacle||linked.contains(wheel.owner)||linked.contains(wheel.obstacle))continue;
                    const auto ai=lookup(proxies.begin(),dynamic_end,wheel.owner);
                    if(ai==dynamic_end)continue;
                    auto bi=lookup(proxies.begin(),dynamic_end,wheel.obstacle);
                    if(bi==dynamic_end)bi=lookup(dynamic_end,proxies.end(),wheel.obstacle);
                    if(bi==proxies.end()||tick_excluded(ai->id,bi->id))continue;
                    const auto a=static_cast<std::size_t>(ai-proxies.begin()),b=static_cast<std::size_t>(bi-proxies.begin());
                    const ShapeMotion carrier{wheel.initial,motion[a].from,motion[a].to};
                    const double angle=carrier.angle();
                    const double other_angle=rotation_distance(motion[b].from.rotation,motion[b].to.rotation);
                    const bool angular=angle>=1e-4||other_angle>=1e-4;
                    if(angular&&(!angular_ccd_enabled_||angle>=3.0||other_angle>=3.0||
                       norm(ai->body->angular_velocity())*dt>=3.0||
                       (bi->body&&norm(bi->body->angular_velocity())*dt>=3.0)))continue;
                    const auto carrier_area=angular?angular_bounds(carrier):unite(bounds(wheel.initial),bounds(carrier.at(1)));
                    std::optional<SweepHit> earliest;
                    for(const auto& obstacle:starts[b].boxes){
                        if(wheel_shape_checks>=4096)break;
                        ++wheel_shape_checks;
                        const ShapeMotion obstacle_motion{obstacle,motion[b].from,motion[b].to};
                        const auto obstacle_area=angular?angular_bounds(obstacle_motion):
                            unite(bounds(obstacle),bounds(obstacle_motion.at(1)));
                        if(!overlaps(carrier_area,obstacle_area))continue;
                        std::optional<SweepHit> hit;
                        if(angular){
                            if(wheel_probes>=512)break;
                            bool exhausted=false;
                            hit=angular_sweep(carrier,obstacle_motion,wheel_probes,exhausted,
                                              static_cast<unsigned>(std::min<std::size_t>(64,512-wheel_probes)));
                        }else hit=sweep(wheel.initial,obstacle,motion[a].delta,motion[b].delta);
                        if(!hit||(earliest&&hit->fraction>=earliest->fraction))continue;
                        const auto up=carrier.at(hit->fraction).axes[2];
                        const auto normal=hit->normal*(-1);
                        if(normal.y>=0.15&&dot(normal,up)>=0.15)continue;
                        earliest=hit;
                    }
                    if(earliest)events.push_back({a,b,*earliest,angular,true});
                }
                std::stable_sort(events.begin(),events.end(),[&](const auto& a,const auto& b){
                    if(a.hit.fraction!=b.hit.fraction)return a.hit.fraction<b.hit.fraction;
                    if(a.wheel!=b.wheel)return !a.wheel;
                    return std::pair{proxies[a.a].id,proxies[a.b].id}<std::pair{proxies[b.a].id,proxies[b.b].id};
                });
                std::set<BodyId> clipped;
                for(const auto& e:events){
                    auto* a=&proxies[e.a];auto* b=&proxies[e.b];
                    if((a->body&&clipped.contains(a->id))||(b->body&&clipped.contains(b->id)))continue;
                    auto hit=e.hit;
                    const auto clip=[&](Proxy& p,Vec3 delta){
                        if(!p.body)return;
                        wake_member(p.id);stack_blocked.insert(p.id);
                        if(e.angular||e.wheel)p.body->clip_motion(hit.fraction);
                        else p.body->translate(delta*(hit.fraction-1));
                        p.body->wake();collider_into(p.shape,*p.body,p.body->pose(),&p.boxes);
                        clipped.insert(p.id);touched.insert(p.id);disturbed.insert(p.id);
                    };
                    clip(*a,motion[e.a].delta);clip(*b,motion[e.b].delta);
                    if(!a->body||(b->body&&b->id<a->id)){std::swap(a,b);hit.normal=hit.normal*(-1);}
                    // Keep the dynamic body on the entry side of a moving
                    // infinite-mass surface through the end of this tick.
                    if(!b->body){
                        const auto remaining=b->velocity*(dt*(1-hit.fraction));
                        const auto shift=hit.normal*std::min(0.0,dot(remaining,hit.normal));
                        a->body->translate(shift);
                        collider_into(a->shape,*a->body,a->body->pose(),&a->boxes);hit.point=hit.point+shift;
                    }
                    // A wheel proxy must not suppress a genuine chassis
                    // overlap in the subsequent discrete pass. It supplies
                    // only a normal, inelastic impulse, without side traction.
                    if(!e.wheel)swept_pairs.emplace_back(std::min(a->id,b->id),std::max(a->id,b->id));
                    contacts_.push_back({a->body,b->body,{hit.normal,hit.point,0},e.wheel?CollisionMaterial{0,0}:material_,0,0,{},b->velocity});
                    contacts_.back().prepare();++report.ccd_contacts;if(e.angular)++report.angular_ccd;
                    const double closing=-dot(contacts_.back().relative_velocity(),hit.normal);
                    if(!e.wheel&&closing>4)candidates.emplace_back(contacts_.size()-1,Impact{a->id,b->id,hit.point,closing,0});
                }
            }
        }
        std::sort(swept_pairs.begin(),swept_pairs.end());
        swept_pairs.erase(std::unique(swept_pairs.begin(),swept_pairs.end()),swept_pairs.end());
        const auto swept_end=Clock::now();report.ccd_ms=ms(integrated,swept_end);
        // Keep only live compound indices. Rebuild periodically to recover
        // spatial quality after large orientation/topology changes.
        for(auto it=shape_indices_.begin();it!=shape_indices_.end();){
            if(!bodies_.contains(it->first))it=shape_indices_.erase(it);else ++it;
        }
        const BoxIndex reference_index;
        for(auto& p:proxies){
            // Exact current bounds were filled alongside the compound,
            // including any CCD correction before the discrete pass.
            p.index=&reference_index;
            if(shape_index_enabled_&&p.body&&p.boxes.size()>8){
                auto& cached=shape_indices_[p.id];
                if(cached.age<120&&cached.index.refit(p.boxes)){
                    ++cached.age;++report.index_refits;
                }else{cached.index.reset(p.boxes);cached.age=0;++report.index_rebuilds;}
                p.index=&cached.index;
            }else if(p.body)shape_indices_.erase(p.id);
        }
        // One bounded contact buffer reused across ticks and pairs.
        // Solver constraints own their geometry before scratch is reused.
        auto& best=scratch_.best;best.clear();best.reserve(8);
        // Sort indices, not geometry owners or reference-bearing proxies.
        // Match the exact prior sweep order after CCD corrections.
        auto& discrete_order=scratch_.order;discrete_order.clear();
        discrete_order.reserve(proxies.size());
        for(std::size_t k=0;k<proxies.size();++k)discrete_order.push_back(k);
        std::sort(discrete_order.begin(),discrete_order.end(),[&](auto i,auto j){
            const auto& a=proxies[i];const auto& b=proxies[j];
            return a.shape.bounds.low.x==b.shape.bounds.low.x?a.id<b.id:a.shape.bounds.low.x<b.shape.bounds.low.x;
        });
        for(std::size_t i=0;i<discrete_order.size();++i)for(std::size_t j=i+1;j<discrete_order.size();++j){
            auto& x=proxies[discrete_order[i]];auto& y=proxies[discrete_order[j]];
            if(y.shape.bounds.low.x>x.shape.bounds.high.x)break;
            if((!x.body&&!y.body)||!overlaps(x.shape.bounds,y.shape.bounds)||tick_excluded(x.id,y.id)||std::binary_search(swept_pairs.begin(),swept_pairs.end(),std::pair{std::min(x.id,y.id),std::max(x.id,y.id)}))continue;
            const auto inactive=[](const Proxy& p){return p.body?p.body->sleeping():norm(p.velocity)<1e-12;};
            if(inactive(x)&&inactive(y))continue;
            ++report.broad_pairs;
            // Put dynamic A first; stable ID order for two dynamic bodies.
            auto* a=&x;auto* b=&y;
            if(!a->body||(b->body&&b->id<a->id))std::swap(a,b);
            best.clear();
            const auto collect_contact=[&](BoxContact point){
                for(auto& h:best)if(norm(h.point-point.point)<0.02&&dot(h.normal,point.normal)>0.99){
                    if(point.depth>h.depth)h=point;
                    return;
                }
                if(best.size()<8)best.push_back(point);
                else{
                    auto shallow=std::min_element(best.begin(),best.end(),[](auto u,auto v){return u.depth<v.depth;});
                    if(point.depth>shallow->depth)*shallow=point;
                }
            };
            for(std::size_t u=0;u<a->shape.boxes.size();++u){
                b->index->query(a->boxes[u],b->boxes,shape_candidates,report.shape_aabb_checks);
                for(auto v:shape_candidates){
                ++report.box_tests;
                auto hit=intersect_narrow(a->shape.boxes[u],b->shape.boxes[v]);if(!hit)continue;
                // Low-speed single-shape support contacts use clipped faces.
                // Keep the existing impact/compound path and its tuning.
                bool support=false;
                if(material_.restitution==0&&a->shape.boxes.size()==1&&b->shape.boxes.size()==1&&std::abs(hit->normal.y)>0.7){
                    const auto va=a->body->point_velocity(hit->point);
                    const auto vb=b->body?b->body->point_velocity(hit->point):b->velocity;
                    support=std::abs(dot(vb-va,hit->normal))<1;
                }
                if(support){
                    for(auto point:face_manifold_into(scratch_.manifold,a->shape.boxes[u],b->shape.boxes[v],*hit))collect_contact(point);
                }else collect_contact(*hit);
            }
            }
            const auto start=contacts_.size();
            for(auto hit:best){
                contacts_.push_back({a->body,b->body,hit,material_,0,0,{},b->velocity});
                contacts_.back().prepare();report.max_depth=std::max(report.max_depth,hit.depth);
                const double closing=-dot(contacts_.back().relative_velocity(),hit.normal);
                if(closing>4)candidates.emplace_back(contacts_.size()-1,Impact{a->id,b->id,hit.point,closing,0});
            }
            // One positional correction per pair, not one full correction per
            // overlapping cell. Velocity impulses retain all selected contacts.
            if(!best.empty()){
                const bool stationary_support=!b->body&&!kinematic_velocity_.contains(b->id)&&
                    std::all_of(best.begin(),best.end(),[&](const auto& h){
                        return h.normal.y< -0.99&&norm(a->body->point_velocity(h.point))<0.25;
                    });
                wake_member(a->id);if(b->body)wake_member(b->id);
                if(!stationary_support)disturbed.insert(a->id);
                if(b->body){
                    disturbed.insert(b->id);
                    if(can_sleep)stack_pairs.emplace_back(std::min(a->id,b->id),std::max(a->id,b->id));
                    const bool calm=material_.restitution==0&&std::all_of(best.begin(),best.end(),[&](const auto& h){
                        return std::abs(h.normal.y)>0.98&&norm(b->body->point_velocity(h.point)-a->body->point_velocity(h.point))<0.25;
                    });
                    if(!calm){stack_blocked.insert(a->id);stack_blocked.insert(b->id);}
                    if(material_.restitution==0&&a->shape.boxes.size()==1&&b->shape.boxes.size()==1&&
                       std::abs(best.front().normal.y)>0.9&&std::abs(dot(b->body->point_velocity(best.front().point)-a->body->point_velocity(best.front().point),best.front().normal))<1)
                        {stack_contact=true;stack_ground.insert(a->id);stack_ground.insert(b->id);}
                }
                if(!b->body&&!stationary_support)stack_blocked.insert(a->id);
                a->body->wake();touched.insert(a->id);if(b->body){b->body->wake();touched.insert(b->id);}
                auto deepest=std::max_element(contacts_.begin()+static_cast<std::ptrdiff_t>(start),contacts_.end(),[](const auto& u,const auto& v){return u.geometry.depth<v.geometry.depth;});
                deepest->correct(0.75);
            }
        }
        const auto contacts_end=Clock::now();report.contacts_ms=ms(swept_end,contacts_end);
        for(auto& pin:pins_)pin.accumulated={};
        for(auto& rope:ropes_)rope.tension_impulse=0;
        for(auto& s:springs_){s.impulse=0;s.force=0;}
        for(auto& j:actuators_){j.linear_impulse={};j.angular_impulse={};j.motor_impulse=0;j.limit_impulse=0;j.motor_work=0;j.brake_work=0;}
        report.solver_passes=stack_contact&&linked.empty()?24:12;
        // Ground contacts must participate in the same iterative solve as
        // vertical stack contacts; otherwise the upper load pushes a base
        // downward after its ground velocity has already been resolved.
        if(!ground||!linked.empty())stack_ground.clear();
        auto& grounded_stack=scratch_.grounded_stack;grounded_stack.clear();
        for(auto id:stack_ground)if(report.ground_reports.at(id).contacts>0)grounded_stack.push_back(id);
        // Resolve body addresses once, after collision correction.
        // No body or joint container is mutated structurally during solve.
        // Keep original constraint order and check broken flags each pass;
        // never retain these pointers across ticks or topology changes.
        struct JointBodies {std::size_t index;Body* first;Body* second;};
        // One allocation for all live joint bindings; ranges preserve the
        // original type and index order. Pointers remain strictly tick-local.
        std::vector<JointBodies> rows;
        const auto live=[](const auto& links){
            return static_cast<std::size_t>(std::count_if(links.begin(),links.end(),[](const auto& link){return !link.broken;}));
        };
        rows.reserve(live(pins_)+live(ropes_)+live(springs_)+live(actuators_));
        const auto bind_joints=[&](const auto& links){
            const auto first=rows.size();
            for(std::size_t i=0;i<links.size();++i){
                const auto& link=links[i];
                if(!link.broken)rows.push_back({i,&bodies_.at(link.a),link.b?&bodies_.at(link.b):nullptr});
            }
            return std::pair{first,rows.size()-first};
        };
        const auto pin_range=bind_joints(pins_),rope_range=bind_joints(ropes_),
            spring_range=bind_joints(springs_),actuator_range=bind_joints(actuators_);
        const std::span<const JointBodies> bindings(rows);
        const auto pin_rows=bindings.subspan(pin_range.first,pin_range.second);
        const auto rope_rows=bindings.subspan(rope_range.first,rope_range.second);
        const auto spring_rows=bindings.subspan(spring_range.first,spring_range.second);
        const auto actuator_rows=bindings.subspan(actuator_range.first,actuator_range.second);
        std::vector<Body*> ground_rows;
        ground_rows.reserve(grounded_stack.size());
        for(auto id:grounded_stack)ground_rows.push_back(&bodies_.at(id));
        for(std::size_t pass=0;pass<report.solver_passes;++pass){
            for(auto& contact:contacts_)contact.solve();
            for(const auto& row:pin_rows)solve_pin(pins_[row.index],*row.first,row.second,dt);
            for(const auto& row:rope_rows)solve_rope(ropes_[row.index],*row.first,row.second,dt);
            for(const auto& row:spring_rows)solve_spring(springs_[row.index],*row.first,row.second,dt);
            for(const auto& row:actuator_rows)if(!actuators_[row.index].broken)
                solve_actuator(*row.first,*row.second,actuators_[row.index],dt);
            for(auto* ground_body:ground_rows)ground_body->solve_ground_pass();
        }
        for(std::size_t i=0;i<grounded_stack.size();++i){
            const auto id=grounded_stack[i];
            auto& g=report.ground_reports.at(id);ground_rows[i]->refresh_ground_report(g);
            if(g.impact_speed>4)impact({id,0,g.impact_point,g.impact_speed,g.impact_impulse});
        }
        report.solve_ms=ms(contacts_end,Clock::now());
        for(auto& [index,event]:candidates){event.impulse=contacts_[index].accumulated;impact(event);}
        report.impacts.reserve(strongest.size());
        for(const auto& [key,event]:strongest){(void)key;report.impacts.push_back(event);}
        std::sort(report.impacts.begin(),report.impacts.end(),[](const auto& a,const auto& b){return a.severity()>b.severity();});
        if(report.impacts.size()>64)report.impacts.resize(64);
        report.contacts=contacts_.size();
        for(const auto& contact:contacts_)report.normal_impulse+=contact.accumulated;
        std::vector<Stack> next_sleeping;
        std::map<Stack,double> next_quiet;
        std::set<BodyId> handled;
        for(const auto& group:sleeping_stacks_)if(std::all_of(group.begin(),group.end(),[&](const auto& e){
            return grouped.contains(e.first)&&body(e.first)->sleeping();
        })){
            next_sleeping.push_back(group);
            for(const auto& [id,parent]:group){(void)parent;handled.insert(id);}
        }
        // Build connected components from the actual dynamic contact pairs
        // of this tick. Side contacts, external loads, moving supports and
        // live constraints prevent qualification; do not guess an island
        // merely from AABB overlap.
        if(can_sleep&&!stack_pairs.empty()){
            std::sort(stack_pairs.begin(),stack_pairs.end());
            stack_pairs.erase(std::unique(stack_pairs.begin(),stack_pairs.end()),stack_pairs.end());
            std::map<BodyId,std::set<BodyId>> graph;
            for(const auto& [a,b]:stack_pairs){graph[a].insert(b);graph[b].insert(a);}
            std::set<BodyId> visited;
            auto& component=scratch_.stack_component;
            for(const auto& [first,neighbors]:graph){
                (void)neighbors;if(!visited.insert(first).second)continue;
                component.clear();component.push_back(first);
                for(std::size_t k=0;k<component.size();++k)for(auto id:graph.at(component[k]))
                    if(visited.insert(id).second)component.push_back(id);
                Stack group;bool safe=true;
                for(auto id:component){
                    if(stack_blocked.contains(id)||handled.contains(id)||linked.contains(id)){safe=false;break;}
                    BodyId parent=0;
                    for(auto other:graph.at(id)){
                        if(stack_support(id,other)){if(parent){safe=false;break;}parent=other;}
                        else if(!stack_support(other,id)){safe=false;break;}
                    }
                    if(!safe)break;
                    group.emplace(id,parent);
                }
                if(!safe||!valid_stack(group,*ground,linked))continue;
                const auto it=stack_quiet_.find(group);
                const double quiet=(it==stack_quiet_.end()?0.0:it->second)+dt;
                next_quiet.emplace(group,quiet);
                for(const auto& [id,parent]:group){
                    (void)parent;auto& b=bodies_.at(id);handled.insert(id);
                    if(quiet>=0.75)b.rest_update(dt,true,quiet);
                    else b.wake();
                }
                if(quiet>=0.75)next_sleeping.push_back(std::move(group));
            }
        }
        sleeping_stacks_=std::move(next_sleeping);stack_quiet_=std::move(next_quiet);
        report.sleeping_groups=sleeping_stacks_.size();
        for(const auto& group:sleeping_stacks_)report.group_sleeping+=group.size();
        std::size_t quiet_index=0;
        for(auto& [id,b]:bodies_){
            const auto prior_quiet=quiet_before[quiet_index++];
            if(handled.contains(id)){if(b.sleeping())++report.sleeping;continue;}
            const bool ground_rest=can_sleep&&!touched.contains(id)&&b.flat_support(*ground);
            const bool platform_rest=can_sleep&&!disturbed.contains(id)&&static_support(b);
            b.rest_update(dt,!linked.contains(id)&&(ground_rest||platform_rest),prior_quiet);
            if(b.sleeping()){++report.sleeping;if(platform_rest&&!ground_rest)++report.static_sleeping;}
        }
        for(const auto& pin:pins_)if(pin.broken)++report.broken_pins;
        for(const auto& j:actuators_)if(j.broken)++report.broken_actuators;
        for(const auto& rope:ropes_)if(rope.broken)++report.broken_ropes;
        for(const auto& s:springs_)if(s.broken)++report.broken_springs;
        report.total_ms=ms(started,Clock::now());
        return report;
    }
} // namespace cv::physics
