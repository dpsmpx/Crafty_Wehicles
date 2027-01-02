#pragma once
static void tank_scenario_tests(){
    using W=cv::editor::Workbench;
    auto b=W::create();
    check(b&&b->command("edit")=="OK EDIT"&&b->command("map_new")=="New flat map"&&
          b->command("map_edit")=="OK MAP","scenario map editor");
    const auto garage=b->design();
    check(b->command("map_tank_template","crossroads")=="OK MAP"&&
          b->command("map_tanks_ui").ends_with("\t45\t1\t2\t3\t4"),"editable crossroads preset");
    const auto template_map=b->command("map_export");
    check(b->command("map_exit")=="OK EDIT"&&b->command("match_tanks","flank")=="OK PLAY"&&
          b->match()->remaining()==90&&b->match()->stats().enemy_alive==1&&b->command("edit")=="OK EDIT"&&
          b->command("map_export")==template_map,"direct preset leaves map untouched");
    check(b->command("match_tanks","crossroads")=="OK PLAY"&&b->match()->stats().enemy_alive==3&&
          b->command("edit")=="OK EDIT"&&b->command("map_new")=="New flat map"&&b->command("map_edit")=="OK MAP","start second preset");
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
    check(b->command("map_tanks_ui").ends_with("\t30\t1\t2\t1\t2"),"scenario settings");
    const auto encoded=b->command("map_export");
    check(encoded.starts_with("MAP JSON\n")&&encoded.find("\"version\":10")!=std::string::npos,"v10 scenario export");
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
    d.tanks->rivals.push_back({0,0,8});
    check(!launch(),"blocked spawn rejected");
    d.tanks->rivals.back()={-14,0,-12};
    auto multi=launch();
    check(multi&&multi->free_for_all()&&multi->stats().enemy_alive==2,"three player free-for-all");
    d.tanks->rivals.push_back({14,0,-12});
    d.tanks->rivals.push_back({24,0,-12});
    check(!cv::maps::encode(d)&&!launch(),"bounded rival roster");
}
