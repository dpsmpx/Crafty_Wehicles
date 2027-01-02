#pragma once
// Run the same frame and command paths used by native_frame.inc.
static void gunner_scope_tests(){
    using W=cv::editor::Workbench;
    using namespace std::chrono;
    auto bench=W::create();
    check(bench&&bench->command("edit")=="OK EDIT"&&bench->command("match_tanks","duel")=="OK PLAY","scope fixture");
    const auto chase=bench->camera();
    const auto zoom=[&](){return std::tan(chase.fov/2)/std::tan(bench->view_camera().fov/2);};
    cv::render::Batches map;
    bench->match()->append_minimap(map,16.0/9);
    check(!map.boxes.empty()&&bench->command("match_minimap")=="Minimap OFF","battle map available");
    map.boxes.clear();
    bench->match()->append_minimap(map,16.0/9);
    check(map.boxes.empty()&&bench->command("match_minimap")=="Minimap ON","battle map toggle");
    check(bench->command("weapon_lock")=="Target locked"&&bench->command("weapon_scope")=="Scope ON"&&
          (bench->game_ui_flags()&W::hud_scope),"enter scope while tracking");
    auto first=bench->advance(nanoseconds(0),{},true);
    check(first&&first->replay_scene&&first->ticks==0&&std::abs(zoom()-3)<1e-8,"3x optics at rest");
    const auto part=bench->vehicle().weapon_states().front().part;
    const auto sights=bench->vehicle().turret_sights(1,bench->ground());
    check(sights.size()==1&&norm(bench->view_camera().eye()-sights[0].ray.start)<1e-8,"camera at firing port");
    check(std::any_of(first->replay_scene->instances.begin(),first->replay_scene->instances.end(),
          [&](const auto& i){return i.key.player==1&&i.key.id==part&&i.visual_id=="turret";}),"replay still contains turret");
    bench->match()->append_minimap(map,16.0/9);
    check(map.boxes.empty(),"uncluttered scope");
    bench->camera_input(1,0.18,0.1);
    check(bench->advance(nanoseconds(8333334),{0,0,true})&&std::abs(zoom()-5)<1e-8,"5x zoom cap");
    const auto elevation=bench->vehicle().turret_elevation(part);
    check(elevation<0&&std::abs(elevation+35*TurretAim::degree/120)<1e-8,"one step of depression");
    bench->camera_input(0,0,10);
    for(int i=0;i<6;++i)check(bool(bench->advance(milliseconds(50),{0,0.5,false})),"track while turning");
    check(std::abs(zoom()-2)<1e-8&&bench->match()->locked_target()==2&&
          !bench->match()->stats().activations,"2x floor, manual trigger");
    check(bench->command("weapon_selected")=="Pulse requested"&&bench->advance(milliseconds(10),{})&&
          bench->match()->stats().contacts==1,"scoped shot hits hull");
    check(bench->command("weapon_unscope")=="Scope OFF"&&!(bench->game_ui_flags()&W::hud_scope)&&
          bench->view_camera().pitch==chase.pitch&&bench->view_camera().distance==chase.distance&&
          bench->view_camera().fov==chase.fov,"restore chase settings");
    check(bench->advance(milliseconds(50),{})&&bench->vehicle().turret_elevation(part)<0,"no instant reset");
    check(bench->advance(milliseconds(80),{})&&std::abs(bench->vehicle().turret_elevation(part))<1e-9,"return to neutral");
    check(bench->command("weapon_scope")=="Scope ON"&&bench->command("match_tanks_retry")=="OK PLAY"&&
          !(bench->game_ui_flags()&(W::hud_scope|W::hud_target_lock)),"retry resets optics");
}
