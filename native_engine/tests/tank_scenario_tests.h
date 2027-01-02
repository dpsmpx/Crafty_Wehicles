#pragma once
static void tank_scenario_tests(){
    using W=cv::editor::Workbench;
    auto b=W::create();
    check(b&&b->command("edit")=="OK EDIT"&&b->command("map_new")=="New flat map"&&
          b->command("map_edit")=="OK MAP","scenario map editor");
    const auto garage=b->design();
    check(b->command("map_tank_template","crossroads")=="OK MAP"&&
          b->command("map_tanks_ui").ends_with("\t45\t1\t0\t3\t4\t2"),"editable crossroads preset");
    const auto template_map=b->command("map_export");
    check(b->command("map_exit")=="OK EDIT"&&b->command("match_tanks","flank")=="OK PLAY"&&
          b->match()->remaining()==90&&b->match()->style()==BotStyle::learner&&b->match()->stats().enemy_alive==1&&b->command("edit")=="OK EDIT"&&
          b->command("map_export")==template_map,"direct preset leaves map untouched");
    check(b->command("match_tanks","crossroads")=="OK PLAY"&&b->match()->stats().enemy_alive==3&&
          b->match()->style()==BotStyle::standard,"start second preset");
    auto opener=b->match()->retry_tanks();
    check(bool(opener),"restart protected scenario");
    for(int tick=0;tick<240;++tick){
        check(opener->tick({0,0,true})&&!opener->tanks()->exposed&&opener->arena().cab_health(1)==1,
              "time to orient at spawn without incoming fire");
    }
    check(b->command("edit")=="OK EDIT"&&b->command("match_tanks","crossroads:mixed")=="Unknown bot profile"&&
          b->command("match_tanks","map:learner")=="Unknown bot profile","custom maps own their profile");
    for(const auto& [payload,expected]:std::array{
            std::pair{"flank:standard",BotStyle::standard},std::pair{"crossroads:pressure",BotStyle::pressure},
            std::pair{"flank:distance",BotStyle::distance},std::pair{"crossroads:learner",BotStyle::learner}}){
        check(b->command("match_tanks",payload)=="OK PLAY"&&b->match()->style()==expected&&
              b->command("match_tanks_retry")=="OK PLAY"&&b->match()->style()==expected&&
              b->command("edit")=="OK EDIT"&&b->command("map_export")==template_map,"private profile survives retry only");
    }
    check(b->command("map_new")=="New flat map"&&b->command("map_edit")=="OK MAP","leave scenario templates");
    const auto original=b->command("map_export");
    check(b->command("match_tanks","map")!="OK PLAY"&&b->map_editing(),"empty map is not a drill");
    auto place=[&](const char* tool,const char* point){
        check(b->command("map_tool",tool).starts_with("Map tool: "),"scenario placement tool");
        check(b->command("map_stage_at",point).starts_with("Map placement ready"),"preview scenario point");
        check(b->command("placement_confirm")=="Map updated","commit scenario point");
    };
    check(b->command("map_tool","tank_rival").starts_with("Map tool: ")&&
          b->command("map_stage_at","[0,2]").starts_with("Keep tank")&&
          b->command("placement_cancel")=="Placement preview cleared"&&b->command("map_export")==original,"no overlapping spawn");
    place("tank_rival","[0,16]");
    check(b->command("undo")=="OK"&&b->command("map_export")==original&&b->command("redo")=="OK","undo restores legacy bytes");
    place("tank_patrol","[12,12]");
    place("tank_patrol","[12,-8]");
    const auto settings=[&](){return "[\""+std::to_string(b->terrain_revision())+"\",30,1,2,0]";};
    const auto apply=settings();
    check(b->command("map_tanks_set",apply)=="Tank scenario updated"&&b->command("map_tanks_set",apply).starts_with("Map changed"),"revision-bound rules");
    check(b->command("map_tanks_ui").ends_with("\t30\t1\t2\t1\t2\t0"),"scenario settings");
    const auto encoded=b->command("map_export");
    check(encoded.starts_with("MAP JSON\n")&&encoded.find("\"version\":10")!=std::string::npos,"v10 scenario export");
    place("tank_cover","[-12,0]");
    check(b->command("map_tanks_check").starts_with("Starts and routes checked"),"route preflight");
    const auto covered=b->command("map_export");
    check(covered.find("\"version\":11")!=std::string::npos&&b->command("map_import",covered.substr(9))=="Map imported"&&
          b->command("map_export")==covered,"v11 cover route round trip");
    check(b->command("map_tanks_set","[\""+std::to_string(b->terrain_revision())+"\",30,1,2,4]")=="Tank scenario updated"&&
          b->command("map_export")==encoded,"removing last position restores v10");
    cv::maps::Definition d;
    check(cv::maps::decode(encoded.substr(9),d)&&d.tanks&&d.tanks->rivals.size()==1&&d.tanks->patrol.size()==2,"decode scenario");
    auto invalid=encoded.substr(9);
    auto pos=invalid.find("\"tanks\":[30,");
    check(pos!=std::string::npos,"scenario wire");
    invalid.replace(pos+9,2,"29");
    check(b->command("map_import",invalid)=="Invalid map"&&b->command("map_export")==encoded,"bad timer atomic rejection");
    check(b->command("map_new")=="New flat map"&&b->command("map_import",encoded.substr(9))=="Map imported"&&
          b->command("map_export")==encoded,"scenario sharing round trip");
    check(b->command("match_tanks","map")=="OK PLAY"&&!b->map_editing()&&b->match()->remaining()==30&&
          b->match()->style()==BotStyle::pressure&&std::abs(b->match()->arena().vehicle(2)->body().world_point({}).z-16)<1e-8,"launch map with authored profile");
    check(b->command("match_tanks_retry")=="OK PLAY"&&b->match()->tanks()->scenario->tanks->patrol.size()==2&&
          b->command("edit")=="OK EDIT"&&b->design()==garage&&b->command("map_export")==encoded,"retry retains private map and draft");
    check(b->command("match_tanks","map")=="OK PLAY","launch from garage");
    const auto launch=[&](){return MatchSession::create_tanks(TankDrill::duel,BotStyle::standard,std::make_shared<const cv::maps::Definition>(d));};
    d.objects.push_back({{1100,PropKind::platform,{0,2,8},{4,2,1},100,{}},true});
    auto patrol=launch();
    check(patrol&&patrol->tick({})&&patrol->navigation().at(2).destination.x==12,"hidden bot searches assigned route");
    d.tanks->patrol.clear();
    d.objects.front().prop.half.x=32;
    for(bool survive:{true,false}){
        d.tanks->survive=survive;
        auto round=launch();
        check(bool(round),"deadline setup");
        for(int i=0;i<3600;++i)check(round->tick({0,0,true}),"deadline simulation");
        check(round->stats().ticks==3600&&round->stats().result==(survive?MatchResult::win:MatchResult::loss)&&
              round->command("match_tanks_review").starts_with(survive?"TANK_REVIEW1\tsurvive":"TANK_REVIEW1\teliminate"),"objective at deadline");
    }
    d.tanks->survive=true;
    d.tanks->cover={{0,0,22}};
    check(!launch(),"no route through continuous wall");
    d.tanks->cover={{0,0,-9}};
    auto hide=launch();
    check(hide&&!hide->player_contact(2)&&hide->tanks()->destination(),"unknown enemy behind wall");
    auto exercise=*hide->tanks();
    const auto inside=*exercise.destination();
    for(unsigned i=0;i<89;++i)exercise.update_cover(inside,false);
    check(exercise.secured==0&&exercise.holding==89,"continuous hold needed");
    exercise.update_cover(inside,true);
    check(!exercise.holding&&!exercise.secured,"detection interrupts hold");
    exercise.update_cover(inside,false);exercise.update_cover({},false);
    check(!exercise.holding,"leaving interrupts hold");
    for(bool move:{false,true}){
        auto run=launch();
        bool stop=!move;
        for(int tick=0;tick<3600;++tick){
            if(run->vehicle().body().pose().center.z< -7.5)stop=true;
            check(run->tick({stop?0.0:-0.6,0,stop}),"cover exercise tick");
        }
        check(run->stats().result==(move?MatchResult::win:MatchResult::loss)&&
              run->tank_attempt().ends_with(move?"\t1\t1":"\t0\t1"),"survival alone cannot substitute for relocation");
        auto again=run->retry_tanks();
        check(again&&!again->tanks()->secured&&!again->tanks()->holding&&again->tanks()->previous==run->tank_attempt(),"restart clears position progress");
    }
    d.tanks->cover.clear();
    d.tanks->rivals.push_back({0,0,8});
    check(!launch(),"blocked spawn rejected");
    d.tanks->rivals.back()={-14,0,-12};
    auto multi=launch();
    check(multi&&multi->free_for_all()&&multi->stats().enemy_alive==2,"three player free-for-all");
    d.tanks->rivals.push_back({14,0,-12});
    d.tanks->rivals.push_back({24,0,-12});
    check(!cv::maps::encode(d)&&!launch(),"bounded rival roster");
}
