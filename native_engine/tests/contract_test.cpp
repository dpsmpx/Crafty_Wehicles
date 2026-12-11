#include "workbench.h"
#include "replay_archive.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace cv::maps;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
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
    for(const std::string_view key:{"river_valley","river_valley_freight"}){
        const bool freight=key=="river_valley_freight";
        auto valley=cv::engineering::contract(key);
        check(valley&&valid(*valley)&&valley->terrain.nx==65&&valley->terrain.nz==65&&valley->terrain.spacing==4,"river valley geometry");
        auto river_ground=ground(*valley);check(bool(river_ground),"river valley ground");
        const auto ford=river_ground->water_at({0,0,0}),channel=river_ground->water_at({64,0,0});
        check(ford&&std::abs(ford->depth-0.25)<1e-8&&channel&&std::abs(channel->depth-3)<1e-8,"ford and deep channel");
        check(!river_ground->water_at(valley->spawn)&&river_ground->sample({0,0,-36}).normal.y>0.98,"dry staging and approach");
        check(river_ground->sample({0,0,0}).surface==Surface::gravel&&river_ground->sample({64,0,0}).surface==Surface::sand&&
            river_ground->sample({64,0,20}).surface==Surface::mud,"distinct physical surfaces");
        check(valley->plants.size()>40&&valley->plants.size()<=cv::physics::max_plants,"bounded valley vegetation");
        for(const auto& plant:valley->plants){
            const auto pos=cv::physics::plant_position(*river_ground,plant);
            check(std::abs(pos.x)>=20&&std::abs(pos.z)>=24&&cv::physics::plant_visible_on_ground(*river_ground,pos),"vegetation off freight route and water");
        }
        auto json=encode(*valley);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::contract(key))==json,"deterministic valley map exchange");
        auto rover=cv::engineering::preset(freight?"tow":"offroad");
        check(rover&&instantiate(*valley,*rover),"river valley admission");
        auto session=cv::play::Session::from_map(*valley,*rover);
        check(session&&session->sandbox_enabled()==!freight&&session->advance(std::chrono::nanoseconds(8333334),{}),"river valley first tick and mode");
        if(freight){
            check(valley->goals.size()==5&&valley->goals.front().condition==CargoCondition::attached&&
                valley->goals.back().condition==CargoCondition::released,"valley freight sequence");
            check(valley->spawn.x==valley->goals.front().center.x&&valley->spawn.z==valley->goals.front().center.z+5,"valley loading bay");
            check(session->winch_command("winch_attach")=="Cargo attached"&&session->vehicle().cargo_attached(valley->goals.front().body),"valley reachable pickup at spawn");
        }
        else check(valley->goals.empty()&&valley->time_limit==0,"valley free exploration");
        check(cv::engineering::career_map_id(*valley).starts_with(std::string(key)+"_")&&
            wb->command("map_contract",key)=="Official contract selected; choose PLAY","river valley menu and identity");
        auto bytes=cv::replay::encode_ground(*river_ground);check(bool(bytes),"valley replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->water==valley->water&&decoded->vegetation&&decoded->vegetation->plants()==valley->plants,"valley replay water and vegetation parity");
    }
    for(const std::string_view key:{"alpine_pass","alpine_ascent"}){
        const bool ascent=key=="alpine_ascent";
        auto alpine=cv::engineering::contract(key);
        check(alpine&&valid(*alpine)&&alpine->terrain.nx==65&&alpine->terrain.nz==65&&alpine->terrain.spacing==4,"alpine geometry");
        auto alpine_ground=ground(*alpine);check(bool(alpine_ground),"alpine ground");
        const auto extremes=std::minmax_element(alpine->terrain.heights.begin(),alpine->terrain.heights.end());
        check(*extremes.second-*extremes.first>30&&alpine_ground->sample({0,0,104}).height-alpine_ground->sample(alpine->spawn).height>=15.9,"alpine relief and ascent");
        check(alpine_ground->sample({100,0,80}).surface==Surface::ice&&alpine_ground->sample({0,0,-104}).surface==Surface::gravel,"alpine traction contrast");
        check(alpine->objects.size()==8&&alpine->water.empty()&&!alpine->plants.empty(),"alpine environment budget");
        Vec3 prior{0,0,-104};
        for(int z=-100;z<=104;z+=4){
            const Vec3 point{cv::engineering::alpine_lane_x(double(z)),0,double(z)};
            check(alpine_ground->sample(point).surface==Surface::gravel&&
                cv::play::nav_terrain_clear(*alpine_ground,prior,point),"continuous navigable alpine lane");
            for(int offset:{-4,4}){
                const auto edge=point+Vec3{double(offset),0,0};
                check(alpine_ground->sample(edge).normal.y>=cv::play::nav_min_normal_y,"alpine lane shoulder");
            }
            prior=point;
        }
        for(const auto& plant:alpine->plants){
            const auto pos=cv::physics::plant_position(*alpine_ground,plant);
            check(pos.z<=48&&std::abs(pos.x-cv::engineering::alpine_lane_x(pos.z))>=22&&
                cv::physics::plant_visible_on_ground(*alpine_ground,pos),"alpine treeline clearance");
        }
        auto json=encode(*alpine);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::contract(key))==json,"canonical deterministic alpine map");
        auto rover=cv::engineering::preset("offroad");
        check(rover&&instantiate(*alpine,*rover),"alpine vehicle admission");
        auto session=cv::play::Session::from_map(*alpine,*rover);
        check(session&&session->sandbox_enabled()==!ascent&&session->advance(std::chrono::nanoseconds(8333334),{}),"alpine mode and first tick");
        if(ascent){
            check(alpine->goals.size()==7&&alpine->goals.back().max_speed==2&&alpine->goals.back().dwell==1&&alpine->rules.enabled(),"ascent controlled finish and medals");
            for(const auto& goal:alpine->goals)check(goal.body==0&&std::abs(goal.center.y-alpine_ground->sample(goal.center).height-1)<0.001,"ascent terrain-following checkpoints");
        }else check(alpine->goals.empty()&&alpine->time_limit==0,"alpine exploration");
        check(cv::engineering::career_map_id(*alpine).starts_with(std::string(key)+"_")&&
            wb->command("map_contract",key)=="Official contract selected; choose PLAY","alpine menu and identity");
        auto bytes=cv::replay::encode_ground(*alpine_ground);check(bool(bytes),"alpine replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->field&&decoded->field->materials()==alpine->terrain.materials&&
            decoded->vegetation&&decoded->vegetation->plants()==alpine->plants,"alpine replay parity");
    }
    for(const std::string_view key:{"desert_basin","desert_circuit"}){
        const bool race=key=="desert_circuit";
        auto desert=race?cv::engineering::race_trial(key):cv::engineering::contract(key);
        check(desert&&valid(*desert)&&desert->terrain.nx==65&&desert->terrain.nz==65&&desert->terrain.spacing==6,"desert 384m geometry");
        auto dg=ground(*desert);check(bool(dg),"desert ground");
        const auto extremes=std::minmax_element(desert->terrain.heights.begin(),desert->terrain.heights.end());
        check(*extremes.second-*extremes.first>10&&desert->objects.size()==9&&desert->water.empty(),"desert relief and fixed rocks");
        check(dg->sample({0,0,0}).surface==Surface::sand&&dg->sample(desert->spawn).surface==Surface::gravel,"sand and course traction");
        double length=0;
        const auto& route=cv::engineering::desert_course;
        for(std::size_t i=1;i<route.size();++i){
            const auto delta=route[i]-route[i-1];const double segment=norm(delta);length+=segment;
            const auto steps=static_cast<unsigned>(std::ceil(segment/6));
            Vec3 previous=route[i-1];
            for(unsigned j=1;j<=steps;++j){
                const auto point=route[i-1]+delta*(double(j)/steps);
                check(dg->sample(point).surface==Surface::gravel&&cv::play::nav_terrain_clear(*dg,previous,point),"continuous desert course");
                for(const auto& rock:desert->objects)
                    check(std::hypot(point.x-rock.prop.center.x,point.z-rock.prop.center.z)>12,"clear course rocks");
                previous=point;
            }
        }
        check(length>900&&norm(route.front()-route.back())<1e-8,"closed long desert course");
        if(race){
            check(desert->goals.size()==12&&desert->time_limit==480&&desert->rules.enabled(),"desert race rules");
            for(std::size_t i=0;i<desert->goals.size();++i){
                const auto& goal=desert->goals[i];
                check(goal.body==0&&goal.center.x==route[i+1].x&&goal.center.z==route[i+1].z&&
                    std::abs(goal.center.y-dg->sample(goal.center).height-1)<0.001,"desert ordered checkpoints");
            }
        }else check(desert->goals.empty()&&desert->time_limit==0,"desert exploration rules");
        auto json=encode(*desert);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::expedition_map(key))==json,"canonical deterministic desert");
        auto rover=cv::engineering::preset("offroad");
        check(rover&&instantiate(*desert,*rover),"desert vehicle admission");
        auto session=cv::play::Session::from_map(*desert,*rover);
        check(session&&session->sandbox_enabled()==!race&&session->advance(std::chrono::nanoseconds(8333334),{}),"desert first tick and mode");
        check(cv::engineering::career_map_id(*desert).starts_with((race?"race_":"")+std::string(key)+"_")&&
            wb->command(race?"map_race_trial":"map_contract",key)==(race?"Time trial selected; choose PLAY":"Official contract selected; choose PLAY"),"desert selection and career identity");
        auto bytes=cv::replay::encode_ground(*dg);check(bool(bytes),"desert replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->field&&decoded->field->spacing()==6&&decoded->field->materials()==desert->terrain.materials,"desert replay scale and surface parity");
    }
    for(const std::string_view key:{"quarry_terraces","quarry_haul"}){
        const bool haul=key=="quarry_haul";
        auto quarry=cv::engineering::contract(key);
        check(quarry&&valid(*quarry)&&quarry->terrain.nx==65&&quarry->terrain.nz==65&&quarry->terrain.spacing==4,"quarry terrain budget");
        auto qg=ground(*quarry);check(bool(qg),"quarry ground");
        check(std::abs(qg->sample({-48,0,96}).height-qg->sample(quarry->spawn).height-12)<0.001,"quarry terrace elevation");
        const auto west=qg->sample({-48,0,2}),east=qg->sample({48,0,2});
        check(west.normal.y>east.normal.y&&west.normal.y>0.97,"distinct gentle and steep approaches");
        check(qg->sample({-48,0,-84}).surface==Surface::asphalt&&west.surface==Surface::gravel&&qg->sample({72,0,-40}).surface==Surface::mud,"quarry physical materials");
        for(int z=-100;z<=100;z+=4){
            const Vec3 point{-48,0,double(z)},previous{-48,0,double(z-4)};
            check(cv::play::nav_terrain_clear(*qg,previous,point),"continuous west haul road");
            for(const auto& object:quarry->objects)if(object.fixed)
                check(std::hypot(point.x-object.prop.center.x,point.z-object.prop.center.z)>12,"haul road obstacle clearance");
        }
        check(quarry->water.empty()&&quarry->plants.empty(),"dry industrial quarry");
        if(haul){
            check(quarry->objects.size()==10&&quarry->goals.size()==4&&quarry->time_limit==900&&quarry->rules.enabled(),"quarry freight rules");
            check(quarry->goals[0].condition==CargoCondition::attached&&quarry->goals[1].condition==CargoCondition::attached&&
                quarry->goals[2].condition==CargoCondition::released&&quarry->goals[3].body==0,"quarry attach transport unload park");
        }else check(quarry->objects.size()==9&&quarry->goals.empty()&&quarry->time_limit==0,"quarry exploration");
        auto json=encode(*quarry);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::expedition_map(key))==json,"quarry deterministic exchange");
        auto vehicle=cv::engineering::preset(haul?"tow":"offroad");
        check(vehicle&&instantiate(*quarry,*vehicle),"quarry vehicle admission");
        auto session=cv::play::Session::from_map(*quarry,*vehicle);
        check(session&&session->sandbox_enabled()==!haul&&session->advance(std::chrono::nanoseconds(8333334),{}),"quarry first tick and mode");
        if(haul){
            check(quarry->spawn.x==quarry->goals.front().center.x&&quarry->spawn.z==quarry->goals.front().center.z+5,"quarry loading bay");
            check(session->winch_command("winch_attach")=="Cargo attached"&&session->vehicle().cargo_attached(quarry->goals.front().body),"quarry reachable pickup at spawn");
        }
        check(cv::engineering::career_map_id(*quarry).starts_with(std::string(key)+"_")&&
            wb->command("map_contract",key)=="Official contract selected; choose PLAY","quarry selection and record identity");
        auto bytes=cv::replay::encode_ground(*qg);check(bool(bytes),"quarry replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->field&&decoded->field->materials()==quarry->terrain.materials&&
            std::abs(decoded->sample({-48,0,96}).height-12)<0.001,"quarry replay terrain parity");
    }
    for(const std::string_view key:{"crossing_basin","crossing_trial"}){
        const bool trial=key=="crossing_trial";
        auto basin=cv::engineering::contract(key);
        check(basin&&valid(*basin)&&basin->terrain.nx==65&&basin->terrain.nz==65&&basin->terrain.spacing==4,"crossing terrain budget");
        auto g=ground(*basin);check(bool(g),"crossing ground");
        const auto channel=g->water_at({-40,0,0}),ford=g->water_at({40,0,0});
        check(channel&&ford&&std::abs(channel->depth-1.95)<0.001&&std::abs(ford->depth-0.2)<0.001,"deep channel and shallow ford");
        check(!g->water_at(basin->spawn)&&!g->water_at({-40,0,-8})&&!g->water_at({-40,0,8}),"dry spawn and bridge approaches");
        check(basin->bridges.size()==1&&basin->bridges.front().segments==8&&basin->bridges.front().width==6,"physical bridge layout");
        const auto& bridge=basin->bridges.front();
        check(bridge.start.x==-40&&bridge.end.x==-40&&bridge.end.z-bridge.start.z==16,"bridge spans channel");
        const double top=bridge.start.y+bridge.thickness*0.5;
        const double underside=bridge.start.y-bridge.thickness*0.5;
        // Real approach slabs, no terrain penetrating the deck underside.
        check(basin->objects.size()==14,"eight rocks, two approaches, four piers");
        auto physical=compile_world(*basin);check(bool(physical),"bridge physical structure");
        for(unsigned i=0;i<2;++i){
            const double sign=i?1.0:-1.0;
            const auto& slab=physical->obstacles().at(1150+i);
            const auto inner=ray_box(slab,{-40,2,sign*8.15},{0,-1,0},4);
            const auto outer=ray_box(slab,{-40,2,sign*15.95},{0,-1,0},4);
            check(inner&&outer&&std::abs(inner->point.y-top)<0.02&&
                outer->point.y<=0.01&&inner->normal.y>0.998,"slab grade and flush deck entry");
            for(double x:{-42.0,-40.0,-38.0}){
                check(g->sample({x,0,sign*8}).height<underside&&
                    std::abs(g->sample({x,0,sign*16}).height)<1e-8,"clear deck and road terrain");
            }
        }
        for(unsigned i=0;i<4;++i){
            const auto& pier=physical->obstacles().at(1152+i);
            check(std::abs(pier.center.y+pier.half.y-(underside-0.025))<1e-8&&
                pier.half.x>=2.8&&pier.half.z>=0.8,"real pier bearing and clearance");
        }
        check(physical->body_count()==8&&physical->pins().size()==9&&physical->ropes().size()==18,
            "all movable deck sections, pins and cables retained");
        check(g->sample({40,0,0}).surface==Surface::gravel&&g->sample({0,0,0}).surface==Surface::sand,"ford and bank materials");
        if(trial)check(basin->goals.size()==7&&basin->goals[1].center.x==-40&&
            basin->goals[4].center.x==40&&basin->goals.back().dwell==1&&basin->rules.enabled(),"ordered crossing objectives");
        else check(basin->goals.empty()&&basin->time_limit==0,"crossing exploration");
        auto json=encode(*basin);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::expedition_map(key))==json,"crossing deterministic exchange");
        auto rover=cv::engineering::preset("offroad");
        check(rover&&instantiate(*basin,*rover),"crossing bridge vehicle admission");
        auto session=cv::play::Session::from_map(*basin,*rover);
        check(session&&session->sandbox_enabled()==!trial&&session->advance(std::chrono::nanoseconds(8333334),{}),"crossing first tick and mode");
        check(cv::engineering::career_map_id(*basin).starts_with(std::string(key)+"_")&&
            wb->command("map_contract",key)=="Official contract selected; choose PLAY","crossing record and menu identity");
        auto bytes=cv::replay::encode_ground(*g);check(bool(bytes),"crossing replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->field&&decoded->water==g->water&&
            decoded->field->materials()==basin->terrain.materials,"crossing replay ground parity");
    }
    {
        const auto reference=cv::engineering::contract("forest_course");
        check(reference&&valid(*reference),"forest course reference");
        std::set<std::string> identities;
        for(const std::string_view key:{"forest_course","forest_range","forest_patrol"}){
            const bool sandbox=key=="forest_course",patrol=key=="forest_patrol";
            auto forest=cv::engineering::contract(key);
            check(forest&&valid(*forest)&&forest->terrain.nx==65&&forest->terrain.nz==65&&
                forest->terrain.spacing==4,"forest course terrain budget");
            check(forest->terrain.heights==reference->terrain.heights&&
                forest->terrain.materials==reference->terrain.materials&&forest->plants==reference->plants,
                "forest variants share environment");
            check(forest->objects.size()==14&&forest->water.empty()&&!forest->plants.empty()&&
                forest->plants.size()<=max_plants,"forest cover and vegetation budget");
            auto g=ground(*forest);check(bool(g),"forest course ground");
            for(int x:{-48,0,48})for(int z=-100;z<=100;z+=4){
                const Vec3 point{double(x),0,double(z)},previous{double(x),0,double(z-4)};
                check(g->sample(point).surface==Surface::gravel&&
                    cv::play::nav_terrain_clear(*g,previous,point),"forest drive corridors");
                for(const auto& o:forest->objects)
                    check(std::hypot(point.x-o.prop.center.x,point.z-o.prop.center.z)>8,"clear drive corridors");
            }
            check(g->sample({96,0,-48}).surface==Surface::mud,"forest off-road mud");
            for(const auto& p:forest->plants){
                const auto pos=plant_position(*g,p);
                check(std::abs(pos.x)>=64&&plant_visible_on_ground(*g,pos),"vegetation outside range");
            }
            check(forest->targets.size()==(sandbox?0u:8u)&&forest->goals.size()==(patrol?5u:0u)&&
                forest->time_limit==(sandbox?0:600),"forest mode objectives");
            unsigned points=0;
            for(const auto& target:forest->targets){
                const auto found=std::find_if(forest->objects.begin(),forest->objects.end(),
                    [&](const auto& o){return o.prop.id==target.body;});
                check(found!=forest->objects.end()&&found->fixed&&found->prop.kind==PropKind::barrel&&
                    std::abs(found->prop.center.x)==12,"actual accessible fixed target");
                check(target.health==50||target.health==75,"target health tiers");
                points+=target.points;
            }
            check(points==(sandbox?0u:1000u),"forest score budget");
            if(patrol)check(forest->goals.back().dwell==1&&forest->rules.enabled(),"patrol finish and medals");
            auto json=encode(*forest);Definition copy;
            check(json&&decode(*json,copy)&&encode(copy)==json&&
                encode(*cv::engineering::expedition_map(key))==json,"forest deterministic exchange");
            auto rover=cv::engineering::preset(sandbox?"offroad":"pulse_rover");
            check(rover&&instantiate(*forest,*rover),"forest vehicle admission");
            auto session=cv::play::Session::from_map(*forest,*rover);
            check(session&&session->sandbox_enabled()==sandbox&&session->training().has_value()==!sandbox&&
                session->combined().has_value()==patrol&&session->advance(std::chrono::nanoseconds(8333334),{}),
                "forest mode and first tick");
            const auto id=cv::engineering::career_map_id(*forest);
            check(id.starts_with(std::string(key)+"_")&&identities.insert(id).second&&
                wb->command("map_contract",key)=="Official contract selected; choose PLAY","forest menu and identity");
            auto bytes=cv::replay::encode_ground(*g);check(bool(bytes),"forest course replay budget");
            auto decoded=cv::replay::decode_ground(*bytes);
            check(decoded&&decoded->field&&decoded->field->materials()==forest->terrain.materials&&
                decoded->vegetation&&decoded->vegetation->plants()==forest->plants,"forest course replay parity");
        }
    }
    // Large maps go through the same public map/editor/session paths as
    // existing contracts, rather than a second world format.
    for(const std::string_view key:{"highland_basin","ridge_expedition","dune_rally","ravine_freight","quarry_range","combined_outpost"}){
        const bool race=key=="dune_rally",is_freight=key=="ravine_freight",training=key=="quarry_range",combined=key=="combined_outpost";
        auto expedition=race?cv::engineering::race_trial(key):cv::engineering::contract(key);
        check(expedition&&valid(*expedition),"large map validates");
        const auto& terrain=expedition->terrain;
        check(terrain.nx==33&&terrain.nz==33&&terrain.spacing==8&&terrain.heights.size()==1089&&terrain.materials.size()==1024,"256m terrain budget");
        const auto extremes=std::minmax_element(terrain.heights.begin(),terrain.heights.end());
        check(*extremes.second-*extremes.first>4,"nontrivial relief");
        auto expedition_ground=ground(*expedition);check(expedition_ground.has_value(),"large terrain compiles");
        check(std::abs(expedition_ground->sample(expedition->spawn).height+1-expedition->spawn.y)<0.001,"spawn relative to ground");
        check(expedition->objects.size()<=128&&expedition->goals.size()<=64&&expedition->targets.size()<=32,"object and objective limits");
        auto expedition_json=encode(*expedition);Definition expedition_copy;
        check(expedition_json&&decode(*expedition_json,expedition_copy)&&encode(expedition_copy)==expedition_json,"large map canonical JSON exchange");
        check(encode(*cv::engineering::expedition_map(key))==expedition_json,"deterministic map recipe");
        auto rover=cv::engineering::preset(is_freight?"tow":training||combined?"pulse_rover":"offroad");
        check(rover&&instantiate(*expedition,*rover),"large map vehicle admission");
        auto expedition_session=cv::play::Session::from_map(*expedition,*rover);
        check(expedition_session&&expedition_session->advance(std::chrono::nanoseconds(8333334),{}),"large map first physics tick");
        const std::string expected_id=(race?"race_":"")+std::string(key)+"_";
        check(cv::engineering::career_map_id(*expedition).starts_with(expected_id),"stable expedition record identity");
        check(wb->command(race?"map_race_trial":"map_contract",key)==(race?"Time trial selected; choose PLAY":"Official contract selected; choose PLAY"),"select large map through workbench");
        auto terrain_bytes=cv::replay::encode_ground(*expedition_ground);check(terrain_bytes.has_value(),"large map replay terrain encoding");
        auto terrain_copy=cv::replay::decode_ground(*terrain_bytes);
        check(terrain_copy&&terrain_copy->field&&terrain_copy->field->materials()==terrain.materials,"replay surface parity");
        if(race)check(expedition->goals.size()==8&&std::count(terrain.materials.begin(),terrain.materials.end(),Surface::sand)>0,"dune route and sand");
        if(is_freight)check(expedition->goals.front().condition==CargoCondition::attached&&expedition->goals.back().condition==CargoCondition::released,"freight load and unload");
        if(training||combined)check(expedition->targets.size()==6&&expedition_session->training().has_value(),"damageable target course");
        if(combined)check(expedition_session->combined().has_value(),"combined mission");
        const bool sandbox=key=="highland_basin";
        check(expedition_session->sandbox_enabled()==sandbox,"large map sandbox mode matches recipe");
        if(sandbox){
            // from_map retains a Mission even when the map has no goals.
            const auto& empty_mission=expedition_session->mission();
            check(empty_mission&&empty_mission->total()==0&&empty_mission->completed()==0&&!empty_mission->active_goal(),"sandbox has no objectives");
            check(empty_mission->result()==Result::running&&!empty_mission->career_record(),"sandbox has no terminal career outcome");
            check(!expedition_session->training()&&!expedition_session->combined(),"sandbox has no training or combined goals");
            check(expedition_session->sandbox_command("sandbox_export")=="No temporary objects","sandbox tools accessible");
        }
    }
    {
        // Preserve the published recipe and its career identity. The optional
        // refined version has its own custom fingerprint and exact old shape.
        auto original=cv::engineering::expedition_map("dune_rally");
        check(bool(original),"dense expedition source");
        auto original_json=encode(*original);auto original_id=cv::engineering::career_map_id(*original);
        auto refined=refined_terrain(original->terrain);check(refined&&refined->nx==65&&refined->nz==65&&refined->spacing==4,"256m high resolution terrain");
        auto dense=*original;dense.terrain=std::move(*refined);
        check(valid(dense)&&!can_refine_terrain(dense.terrain),"dense terrain valid and bounded");
        auto dense_json=encode(dense);Definition restored_dense;
        check(dense_json&&dense_json->size()<cv::json::max_bytes&&decode(*dense_json,restored_dense)&&encode(restored_dense)==dense_json,"dense map JSON exchange");
        check(encode(*original)==original_json&&cv::engineering::career_map_id(*original)==original_id&&cv::engineering::career_map_id(dense).starts_with("custom_"),"original career identity preserved");
        auto dense_ground=ground(dense);check(bool(dense_ground),"dense ground");
        auto chunks=cv::render::terrain_chunks(*dense_ground);
        check(chunks&&chunks->size()==16,"dense map chunk count");
        auto terrain_data=cv::replay::encode_ground(*dense_ground);
        check(terrain_data&&terrain_data->size()<cv::replay::ground_limit,"dense replay budget");
        auto replay_ground=cv::replay::decode_ground(*terrain_data);
        check(replay_ground&&replay_ground->field&&replay_ground->field->width()==65&&replay_ground->field->materials()==dense.terrain.materials,"dense replay terrain roundtrip");
        auto rover=cv::engineering::preset("offroad");
        check(bool(rover),"dense test vehicle");
        auto session=cv::play::Session::from_map(dense,*rover);
        check(session&&session->advance(std::chrono::nanoseconds(8333334),{}),"dense first physics tick");
        auto oversized=dense;oversized.terrain.nx=66;check(!valid(oversized),"map resolution cap");
    }
    {
        auto yard=cv::engineering::expedition_map("boulder_yard");
        check(yard&&valid(*yard)&&yard->objects.size()==12,"boulder yard fixture");
        auto data=encode(*yard);Definition copy;
        check(data&&data->find("\"version\":9")!=std::string::npos&&decode(*data,copy)&&encode(copy)==data,"v9 boulder map round trip");
        auto old=*data;old.replace(old.find("\"version\":9"),11,"\"version\":8");
        check(!decode(old,copy),"legacy schema rejects boulder");
        auto world=compile_world(*yard);check(world&&world->body_count()==6&&world->obstacles().size()==6,"dynamic and fixed boulder budgets");
        for(const auto& object:yard->objects)check(world->rock_object(object.prop.id),"authoritative rock marker");
        auto rover=cv::engineering::preset("offroad");
        auto solo=instantiate(*yard,*rover);check(bool(solo),"boulder solo world");
        auto scene=cv::render::capture(*solo);
        std::size_t count=0;for(const auto& i:scene.instances)if(i.visual_id==cv::render::rock_visual){
            ++count;check(i.shape.kind==ShapeKind::prism24&&cv::net::valid_visual(i),"valid rock snapshot marker");
        }
        check(count==12,"all rock visuals captured");
        auto batches=cv::render::batches(scene);
        check(std::count_if(batches.cylinders.begin(),batches.cylinders.end(),[](const auto& p){return p.material==static_cast<float>(cv::render::Material::gravel);})==12,"stone material batches");
        auto visuals=cv::net::encode_visual(scene);check(bool(visuals),"rock visual encoding");
        auto restored=scene;for(auto& i:restored.instances)i.visual_id={};
        check(cv::net::decode_visual(*visuals,restored),"rock visual roundtrip");
        check(std::count_if(restored.instances.begin(),restored.instances.end(),[](const auto& i){return i.visual_id==cv::render::rock_visual;})==12,"rock identity retained");
        check(cv::engineering::career_map_id(*yard).starts_with("boulder_yard_"),"boulder map identity");
    }
    {
        auto rock=cv::engineering::contract("rock_pass"),base=cv::engineering::contract("highland_basin");
        check(rock&&base&&valid(*rock)&&rock->terrain.nx==65&&rock->terrain.nz==65&&rock->terrain.spacing==4,"rock pass refined terrain");
        auto prior=refined_terrain(base->terrain);check(bool(prior),"rock pass base refinement");
        std::size_t raised=0;
        for(std::size_t i=0;i<prior->heights.size();++i){
            check(rock->terrain.heights[i]>=prior->heights[i],"rock pass only raises natural formations");
            raised+=rock->terrain.heights[i]>prior->heights[i];
        }
        check(raised>=32&&rock->objects.empty(),"natural formations replace artificial blocks");
        auto g=ground(*rock),original=ground(*base);check(g&&original,"rock pass collision terrain");
        constexpr std::array<Vec3,6> route{{{0,0,-104},{0,0,-64},{-40,0,-16},{0,0,32},{48,0,64},{0,0,104}}};
        for(std::size_t i=1;i<route.size();++i)for(unsigned step=0;step<=20;++step){
            const auto p=route[i-1]+(route[i]-route[i-1])*(double(step)/20);
            check(std::abs(g->sample(p).height-original->sample(p).height)<1e-8,"main route remains unchanged");
        }
        auto data=encode(*rock);Definition copy;
        check(data&&decode(*data,copy)&&encode(copy)==data&&encode(*cv::engineering::contract("rock_pass"))==data,"rock pass canonical round trip");
        auto replay=cv::replay::encode_ground(*g);check(bool(replay),"rock pass replay terrain");
        auto restored=cv::replay::decode_ground(*replay);check(restored&&restored->field->materials()==g->field->materials(),"rock pass replay material parity");
        check(cv::engineering::career_map_id(*rock).starts_with("rock_pass_")&&
            wb->command("map_contract","rock_pass")=="Official contract selected; choose PLAY","rock pass menu identity");
    }
    {
        auto woodland=cv::engineering::contract("woodland_trail");
        check(woodland&&valid(*woodland),"woodland map");
        auto data=encode(*woodland);Definition copy;
        check(data&&data->find("\"version\":8")!=std::string::npos&&decode(*data,copy)&&encode(copy)==data,"physical tree canonical v8");
        auto old=*data;old.replace(old.find("\"version\":8"),11,"\"version\":7");
        check(!decode(old,copy),"legacy map cannot hide solid tree kind");
        const auto count=std::count_if(woodland->plants.begin(),woodland->plants.end(),cv::physics::solid_tree);
        check(count>0&&count<=cv::physics::max_solid_trees,"bounded physical trees");
        auto world=compile_world(*woodland);check(bool(world),"woodland authoritative world");
        std::size_t trunks=0;
        for(const auto& [id,shape]:world->obstacles())if(world->tree_obstacle(id)){
            ++trunks;check(shape.kind==ShapeKind::prism24,"cylindrical tree collision");
        }
        check(trunks==static_cast<std::size_t>(count),"all woodland trunks instantiated");
        {
            auto test_map=*woodland;
            if(test_map.goals.empty())test_map.goals.push_back({0,test_map.spawn,0.1,1,100,0});
            Editor preview_editor;check(preview_editor.replace(test_map),"tree preview fixture");
            PreviewCache preview_cache;
            const auto& base=preview_cache.get(preview_editor);
            check(base.pick_instances.size()==base.picks.size()&&base.scene.instances.size()>base.picks.size(),"explicit pick instance mapping");
            auto colored=base.scene;
            tint_picks(colored,base,[](Selection s){return s.kind==Element::goal;},{1,0.65,0.12});
            std::size_t goals=0;
            for(std::size_t i=0;i<base.picks.size();++i){
                const auto index=base.pick_instances[i];
                check(index<colored.instances.size(),"valid pick instance index");
                if(base.picks[i].first.kind==Element::goal){
                    ++goals;check(colored.instances[index].color.x==1&&base.scene.instances[index].color.x==0.2,"goal tint without modifying cache");
                }
            }
            check(goals==test_map.goals.size(),"all goal markers tinted");
            for(const auto& item:colored.instances)if(world->tree_obstacle(item.key.id))
                check(item.color.x==0.25&&item.color.y==0.14,"physical trunk never receives goal tint");
            Editor staged_preview=preview_editor;
            for(int i=0;i<20;++i){preview_cache.get(preview_editor);preview_cache.get(staged_preview);}
            check(preview_cache.builds()==1,"40 unchanged preview reads use one compilation");
            check(!staged_preview.paint({0,0,0},Surface::grass,4)&&preview_cache.get(staged_preview).picks.size()==base.picks.size()&&preview_cache.builds()==1,"refused edit retains cache");
            auto changed_preview=test_map;changed_preview.time_limit=changed_preview.time_limit==0?100:changed_preview.time_limit+1;
            check(staged_preview.replace(std::move(changed_preview)),"preview changed snapshot");
            preview_cache.get(staged_preview);check(preview_cache.builds()==2,"changed snapshot rebuilds preview");
            check(staged_preview.undo(),"preview undo");preview_cache.get(staged_preview);check(preview_cache.builds()==3,"undo refreshes preview");
            check(staged_preview.redo(),"preview redo");preview_cache.get(staged_preview);check(preview_cache.builds()==4,"redo refreshes preview");
            preview_cache.clear();preview_cache.get(preview_editor);check(preview_cache.builds()==5,"explicit preview cache reset");
        }
        auto rover=cv::engineering::preset("offroad");
        auto solo=instantiate(*woodland,*rover);
        check(solo&&solo->world().obstacles().size()==world->obstacles().size(),"solo and LAN trunk parity");
        auto scene=cv::render::capture(*solo);
        std::size_t visible=0;for(const auto& i:scene.instances)if(solo->world().tree_obstacle(i.key.id)&&i.key.kind==cv::render::Kind::obstacle){
            ++visible;check(i.color.x==0.25&&i.color.y==0.14,"always visible bark trunk");
        }
        check(visible==trunks,"scene snapshot contains all trunks");
        auto g=ground(*woodland);auto archive=cv::replay::encode_ground(*g);check(bool(archive),"woodland replay");
        auto replay=cv::replay::decode_ground(*archive);
        check(replay&&replay->vegetation&&replay->vegetation->plants()==woodland->plants,"physical tree replay records");
        check(cv::engineering::career_map_id(*woodland).starts_with("woodland_trail_")&&
            wb->command("map_contract","woodland_trail")=="Official contract selected; choose PLAY","woodland menu identity");
    }
    {
        auto forest=cv::engineering::contract("forest_expedition"),bare=cv::engineering::contract("highland_basin");
        check(forest&&bare&&valid(*forest)&&!forest->plants.empty()&&forest->plants.size()<=cv::physics::max_plants&&bare->plants.empty(),"forest map budget");
        check(forest->terrain.heights==bare->terrain.heights&&forest->terrain.materials==bare->terrain.materials,"forest preserves terrain");
        auto g=ground(*forest);check(g&&g->vegetation&&g->vegetation->plants()==forest->plants,"forest ground records");
        std::array<unsigned,3> kinds{};
        for(const auto& plant:forest->plants){
            ++kinds[static_cast<unsigned>(plant.kind)];
            const auto p=cv::physics::plant_position(*g,plant);
            check(cv::physics::plant_visible_on_ground(*g,p)&&std::hypot(p.x-forest->spawn.x,p.z-forest->spawn.z)>=25,"forest clear spawn and slope");
        }
        check(kinds[0]>0&&kinds[1]>0&&kinds[2]>0,"all vegetation types");
        auto data=encode(*forest);Definition copy;
        check(data&&data->find("\"version\":7")!=std::string::npos&&decode(*data,copy)&&encode(copy)==data&&
            encode(*cv::engineering::contract("forest_expedition"))==data,"canonical deterministic forest");
        auto invalid=*forest;invalid.plants.push_back(invalid.plants.front());check(!valid(invalid),"duplicate plant coordinate rejected");
        invalid=*forest;invalid.plants.front().variant=16;check(!valid(invalid),"invalid plant variation rejected");
        auto dry=*forest;dry.plants.clear();check(encode(dry)==encode(*bare),"legacy forest-free map bytes unchanged");
        auto archive=cv::replay::encode_ground(*g);check(bool(archive),"forest replay terrain");
        auto replay=cv::replay::decode_ground(*archive);check(replay&&replay->vegetation&&replay->vegetation->plants()==forest->plants,"forest replay parity");
        auto rover=cv::engineering::preset("offroad");
        auto play=cv::play::Session::from_map(*forest,*rover),control=cv::play::Session::from_map(*bare,*rover);
        check(play&&control&&play->sandbox_enabled()&&play->vehicle().world().body_count()==control->vehicle().world().body_count(),"cosmetic vegetation has no bodies");
        check(play->advance(std::chrono::nanoseconds(8333334),{})&&control->advance(std::chrono::nanoseconds(8333334),{}),"forest physics first tick");
        check(cv::engineering::career_map_id(*forest).starts_with("forest_expedition_")&&
            wb->command("map_contract","forest_expedition")=="Official contract selected; choose PLAY","forest menu and identity");
    }
    {
        auto water=cv::engineering::contract("water_proving_ground");
        check(water&&valid(*water)&&water->terrain.nx==65&&water->terrain.nz==65&&water->water.size()==2,"water proving ground");
        auto g=ground(*water);check(bool(g),"water proving ground terrain");
        auto ford=g->water_at({-44,0,8}),lake=g->water_at({48,0,24});
        check(ford&&lake&&std::abs(ford->depth-0.6)<1e-9&&std::abs(lake->depth-5)<1e-9&&!g->water_at(water->spawn),"shallow ford, deep lake, dry spawn");
        auto data=encode(*water);Definition copy;
        check(data&&decode(*data,copy)&&encode(copy)==data&&encode(*cv::engineering::contract("water_proving_ground"))==data,"deterministic wet map exchange");
        check(cv::engineering::career_map_id(*water).starts_with("water_proving_ground_"),"wet map career key");
        auto rover=cv::engineering::preset("offroad");
        auto play=cv::play::Session::from_map(*water,*rover);
        check(play&&play->sandbox_enabled()&&play->advance(std::chrono::nanoseconds(8333334),{}),"water sandbox first tick");
        check(wb->command("map_contract","water_proving_ground")=="Official contract selected; choose PLAY","water map selection");
        auto archive=cv::replay::encode_ground(*g);check(bool(archive),"wet map replay terrain");
        auto replay=cv::replay::decode_ground(*archive);
        check(replay&&replay->water==g->water,"wet map replay parity");
    }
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
    {
        using namespace cv::engineering;
        // Independent legacy oracle: no dimension or fingerprint filtering.
        const auto legacy=[](const Definition& map){
            const auto bytes=encode(map);if(!bytes)return std::string{};
            std::string label="custom";
            for(const auto& recipe:career_recipes){
                const auto candidate=career_recipe_map(recipe);
                if(candidate&&encode(*candidate)==bytes){label=career_recipe_label(recipe);break;}
            }
            return career_identity(label,career_hash(*bytes));
        };
        Definition unknown;
        CareerLookupWork work;
        check(career_map_id(unknown,&work)==legacy(unknown)&&work.recipe_builds==0&&
            work.index_builds==0&&work.exact_compares==0,"unmatched grid skips catalogue");
        auto invalid=unknown;invalid.terrain.nx=66;
        check(career_map_id(invalid,&work).empty()&&work.recipe_builds==0,"invalid map skips index");
        std::set<std::string> labels;
        for(const auto& recipe:career_recipes){
            check(labels.insert(career_recipe_label(recipe)).second,"unique career recipe label");
            const auto map=career_recipe_map(recipe);
            check(map&&map->terrain.nx==recipe.nx&&map->terrain.nz==recipe.nz,"career grid descriptor parity");
            const auto expected=legacy(*map);
            check(career_map_id(*map,&work)==expected,"indexed career identity legacy parity");
            check(career_map_id(*map,&work)==expected&&work.index_builds==0&&
                work.recipe_builds==1&&work.exact_compares==1,"warm official lookup generates one candidate");
            auto bytes=encode(*map);Definition copy;
            check(bytes&&decode(*bytes,copy)&&career_map_id(copy)==expected,"import identity parity");
        }
        auto edited=contract("forest_patrol");
        check(bool(edited),"edited identity fixture");
        edited->goals.back().radius+=0.125;
        check(career_map_id(*edited,&work)==legacy(*edited)&&
            career_map_id(*edited,&work).starts_with("custom_")&&work.index_builds==0&&
            work.recipe_builds==0&&work.exact_compares==0,"warm custom lookup avoids recipe generation");
        std::cout<<"career catalogue "<<std::size(career_recipes)<<" entries; warm official 1 recipe, custom 0\\n";
    }
    {
        Editor history;
        auto map=cv::engineering::contract("forest_course");
        check(map&&history.replace(*map),"large history fixture");
        const auto* original=&history.design();
        const auto original_bytes=history.save();
        check(original_bytes.has_value(),"history original bytes");
        {
            Editor cached=history;
            const auto builds=cached.save_builds();
            for(int i=0;i<8;++i)check(cached.save()==original_bytes,"canonical repeated export");
            check(cached.save_builds()==builds,"staged editor shares warm export cache");
            check(!cached.import("invalid")&&cached.save()==original_bytes&&cached.save_builds()==builds,"failed import keeps export cache");
            check(cached.spawn({0,0,-100})&&cached.save()==encode(cached.design())&&cached.save_builds()==builds+1,"mutation invalidates export cache");
            const auto changed_bytes=cached.save();
            check(changed_bytes!=original_bytes&&cached.undo()&&cached.save()==original_bytes&&cached.save_builds()==builds+2,"undo refreshes canonical bytes");
            check(cached.redo()&&cached.save()==changed_bytes&&cached.save_builds()==builds+3,"redo refreshes canonical bytes");
            check(cached.import(*original_bytes)&&cached.save()==original_bytes&&cached.save_builds()==builds+4,"import retains canonical encoding");
            const auto before_clear=cached.save_builds();
            check(cached.set_plants({})&&cached.save()==encode(cached.design())&&cached.save_builds()==before_clear,"encoded vegetation commit seeds cache");
            check(history.save()==original_bytes,"fork does not mutate source export");
            Definition no_materials;no_materials.terrain.materials.clear();
            check(cached.replace(no_materials)&&!cached.save(),"valid but nonencodable map refused by export");
            const auto failed_builds=cached.save_builds();
            check(!cached.save()&&cached.save_builds()==failed_builds,"negative cache avoids repeated invalid export");
        }
        Editor staged=history;
        check(&staged.design()==original,"staging shares immutable current map");
        {
            Editor brush=history;
            const auto& t=brush.design().terrain;
            const Vec3 point{t.x+t.spacing*0.25,0,t.z+t.spacing*0.25};
            const auto surface=t.materials.front();
            const auto height=t.heights.front();
            const auto other=surface==Surface::gravel?Surface::sand:Surface::gravel;
            check(!brush.paint(point,surface)&&!brush.height(point,height,0,true)&&
                !brush.configure_goal(brush.design().goals.size(),0,Goal{})&&
                !brush.configure_link(brush.design().links.size()+1,Link{}).has_value()&&
                !brush.erase_link(0)&&&brush.design()==original&&brush.save()==original_bytes,
                "no-op brush and invalid indices preserve snapshot");
            check(brush.paint(point,other)&&brush.design().terrain.materials.front()==other&&
                brush.undo()&&&brush.design()==original&&brush.redo(),"lazy paint retains undo redo");
            const auto* painted=&brush.design();
            check(brush.height(point,height+0.125,0,true)&&brush.design().terrain.heights.front()==height+0.125&&
                brush.undo()&&&brush.design()==painted&&brush.redo(),"lazy height retains undo redo");
        }
        auto invalid=*map;invalid.terrain.nx=66;
        check(!staged.replace(std::move(invalid))&&&staged.design()==original&&
            staged.save()==original_bytes,"failed staged replacement is atomic");
        check(staged.spawn({0,0,-100})&&&staged.design()!=original&&
            &history.design()==original&&history.save()==original_bytes,"staged mutation isolates source");
        const auto* edited=&staged.design();
        check(staged.undo()&&&staged.design()==original&&staged.redo()&&
            &staged.design()==edited,"undo redo share original snapshots");
        check(history.can_undo()&&!history.can_redo(),"source history unaffected");
        history=std::move(staged);
        check(&history.design()==edited&&history.undo()&&&history.design()==original,"staged commit retains history");
        check(history.spawn({0,0,-96})&&!history.can_redo(),"new edit invalidates redo");
        for(unsigned i=0;i<30;++i)
            check(history.spawn({0,0,-96.0+double(i)}),"bounded large history edit");
        Editor fork=history;
        const auto* latest=&history.design();
        for(unsigned i=0;i<24;++i)check(fork.undo(),"24 undo snapshots retained");
        check(!fork.undo()&&!fork.can_undo()&&&history.design()==latest,"undo cap and fork isolation");
        for(unsigned i=0;i<24;++i)check(fork.redo(),"24 redo snapshots retained");
        check(!fork.redo()&&&fork.design()==latest,"redo restores exact shared snapshot");
        check(history.undo()&&&history.design()!=latest&&&fork.design()==latest,"fork survives source undo");
        std::cout<<"large map history: 24 shared undo/redo snapshots, isolated staged edits\n";
    }
    const auto selected_map=wb->command("map_export");
    check(wb->command("map_contract","invalid")=="Invalid official contract"&&wb->command("map_export")==selected_map,"invalid contract preserves map");
    std::cout<<"contract schema, admission, integrity, medals and editor checks passed\n";
}
