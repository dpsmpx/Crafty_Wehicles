#include "workbench.h"
#include "replay_archive.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace cv::maps;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
#include "contract_expedition_regions_tests.h"
#include "contract_expedition_routes_tests.h"
#include "contract_terrain_objects_tests.h"
#include "contract_vegetation_water_tests.h"
#include "contract_history_identity_tests.h"

int main(){
    auto d=cv::engineering::preset("rover");check(bool(d),"draft");
    Definition m;m.goals={{0,{0,1,0},10,10,100,0}};m.time_limit=30;
    m.rules={64,4000,0.8,5,15};
    check(valid(m)&&admission(m,*d).empty(),"contract admission");
    auto bytes=encode(m);Definition restored;
    check(bytes&&bytes->find("\"version\":5")!=std::string::npos&&decode(*bytes,restored)&&encode(restored)==bytes,"v5 roundtrip");
    auto invalid=m;invalid.rules.gold_seconds=20;check(!valid(invalid),"medal order");
    invalid=m;invalid.rules.min_block_integrity=1.1;check(!valid(invalid),"integrity bounds");
    invalid=m;invalid.goals.clear();check(!valid(invalid),"no empty contract");
    invalid=m;invalid.rules.max_components=1;check(!admission(invalid,*d).empty()&&!instantiate(invalid,*d),"component limit");
    invalid=m;invalid.rules.max_mass=1;check(!admission(invalid,*d).empty()&&!instantiate(invalid,*d),"mass limit");
    auto v=instantiate(m,*d);check(bool(v)&&v->block_integrity()==1,"initial integrity");
    Mission mission(m);check(!mission.career_record(),"running mission not recordable");
    const auto status=mission.goal_status(*v);check(status&&status->inside&&status->condition&&status->speed==0,"mission goal diagnostics");
    for(double dt:{0.0,-0.01,0.04,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()})
        check(mission.tick(*v,dt)==Result::running&&mission.completed()==0&&mission.elapsed()==0,"invalid objective step is inert");
    auto deadline=m;deadline.time_limit=1.0/120;
    Mission exact_deadline(deadline);
    check(exact_deadline.tick(*v,1.0/120)==Result::timeout&&exact_deadline.completed()==0,"deadline beats simultaneous checkpoint");
    check(mission.tick(*v,1.0/120)==Result::success&&mission.medal()==Medal::gold,"gold medal");
    check(mission.career_record()==std::optional<std::string>("ENGINEERING\tSUCCESS\t1\t3\t1\t1\t0"),"terminal engineering career record");
    auto freight_map=m;freight_map.goals.front().body=123;Mission freight(freight_map);
    check(freight.freight()&&!freight.career_record(),"freight classified separately");
    auto part=d->blocks.parts.front().id;check(v->hit_part(part,10)&&v->block_integrity()<1,"damage affects integrity");
    m.rules.min_block_integrity=1;Mission failed(m);check(failed.tick(*v,1.0/120)==Result::failed,"integrity failure");
    check(failed.career_record()==std::optional<std::string>("ENGINEERING\tFAILED\t1\t0\t0\t1\t0"),"failed career record");
    auto regular=Definition{};auto old=encode(regular);check(old&&old->find("\"version\":1")!=std::string::npos,"legacy schema unchanged");
    Editor editor;check(editor.replace(restored),"map edit");
    auto before=editor.save();check(!editor.rules({1,1,2,0,0},30)&&editor.save()==before,"invalid edit rollback");
    check(editor.rules({64,5000,0.6,10,20},40)&&editor.undo()&&editor.save()==before,"rules undo");
    check(editor.erase({Element::goal,1})&&editor.design().goals.empty()&&!editor.design().rules.enabled(),"last objective removes rules");
    auto wb=cv::editor::Workbench::create();
    check(wb&&wb->command("edit")=="OK EDIT"&&wb->command("map_import",*bytes)=="Map imported","import contract");
    // Imported contracts can be configured from the vehicle editor without
    // entering Map Studio. Its checked UI transaction is deliberately separate.
    auto rules=wb->command("map_rules_get");
    check(rules.starts_with("MAP RULES\n")&&std::count(rules.begin(),rules.end(),'\t')==5,"legacy six-field contract snapshot");
    const auto imported=wb->command("map_export");
    check(wb->command("map_rules_ui")=="Open map editor first"&&
          wb->command("map_rules_checked","[\""+std::to_string(wb->terrain_revision())+"\",30,1,4000,0.8,5,15]")=="Open map editor first"&&
          wb->command("map_export")==imported,"checked map form not available from garage");
    check(wb->command("map_rules_set","[30,1,4000,0.8,5,15]")=="Contract rules saved","rules command");
    check(wb->command("play")=="Contract component limit exceeded"&&wb->editing(),"specific admission failure");
    auto challenge=cv::engineering::career_challenge("engineering");
    auto freight_challenge=cv::engineering::career_challenge("freight");
    auto training_challenge=cv::engineering::career_challenge("training");
    check(challenge&&challenge->rules.min_block_integrity==0.85&&challenge->time_limit==120&&challenge->goals.size()==3,"engineering challenge");
    check(freight_challenge&&freight_challenge->rules.min_block_integrity==0.8&&freight_challenge->goals.front().body!=0,"freight challenge");
    check(training_challenge&&training_challenge->targets.size()==5&&training_challenge->targets.front().health==75,"training challenge");
    for(auto key:{"engineering_precision","freight_precision","training_precision"}){
        auto map=cv::engineering::career_challenge(key);
        check(map&&valid(*map),"precision career challenge valid");
        auto data=encode(*map);Definition roundtrip;
        check(data&&decode(*data,roundtrip)&&encode(roundtrip)==data,"precision challenge roundtrip");
        auto vehicle=cv::engineering::preset(std::string_view(key)=="freight_precision"?"tow":std::string_view(key)=="training_precision"?"pulse_rover":"rover");
        check(vehicle&&instantiate(*map,*vehicle),"precision challenge admission");
        check(cv::engineering::career_map_id(*map).starts_with(std::string("challenge_")+key+"_"),"precision challenge distinct career ID");
        check(wb->command("map_career_challenge",key)=="Career challenge selected; choose PLAY to start","precision challenge selection");
    }
    check(!cv::engineering::career_challenge("invalid"),"unknown challenge");
    check(wb->command("map_career_challenge","engineering")=="Career challenge selected; choose PLAY to start","challenge selection");
    check(wb->command("map_career_challenge","bad")=="Invalid career challenge","invalid challenge selection");
    for(auto key:{"drive","cargo","target","reverse","steering"}){
        auto lesson=cv::engineering::lesson(key);check(lesson&&valid(lesson->map),"valid lesson map");
        auto vehicle=cv::engineering::preset(lesson->preset_key);check(vehicle&&instantiate(lesson->map,*vehicle),"lesson vehicle admission");
    }
    auto reverse_lesson=cv::engineering::lesson("reverse"),steering_lesson=cv::engineering::lesson("steering");
    check(reverse_lesson&&reverse_lesson->map.goals.size()==3&&reverse_lesson->map.goals[0].center.z<0&&
          reverse_lesson->map.goals[1].center.z<reverse_lesson->map.goals[0].center.z&&
          reverse_lesson->map.goals[1].dwell==1&&reverse_lesson->map.goals.back().center.z==0,"reverse route and parking dwell");
    check(steering_lesson&&steering_lesson->map.objects.size()==2&&steering_lesson->map.goals.size()==3&&
          steering_lesson->map.goals[0].center.x<0&&steering_lesson->map.goals[1].center.x>0&&
          steering_lesson->map.goals.back().max_speed==0.5,"steering route and stop");
    check(!cv::engineering::lesson("invalid"),"unknown lesson");
    const auto draft_before=wb->command("blueprint_export"),map_before=wb->command("map_export");
    check(wb->command("lesson_start","invalid")=="Unknown lesson"&&wb->editing(),"invalid lesson atomic");
    check(wb->command("lesson_start","drive")=="OK PLAY"&&!wb->editing()&&wb->lesson_hint().find("1/2")!=std::string::npos,"drive lesson starts");
    check(wb->command("lesson_record")=="Finish the active lesson first","unfinished lesson not recorded");
    check(wb->command("mission_record")=="Open Game actions > View lesson result","unfinished lesson excluded from career");
    check(wb->command("training_record")=="Open Game actions > View lesson result","unfinished lesson excluded from training credit");
    // Real vehicle control and brake, not a fixture teleport or synthetic objective.
    for(unsigned i=0;i<3600&&!wb->lesson_complete();++i){
        const auto z=wb->vehicle().body().pose().center.z;
        const auto velocity=wb->vehicle().body().velocity().z;
        const double throttle=z<8.5?std::clamp((8.5-z)*0.45-velocity*0.25,0.0,0.65):0.0;
        check(bool(wb->advance(std::chrono::nanoseconds(8333334),{throttle,0,z>=8.5})), "lesson driver tick");
    }
    check(wb->lesson_complete()&&wb->command("lesson_record")=="LESSON COMPLETE\ndrive","driver-operated lesson completed");
    check(wb->command("mission_record")=="Open Game actions > View lesson result","completed lesson excluded from mission career");
    check(wb->command("training_record")=="Open Game actions > View lesson result","completed lesson excluded from training career");
    check(wb->command("edit")=="OK EDIT"&&wb->lesson_hint().empty()&&wb->command("blueprint_export")==draft_before&&wb->command("map_export")==map_before,"lesson preserves workspace");
    for(auto key:{"reverse","steering"}){
        check(wb->command("lesson_start",key)=="OK PLAY"&&!wb->editing()&&wb->lesson_hint().find("1/3")!=std::string::npos,"new lesson starts with contextual hint");
        check(wb->command("lesson_record")=="Finish the active lesson first"&&
              wb->command("mission_record")=="Open Game actions > View lesson result","new lesson isolated from career awards");
        check(bool(wb->advance(std::chrono::nanoseconds(8333334),{0,0,true})),"new lesson physics");
        check(wb->command("edit")=="OK EDIT"&&wb->command("blueprint_export")==draft_before&&wb->command("map_export")==map_before,"new lesson preserves workspace");
    }
    for(auto key:{"mixed_surface","parking","ridge_crossing","switchback_yard","two_cargo"}){
        auto map=cv::engineering::contract(key);check(map&&valid(*map),"official contract valid");
        auto json=encode(*map);Definition roundtrip;
        check(json&&decode(*json,roundtrip)&&encode(roundtrip)==json,"official contract canonical map exchange");
        auto vehicle=cv::engineering::preset(std::string_view(key)=="two_cargo"?"tow":"rover");
        check(vehicle&&instantiate(*map,*vehicle),"official contract vehicle admission");
        check(wb->command("map_contract",key)=="Official contract selected; choose PLAY","contract selection");
    }
    contract_river_valley(wb);
    contract_alpine(wb);
    contract_desert(wb);
    contract_quarry(wb);
    contract_crossings(wb);
    contract_forest_routes(wb);
    contract_large_expeditions(wb);
    contract_refinement();
    contract_boulder_yard();
    contract_rock_pass(wb);
    contract_woodland(wb);
    contract_forest_budget(wb);
    contract_water(wb);
    auto mixed=cv::engineering::contract("mixed_surface");
    check(mixed&&mixed->goals.size()==5&&std::count(mixed->terrain.materials.begin(),mixed->terrain.materials.end(),Surface::mud)>0&&std::count(mixed->terrain.materials.begin(),mixed->terrain.materials.end(),Surface::ice)>0,"mixed surface objectives");
    auto parking=cv::engineering::contract("parking");
    check(parking&&parking->goals.back().max_speed==0.5&&parking->goals.back().dwell==2,"precision parking dwell");
    auto ridge=cv::engineering::contract("ridge_crossing");
    check(ridge&&ridge->goals.size()==4&&ridge->goals.back().dwell==2&&
          *std::max_element(ridge->terrain.heights.begin(),ridge->terrain.heights.end())==2.4&&
          cv::engineering::career_map_id(*ridge).starts_with("ridge_crossing_"),"ridge geometry and record");
    auto switchback=cv::engineering::contract("switchback_yard");
    check(switchback&&switchback->objects.size()==3&&switchback->goals.size()==8&&
          switchback->goals.front().center.x==8&&switchback->goals[1].center.x==-8&&
          switchback->goals.back().center.z==0&&switchback->goals.back().dwell==2&&
          cv::engineering::career_map_id(*switchback).starts_with("switchback_yard_"),"switchback return and record");
    auto modified=*switchback;modified.goals.back().dwell=3;
    check(cv::engineering::career_map_id(modified).starts_with("custom_"),"modified challenge gets custom identity");
    auto multi=cv::engineering::contract("two_cargo");
    check(multi&&multi->goals.size()==6&&multi->goals[2].body!=multi->goals[5].body&&multi->goals[2].condition==CargoCondition::released&&multi->goals[5].condition==CargoCondition::released,"two independent cargo deliveries");
    contract_career_identity();
    contract_shared_history();
    const auto selected_map=wb->command("map_export");
    check(wb->command("map_contract","invalid")=="Invalid official contract"&&wb->command("map_export")==selected_map,"invalid contract preserves map");
    std::cout<<"contract schema, admission, integrity, medals and editor checks passed\n";
}
