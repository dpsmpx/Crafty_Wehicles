#pragma once
// Included by render_scene_test.cpp; uses its shared assertion helpers.
static void render_effects_tests(){
    {
        std::vector<r::PlantInstance> plants{{PlantKind::tree,{}},{PlantKind::solid_tree,{}},{PlantKind::bush,{}},{PlantKind::grass,{}}};
        const auto counts=r::plant_batch_counts(plants);
        check(counts.full_triangles==82&&counts.reduced_triangles==48&&counts.full_records==4&&counts.reduced_records==3,"plant chunk aggregate parity");
        check(r::plant_batch_counts({}).full_records==0,"empty plant aggregate");
    }
    {
        const auto center=[](const r::PackedInstance& p){return Vec3{p.model[12],p.model[13],p.model[14]};};
        const auto length=[](const r::PackedInstance& p){return norm(Vec3{p.model[8],p.model[9],p.model[10]});};
        PulseTrace trace{{0,2,0},{0,2,4},1000,true,25,0.12};
        r::Batches hit;r::PulseEffectBudget budget;
        r::append_pulse_trace(hit,trace,budget);
        check(hit.boxes.size()==4&&budget.remaining==93,"impact trace and bounded burst");
        for(std::size_t k=1;k<hit.boxes.size();++k)check(norm(center(hit.boxes[k])-trace.end)<1e-6,"burst centered on resolved contact");
        auto fresh=length(hit.boxes[1]);
        trace.life=0.03;r::Batches aging;r::append_pulse_trace(aging,trace,budget);
        check(aging.boxes.size()==4&&length(aging.boxes[1])>fresh,"burst expands over lifetime");
        trace.blocked=false;r::Batches miss;r::append_pulse_trace(miss,trace,budget);
        check(miss.boxes.size()==1&&budget.remaining==90,"miss has no contact burst");
        trace.blocked=true;trace.start=trace.end;r::Batches immediate;r::append_pulse_trace(immediate,trace,budget);
        check(immediate.boxes.size()==3,"zero-length contact still visible");
        trace.life=0;r::append_pulse_trace(immediate,trace,budget);
        check(immediate.boxes.size()==3,"expired trace absent");
        PulseOrb orb{{0,2,0},{0,2,1},{0,0,1},10,25};
        for(double alpha:{-1.0,0.0,0.5,1.0,2.0}){
            r::Batches frame;r::append_pulse_orb(frame,orb,alpha,budget);
            check(frame.boxes.size()==3&&norm(center(frame.boxes.front())-Vec3{0,2,std::clamp(alpha,0.0,1.0)})<1e-6,"interpolated orb core and tail");
            for(const auto& instance:frame.boxes)check(r::valid_instance_attributes(instance),"finite effect instances");
        }
        r::Batches stress;r::PulseEffectBudget limit;trace.start={0,2,0};trace.life=0.12;
        for(int i=0;i<128;++i)r::append_pulse_trace(stress,trace,limit);
        for(int i=0;i<64;++i)r::append_pulse_orb(stress,orb,0.5,limit);
        check(stress.boxes.size()==128+64+r::PulseEffectBudget::maximum&&limit.remaining==0,"global extra instance cap preserves base markers");
        r::Batches invalid;r::PulseEffectBudget guard;orb.remaining=0;r::append_pulse_orb(invalid,orb,0.5,guard);
        trace.life=std::numeric_limits<double>::quiet_NaN();r::append_pulse_trace(invalid,trace,guard);
        check(invalid.boxes.empty()&&guard.remaining==r::PulseEffectBudget::maximum,"invalid effects do not consume budget");
    }
}
