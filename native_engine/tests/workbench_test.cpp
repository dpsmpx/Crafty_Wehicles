#include "workbench.h"
#include "career_mailbox.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using namespace std::chrono_literals;
namespace e=cv::editor;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    // The automatic device benchmark uses these exact independent local
    // fixture transitions, so fail CI before shipping an unavailable case.
    for(int scene=0;scene<3;++scene){
        auto fixture=e::Workbench::create();check(bool(fixture),"benchmark fixture");
        check(fixture->command("edit")=="OK EDIT","benchmark editor");
        if(scene==1){
            check(fixture->command("map_stress")=="Physics stress yard selected","benchmark stress map");
            check(fixture->command("play")=="OK PLAY","benchmark stress start");
            check(fixture->vehicle().world().body_count()>=30,"benchmark stress body count");
        }else if(scene==2){
            check(fixture->command("convoy_route")=="OK PLAY","benchmark convoy start");
            check((fixture->game_ui_flags()&e::Workbench::hud_fleet)&&!(fixture->game_ui_flags()&e::Workbench::hud_pulse),"convoy HUD");
        }
        for(int i=0;i<120;++i){
            auto frame=fixture->advance(8333334ns,{0.4,0.2,false});
            check(frame&&frame->ticks==unsigned(scene!=0),"benchmark fixture tick");
        }
    }
    // Checked component edits must reject stale values without changing draft.
    {
        auto fixture=e::Workbench::create();check(bool(fixture)&&fixture->command("edit")=="OK EDIT","component editor");
        const auto cab=std::find_if(fixture->design().blocks.parts.begin(),fixture->design().blocks.parts.end(),[](const auto& p){return p.kind=="cab";});
        check(cab!=fixture->design().blocks.parts.end(),"cab fixture");
        const auto id=std::to_string(cab->id);
        check(fixture->command("element_select","[0,"+id+"]")=="Selected #"+id,"cab selected");
        check(fixture->command("logic_set_checked","["+id+",0,0,0,0.5,1,2,3,0.123456789012345]")=="OK","checked logic");
        const auto precise=fixture->design();
        check(fixture->command("logic_get").find("0.123456789012345")!=std::string::npos,"precise logic snapshot");
        check(fixture->command("logic_set_checked","["+id+",0,0,0,0.5,0,0,0,0.5]")=="Selection changed"&&fixture->design()==precise,"stale logic rejected");
        const std::string before=R"({"mode":"direct","profile":"road","steering_mode":"axle","tire_model":"force"})";
        const std::string after=R"({"mode":"manual","profile":"sport","steering_mode":"differential","tire_model":"rotational"})";
        const auto update="["+id+",\"transmission\","+before+","+after+"]";
        check(fixture->command("tune_set_checked",update)=="OK","checked transmission");
        const auto tuned=fixture->design();
        check(fixture->command("tune_set_checked",update)=="Selection changed"&&fixture->design()==tuned,"stale tuning rejected");
        check(fixture->command("undo")=="OK"&&fixture->design()==precise,"undo checked tuning");
        check(fixture->command("redo")=="OK"&&fixture->design()==tuned,"redo checked tuning");
    }
    {
        auto garage=e::Workbench::create();
        check(garage&&garage->command("edit")=="OK EDIT"&&garage->command("preset","tracked_rover")=="OK","garage track preset");
        const auto original=garage->design();
        const auto bytes=garage->save();
        check(bytes&&garage->command("clear")=="OK"&&garage->load(*bytes)&&garage->design()==original,"track settings roundtrip");
        check(garage->command("play")=="OK PLAY"&&garage->vehicle().tracked()&&!garage->match(),"tracked sandbox");
        auto frame=garage->advance(std::chrono::milliseconds(25),{0,1,false},true);
        check(frame&&frame->replay_scene&&!frame->replay_scene->track_links.empty(),"sandbox belts");
        check(garage->command("edit")=="OK EDIT"&&garage->command("preset","rover")=="OK"&&
              garage->command("play")=="OK PLAY"&&!garage->vehicle().tracked(),"ordinary steering restored");
        auto next=garage->advance(std::chrono::milliseconds(25),{},true);
        check(next&&next->replay_scene&&next->replay_scene->track_links.empty(),"no stale belt geometry");
    }
    // Every rotated catalog footprint must meet the chosen face at
    // exactly one cell distance, without any footprint crossing it.
    for(const auto& spec:cv::domain::specs)for(unsigned orientation=0;orientation<24;++orientation)for(const auto normal:cv::vehicle::axes){
        const cv::domain::Cell face{0,8,0};
        const auto anchor=e::face_anchor(spec,face,normal,orientation);
        const auto cells=cv::domain::footprint(spec,anchor,orientation);
        check(!cells.empty(),"face snap footprint");
        int closest=1000;
        for(const auto cell:cells)closest=std::min(closest,cv::vehicle::dot({cell.x-face.x,cell.y-face.y,cell.z-face.z},normal));
        check(closest==1,"rotated footprint must touch without crossing face");
    }
    cv::career::ResultMailbox mailbox;
    check(mailbox.pending().empty()&&!mailbox.ack("1"),"empty result mailbox");
    check(mailbox.observe("Finish the match first").empty(),"nonterminal ignored");
    const auto first=mailbox.observe("MATCH RESULT\nWIN\t120\t1\t1\t0");
    check(first.starts_with("RUN_RESULT1\n1\tMATCH\t")&&mailbox.observe("MATCH RESULT\nLOSS\t240\t2\t1\t0")==first,"one immutable result per run");
    check(mailbox.ack("1")&&mailbox.pending().empty()&&mailbox.observe("MATCH RESULT\nWIN\t120\t1\t1\t0")==first,"view acknowledged result");
    mailbox.new_run();
    const auto next=mailbox.observe("MATCH RESULT\nWIN\t120\t1\t1\t0");
    check(next.starts_with("RUN_RESULT1\n2\tMATCH\t")&&next!=first,"identical result in new run");
    mailbox.new_run();
    check(mailbox.observe("CAREER RECORD\nTRAINING\tSUCCESS\t120\t0\t1\t1\t1").starts_with("RUN_RESULT1\n3\tOBJECTIVE\t"),"separate objective slot");
    check(mailbox.pending().find("2\tMATCH\t")!=std::string::npos&&mailbox.pending().find("3\tOBJECTIVE\t")!=std::string::npos,"pending survives transition");
    check(mailbox.ack("2")&&!mailbox.ack("4")&&mailbox.pending().find("3\tOBJECTIVE\t")!=std::string::npos,"ordered acknowledgment");
    auto w=e::Workbench::create();check(bool(w),"workbench");
    check(w->editor_ui_state()==0,"no editor controls while driving");
    check((w->game_ui_flags()&e::Workbench::hud_driving)&&!(w->game_ui_flags()&(e::Workbench::hud_lan|e::Workbench::hud_fleet|e::Workbench::hud_pulse)),"default rover HUD capabilities");
    const auto initial=w->design();
    auto f=w->advance(16666667ns,{});check(f&&f->ticks==2,"play ticks");
    check(w->command("wheel_diagnostics").starts_with("WHEEL DIAGNOSTICS\n"),"local wheel diagnostics");
    check(w->command("equipment_ui").starts_with("EQUIPMENT_UI1\nlocal\t7\n"),"local equipment context");
    check(w->command("equipment_ui_apply","local\twheel_details\t").starts_with("WHEEL DETAILS\n"),"context checked auxiliary route");
    check(w->command("equipment_ui_apply","convoy:2\twheel_details\t")=="Equipment selection changed","stale vehicle context");
    check(w->command("equipment_ui_apply","local\tedit\t")=="Invalid equipment action","reject unrelated command");
    check(w->command("equipment_ui_apply","local\twinch_in\t99999999")=="Equipment selection changed","reject missing module");
    check(e::Workbench::equipment_ui_allowed("pulse turret","weapon_left")&&!e::Workbench::equipment_ui_allowed("pulse","weapon_left"),"module action capability");
    const auto wheel_details=w->command("wheel_details");
    check(wheel_details.starts_with("WHEEL DETAILS\n")&&std::count(wheel_details.begin(),wheel_details.end(),'\n')==static_cast<std::ptrdiff_t>(w->vehicle().wheels().size()),"one diagnostic row per wheel");
    check(std::count(wheel_details.begin(),wheel_details.end(),'\t')==
        static_cast<std::ptrdiff_t>(14*w->vehicle().wheels().size()),"wheel diagnostic contains dynamic support and side contact");
    check(w->command("edit")=="OK EDIT"&&w->editing(),"enter editor");
    check(w->command("shared_ui")=="SHARED_UI1\n0\t0\t0\t0\t0\t0\t0\t0\t0\n","private workspace has no shared role");
    check(w->command("equipment_ui_apply","local\tshift_up\t")=="Equipment selection changed","equipment unavailable in editor");
    check((w->editor_ui_state()&e::Workbench::ui_edit)&&!(w->editor_ui_state()&(e::Workbench::ui_map|e::Workbench::ui_preview|e::Workbench::ui_selection)),"private editor capabilities");
    check(w->command("wheel_diagnostics")=="Local vehicle required","wheel diagnostics requires active local simulation");
    check(w->command("wheel_details")=="Local vehicle required","wheel details requires active local simulation");
    const auto pose=w->vehicle().body().pose().center;
    f=w->advance(1s,{1,1,false});check(f&&f->ticks==0&&norm(w->vehicle().body().pose().center-pose)<1e-10,"simulation paused");
    auto ray=e::screen_ray(w->camera(),0.5,0.5,2);
    check(ray&&norm(cross(ray->direction,w->camera().target-ray->origin))<1e-7,"center ray");
    check(!e::screen_ray(w->camera(),-0.1,0.5,2),"invalid ray");
    check(w->command("placement_get")=="PLACEMENT\n0\t0","initial placement");
    check(w->command("placement_set","[23,16]")=="OK"&&w->command("placement_get")=="PLACEMENT\n23\t16","direct bounded placement");
    check(w->command("rotate")=="Placement orientation 0"&&w->command("rotate_back")=="Placement orientation 23","rotation wrap");
    for(const auto* bad:{"[24,0]","[0,17]","[-1,0]","[1,2.5]","[1]","{}"})check(w->command("placement_set",bad)=="Invalid placement settings"&&w->command("placement_get")=="PLACEMENT\n23\t16","invalid placement preserves state");
    check(w->command("placement_set","[0,0]")=="OK"&&w->design()==initial,"placement settings do not mutate draft");
    const auto placementBefore=w->command("placement_ui");
    check(placementBefore.starts_with("PLACEMENT_UI1\n0\t0\t1\t0\t0\t"),"structured placement snapshot");
    for(const auto* bad:{"[24,0,1,0,0,0,0,0,0]","[0,17,1,0,0,0,0,0,0]","[0,0,2,0,0,0,0,0,0]","[0,0,1,0,0,0,0,-1,0]","[0,0,1,0,0,1,17,0,0]","[]","{}"})
        check(w->command("placement_apply",bad)=="Invalid placement settings"&&w->command("placement_ui")==placementBefore&&w->design()==initial,"combined settings invalid atomic");
    check(w->command("placement_apply","[23,16,0,1,1,0,0,0,0]")=="OK"&&w->command("placement_ui").starts_with("PLACEMENT_UI1\n23\t16\t0\t1\t1\t")&&w->design()==initial,"combined flags");
    check(w->command("placement_apply","[0,0,1,0,0,0,0,0,0]")=="OK"&&w->command("placement_ui")==placementBefore,"restore combined defaults");
    check(w->command("group_select_all").starts_with("Selected group: "),"select entire design");
    check(w->command("editor_inspect").starts_with("INSPECTOR1\nGROUP\t0\t"),"group inspector");
    for(const auto* bad:{"[3,1,0,0,0]","[1,0,0,0,0]","[1,1,17,0,0]","[1,1,0,-1,0]","[]","{}"})check(w->command("group_rotate",bad)=="Invalid group rotation"&&w->design()==initial,"rotation rejects invalid input");
    check(w->command("group_clear")=="No selection"&&w->design()==initial,"clear group leaves design intact");
    check(w->command("clear")=="OK"&&w->design().blocks.parts.empty(),"clear");
    check(w->editor_ui_state()&e::Workbench::ui_undo,"undo capability after mutation");
    check(w->command("play")!="OK PLAY"&&w->editing(),"invalid play preserves editor");
    check(w->command("part","block")=="Place block","tool");
    check(w->command("placement_preview")=="Precision placement ON","precision mode");
    const auto empty=w->design();
    check(w->command("placement_apply","[0,0,1,0,1,1,0,0,0]")=="Preview ready; choose PLACE"&&w->design()==empty,"combined exact preview only");
    check(w->command("placement_ui")=="PLACEMENT_UI1\n0\t0\t1\t0\t1\t1\t1\t0\t0\t0","preview coordinates snapshot");
    check(w->command("placement_apply","[0,0,1,0,1,0,0,0,0]")=="OK"&&(w->editor_ui_state()&e::Workbench::ui_preview),"unchanged settings preserve preview");
    check(w->command("placement_apply","[1,0,1,0,1,0,0,0,0]")=="OK"&&w->command("placement_confirm")=="No placement preview"&&w->design()==empty,"changed settings invalidate preview");
    check(w->command("placement_apply","[0,0,1,0,1,0,0,0,0]")=="OK","restore precision orientation");
    check(w->tap(0.5,0.5,2)=="Preview ready; choose PLACE"&&w->design()==empty,"touch preview is read only");
    check((w->editor_ui_state()&(e::Workbench::ui_preview|e::Workbench::ui_valid))==(e::Workbench::ui_preview|e::Workbench::ui_valid),"valid pending placement");
    check(bool(w->advance(0ns,{})),"render outline");
    check(w->command("placement_cancel")=="Placement preview cleared"&&w->command("placement_confirm")=="No placement preview"&&w->design()==empty,"cancel preview");
    check(!(w->editor_ui_state()&e::Workbench::ui_preview),"cancel hides placement buttons");
    check(w->command("placement_at","[0,0,0]")=="Preview ready; choose PLACE"&&w->design()==empty,"exact coordinate preview");
    check(w->command("placement_at","[17,0,0]")=="Invalid placement coordinates"&&w->command("placement_confirm")=="No placement preview"&&w->design()==empty,"invalid request invalidates earlier valid preview");
    check(w->command("placement_at","[0,0,0]")=="Preview ready; choose PLACE"&&w->tap(-1,0.5,2)=="Invalid touch"&&w->command("placement_confirm")=="No placement preview"&&w->design()==empty,"invalid touch cannot confirm old preview");
    check(w->command("placement_at","[0,0,0]")=="Preview ready; choose PLACE","restage after invalid request");
    check(w->command("rotate")=="Placement orientation 1"&&w->command("placement_confirm")=="No placement preview","rotate clears stale preview");
    check(w->command("placement_set","[0,0]")=="OK","reset placement orientation");
    check(w->command("placement_at","[0,0,0]")=="Preview ready; choose PLACE"&&w->command("placement_confirm")=="OK"&&w->design().blocks.parts.size()==1,"commit exact placement");
    const auto occupied=w->design();
    check(w->command("placement_at","[0,0,0]").starts_with("Placement rejected: ")&&w->command("placement_confirm")!="OK"&&w->design()==occupied,"occupied preview and confirmation rejected");
    check((w->editor_ui_state()&e::Workbench::ui_preview)&&!(w->editor_ui_state()&e::Workbench::ui_valid),"invalid preview cannot confirm");
    check(bool(w->advance(0ns,{})),"render invalid outline");
    check(w->command("placement_at","[17,0,0]")=="Invalid placement coordinates"&&w->design()==occupied,"reject coordinates outside grid");
    check(w->command("placement_preview")=="Precision placement OFF","restore immediate placement");
    check(w->command("design_check")=="Exactly one cab required","specific admission failure");
    const auto elementId=w->design().blocks.parts.front().id;
    const auto idText=std::to_string(elementId);
    check(w->command("element_list").starts_with("ELEMENT LIST\n0\t"+idText+"\t"),"element listing");
    check(w->command("element_select","[0,"+idText+"]")=="Selected #"+idText,"exact ID selection");
    const auto singleGroup="[[0,"+idText+"]]";
    check(w->command("group_list").starts_with("ELEMENT GROUP1\n0:"+idText+"\n0\t"+idText+"\t"),"group snapshot includes single selection");
    check(w->command("group_set",singleGroup)=="Selected group: 1"&&w->design()==occupied,"group set read only");
    check(w->command("editor_inspect").starts_with("INSPECTOR1\nGROUP\t0\t1\t"),"group inspector selected");
    check(w->command("group_set","[[0,"+idText+"],[0,100000000]]")=="Selection changed; refresh elements","missing group member rejected");
    check(w->command("group_set","[[0,"+idText+"],[0,"+idText+"]]")=="Invalid group selection","duplicate group member rejected");
    check(w->command("group_set","[[4,1]]")=="Invalid group selection"&&w->command("group_list").starts_with("ELEMENT GROUP1\n0:"+idText+"\n"),"failed group set atomic");
    check(w->command("group_set","[]")=="Selected group: 0"&&w->design()==occupied,"empty group clears selection");
    check(w->command("element_select","[0,"+idText+"]")=="Selected #"+idText,"restore single selection");
    const auto groupPreviewBefore=w->save();
    check(w->command("group_move_preview","[2,1,0]")=="Group preview ready; confirm to apply"&&w->save()==groupPreviewBefore,"staged move is read only");
    check((w->editor_ui_state()&(e::Workbench::ui_preview|e::Workbench::ui_valid|e::Workbench::ui_group_preview))==(e::Workbench::ui_preview|e::Workbench::ui_valid|e::Workbench::ui_group_preview),"group preview flags");
    check(bool(w->advance(0ns,{})),"render group preview");
    check(w->command("play")=="Confirm or cancel group preview first"&&w->command("undo")=="Confirm or cancel group preview first"&&w->tap(0.5,0.5,1)=="Confirm or cancel group preview first","pending group protects original");
    check(w->command("placement_cancel")=="Placement preview cleared"&&w->save()==groupPreviewBefore,"cancel group");
    check(w->command("group_copy_preview","[2,1,0]")=="Group preview ready; confirm to apply"&&w->design()==occupied,"copy preview");
    check(w->command("group_copy_preview","[0,0,0]").starts_with("Group preview rejected: ")&&w->command("placement_confirm")=="No placement preview","invalid superseding copy");
    check(w->command("group_copy_preview","[2,1,0]")=="Group preview ready; confirm to apply"&&w->command("placement_confirm")=="Group transform applied"&&w->design().blocks.parts.size()==2,"confirm copy once");
    const auto groupCopied=w->design();
    check(w->command("placement_confirm")=="No placement preview"&&w->command("undo")=="OK"&&w->design()==occupied,"copy atomic undo");
    check(w->command("redo")=="OK"&&w->design()==groupCopied&&w->command("undo")=="OK"&&w->design()==occupied,"copy redo");
    check(w->command("element_select","[0,"+idText+"]")=="Selected #"+idText,"select for rotate preview");
    check(w->command("group_rotate_preview","[1,1,0,0,0]")=="Group preview ready; confirm to apply"&&w->design()==occupied,"rotate preview");
    check(w->command("placement_confirm")=="Group transform applied"&&w->design().blocks.parts.front().yaw!=0,"confirm rotate");
    check(w->command("undo")=="OK"&&w->design()==occupied,"rotate undo");
    check(w->command("element_select","[0,"+idText+"]")=="Selected #"+idText,"select for move preview");
    check(w->command("group_move_preview","[2,1,0]")=="Group preview ready; confirm to apply"&&w->command("placement_confirm")=="Group transform applied"&&w->design().blocks.parts.front().anchor==cv::domain::Cell{2,1,0},"confirm move");
    check(w->command("undo")=="OK"&&w->design()==occupied,"move preview undo");
    check(w->command("element_select","[0,"+idText+"]")=="Selected #"+idText,"restore single selection after preview tests");
    check(w->command("erase_preview")=="GROUP ERASE1\t1\t0\t0\t0\t0"&&w->design()==occupied,"erase preview counts and original");
    check((w->editor_ui_state()&(e::Workbench::ui_erase_preview|e::Workbench::ui_group_preview|e::Workbench::ui_valid))==(e::Workbench::ui_erase_preview|e::Workbench::ui_group_preview|e::Workbench::ui_valid),"erase preview flags");
    check(bool(w->advance(0ns,{})),"render removal highlight");
    check(w->command("erase")=="Confirm or cancel group preview first"&&w->design()==occupied,"no immediate deletion during preview");
    check(w->command("placement_cancel")=="Placement preview cleared"&&w->design()==occupied,"cancel erase");
    check(w->command("erase_preview")=="GROUP ERASE1\t1\t0\t0\t0\t0"&&w->command("placement_confirm")=="Selection deleted"&&w->design().blocks.parts.empty(),"confirmed erase");
    check(w->command("placement_confirm")=="No placement preview"&&w->command("undo")=="OK"&&w->design()==occupied,"erase single undo");
    check(w->command("redo")=="OK"&&w->design().blocks.parts.empty()&&w->command("undo")=="OK"&&w->design()==occupied,"erase redo");
    check(w->command("erase_preview")=="Select an element first","no selection erase");
    check(w->command("element_select","[0,"+idText+"]")=="Selected #"+idText,"restore selection after erase");
    check(w->command("paint_ui")=="PAINT UI1\t0\t"+idText+":0","paint snapshot");
    check(w->command("paint_checked","[2,\""+idText+":0\"]")=="OK"&&cv::domain::paint_index(w->design().blocks.parts.front().settings)==2,"paint checked apply");
    const auto painted=w->design();
    check(w->command("paint_checked","[3,\""+idText+":0\"]")=="Selection changed"&&w->design()==painted,"stale paint rejected");
    check(w->command("undo")=="OK"&&w->design()==occupied,"paint undo");
    check(w->command("element_select","[0,"+idText+"]")=="Selected #"+idText,"restore selection after paint");
    const auto oldCamera=w->camera();
    w->camera().target={30,10,20};w->camera().distance=45;
    check(w->command("element_locate","[0,"+idText+"]")=="Selected #"+idText&&w->design()==occupied,"locate without design mutation");
    check(w->camera().distance==12&&std::abs(w->camera().target.x)<2&&std::abs(w->camera().target.z)<2,"focus selected part");
    const auto focused=w->camera().target;
    check(w->command("element_locate","[0,100000000]")=="Missing element"&&w->camera().target.x==focused.x&&w->camera().target.z==focused.z,"invalid locate keeps camera");
    w->camera()=oldCamera;
    const auto inspector=w->command("editor_inspect");
    check(inspector.starts_with("INSPECTOR1\nPART\t"+idText+"\t1\t1\t")&&inspector.find("\nMass (kg)\t")!=std::string::npos,"block inspector exposes position but no unsupported logic or tuning");
    check(w->command("beam_profile_checked","[1,0,1]")=="Selection changed","beam inspector rejects stale selection");
    check((w->editor_ui_state()&(e::Workbench::ui_selection|e::Workbench::ui_part))==(e::Workbench::ui_selection|e::Workbench::ui_part),"part inspector capability");
    check(w->command("element_position")=="ELEMENT POSITION\n0\t"+idText+"\t0\t0\t0\t0","exact current position");
    const auto move="[0,"+idText+",0,0,0,0,2,1,0,1]";
    check(w->command("element_move",move)=="OK"&&w->design().blocks.parts.front().anchor==cv::domain::Cell{2,1,0}&&w->design().blocks.parts.front().yaw==1,"move existing part");
    check(w->command("element_move",move)=="Selection changed; reopen position","stale coordinate dialog rejected");
    check(w->command("undo")=="OK"&&w->design()==occupied,"position undo");
    check((w->editor_ui_state()&e::Workbench::ui_redo)&&!(w->editor_ui_state()&e::Workbench::ui_selection),"undo clears selection and enables redo");
    check(w->command("undo")=="OK"&&w->design().blocks.parts.empty(),"undo placement");
    check(w->command("undo")=="OK"&&w->design()==initial,"restore demo");
    check(w->command("design_check")=="OK","original design admission");
    {
        const auto report=w->command("design_stats");
        check(report.starts_with("DESIGN STATS\nAdmission: OK\n")&&report.find("Nominal drive force per mass (N/kg): ")!=std::string::npos&&report.find("Support warning: ")!=std::string::npos,"engineering report includes admission and static estimates");
        const auto before=w->design();const auto ui=w->editor_ui_state();
        const auto reference=w->save();check(bool(reference),"comparison source");
        const auto same=w->command("design_compare",*reference);
        check(same.starts_with("DESIGN COMPARE1\n")&&same.find("Mass (kg): ")!=std::string::npos&&same.find("(0.00)")!=std::string::npos,"identical comparison");
        const auto compact=cv::engineering::preset("compact");check(bool(compact),"different comparison fixture");
        const auto compact_json=cv::frame::encode_json(*compact);check(bool(compact_json),"comparison fixture encoding");
        const auto different=w->command("design_compare",*compact_json);
        check(different.starts_with("DESIGN COMPARE1\n")&&different.find("Wheels: 4.00 -> 6.00 (+2.00)")!=std::string::npos,"signed delta direction");
        const auto reversed=e::compare_designs(w->design(),*compact);
        check(reversed.find("Wheels: 6.00 -> 4.00 (-2.00)")!=std::string::npos,"signed negative count delta");
        check(same.find("Powered radiators: 0.00 -> 0.00 (0.00)")!=std::string::npos,"zero radiator count comparison");
        check(w->command("design_compare","invalid")=="Invalid blueprint"&&w->command("design_compare",std::string(256*1024+1,' '))=="Invalid blueprint","invalid comparison rejected");
        check(w->design()==before&&w->editor_ui_state()==ui&&w->save()==reference,"comparison read only");
        for(const auto key:{"rover","tow","carrier","crane","pulse_rover","orb_rover","armed_tow","compact","offroad","electric","heavy_hauler","patrol_rover"}){
            const auto preview=w->command("preset_inspect",key);
            check(preview.starts_with(std::string("TEMPLATE STATS\n")+key+"\nAdmission: OK\n")&&preview.find("Mass: ")!=std::string::npos,"validated template preview");
        }
        check(w->command("preset_inspect","invalid")=="Unknown or invalid preset"&&w->design()==before&&w->editor_ui_state()==ui,"template preview is read only");
    }
    {
        const auto before=w->design();const auto ui=w->editor_ui_state();
        const auto plain=w->advance(0ns,{});
        check(plain&&w->command("engineering_overlay","invalid")=="Invalid engineering overlay command","overlay payload validation");
        check(w->command("engineering_overlay")=="Engineering overlay ON","enable engineering overlay");
        const auto marked=w->advance(0ns,{});
        check(marked&&marked->batches.boxes.size()>plain->batches.boxes.size()&&marked->batches.cylinders==plain->batches.cylinders,"overlay adds only box markers");
        check(std::equal(plain->batches.boxes.begin(),plain->batches.boxes.end(),marked->batches.boxes.begin()),"overlay preserves original geometry");
        check(w->design()==before&&w->editor_ui_state()==ui,"overlay is view-only");
        check(w->command("engineering_overlay")=="Engineering overlay OFF","disable engineering overlay");
        const auto restored=w->advance(0ns,{});
        check(restored&&restored->batches.boxes==plain->batches.boxes,"overlay removal restores original rendering");
        check(w->command("engineering_overlay")=="Engineering overlay ON"&&w->command("clear")=="OK","empty overlay fixture");
        const auto empty=w->advance(0ns,{});
        check(empty&&w->command("engineering_overlay")=="Engineering overlay OFF","empty design overlay safe");
        const auto empty_plain=w->advance(0ns,{});
        check(empty_plain&&empty_plain->batches.boxes==empty->batches.boxes,"empty design has no markers");
        check(w->command("undo")=="OK"&&w->design()==before,"overlay never adds history");
    }
    {
        auto trial=e::Workbench::create();check(bool(trial)&&trial->command("edit")=="OK EDIT","trial garage");
        check(trial->command("preset","compact")=="OK"&&trial->command("map_delivery")=="Engineering mission selected","trial fixture");
        const auto draft=trial->save();const auto history=trial->editor_ui_state();const auto map=trial->command("map_export");
        check(trial->command("draft_trial_result")=="No draft test result","no previous trial");
        check(trial->command("draft_trial_start","bad")=="Open the private vehicle editor without pending previews","invalid trial payload");
        check(trial->command("draft_trial_start")=="OK PLAY"&&trial->draft_trial_active()&&(trial->game_ui_flags()&e::Workbench::hud_draft_trial)&&!trial->mission(),"isolated trial yard");
        check(trial->command("mission_record")=="No completed objective to record","no career credit");
        for(int i=0;i<120;++i)check(bool(trial->advance(8333334ns,{0.4,0,false})),"trial tick");
        const auto report=trial->command("draft_trial_result");
        check(report.starts_with("DRAFT TRIAL1\n")&&report.find("Physics ticks: 120")!=std::string::npos,"trial metrics");
        check(trial->command("edit")=="OK EDIT"&&!trial->draft_trial_active()&&trial->save()==draft&&trial->editor_ui_state()==history,"return preserves draft and history");
        check(trial->command("draft_trial_result")==report&&trial->command("map_export")==map,"result and selected map preserved");
        check(trial->command("draft_trial_archive")=="DRAFT ARCHIVE1\n1\n"+report,"archive completed exact draft");
        check(trial->command("preset","rover")=="OK"&&trial->command("draft_trial_result").find("Current draft differs from tested construction")!=std::string::npos,"stale result warning");
        check(trial->command("draft_trial_archive")=="Draft test archive unavailable","archive refuses changed design");
        check(trial->command("undo")=="OK"&&trial->command("draft_trial_result")==report,"matching draft restores result context");
        check(trial->command("draft_trial_archive")=="DRAFT ARCHIVE1\n1\n"+report,"archive restored after undo");
        check(trial->command("draft_trial_start")=="OK PLAY"&&trial->command("draft_trial_result").find("Physics ticks: 0")!=std::string::npos,"new trial resets counters");
        check(trial->command("edit")=="OK EDIT"&&trial->command("play")=="OK PLAY"&&trial->mission()&&!trial->draft_trial_active(),"ordinary run still uses selected map");
    }
    {
        auto trial=e::Workbench::create();check(bool(trial)&&trial->command("edit")=="OK EDIT","standard trial garage");
        check(trial->command("preset","electric")=="OK","electric standard fixture");
        const auto draft=trial->save();
        check(trial->command("draft_trial_start","standard_v1")=="OK PLAY"&&trial->automatic_draft_trial(),"standard profile");
        check(trial->command("logic_manual","[1,1]")=="Standard drive controls are automatic","manual equipment blocked");
        for(int i=0;i<720;++i)check(bool(trial->advance(8333334ns,{-1,-1,true})),"standard tick");
        const auto result=trial->command("draft_trial_result");
        check(result.find("Horizontal path (m): ")!=std::string::npos&&result.find("One-second brake path (m): ")!=std::string::npos&&result.find("Peak turn tilt (deg): ")!=std::string::npos,"standard motion report");
        check(result.find("Physics ticks: 720")!=std::string::npos&&result.find("Standard drive v1 complete")!=std::string::npos,"standard completion");
        auto frozen=trial->advance(1s,{1,1,false});check(frozen&&frozen->ticks==0&&trial->command("draft_trial_result")==result,"standard stops at exact tick");
        check(trial->command("edit")=="OK EDIT"&&trial->save()==draft&&trial->command("draft_trial_archive").starts_with("DRAFT ARCHIVE1\n"),"completed standard archive");
        check(trial->command("draft_trial_start","standard_v1")=="OK PLAY","repeat standard");
        for(int i=0;i<180;++i)check(bool(trial->advance(33333334ns,{1,1,false})),"standard alternate frame cadence");
        check(trial->command("draft_trial_result")==result,"same inputs regardless of frame grouping and user controls");
        check(result.find("Test surface: Asphalt")!=std::string::npos,"standard asphalt identity");
        check(trial->command("edit")=="OK EDIT","return from standard");
        for(const auto key:{"standard_v1_grass","standard_v1_gravel","standard_v1_mud","standard_v1_ice"}){
            const auto surface=cv::play::DraftTrial::standard_surface(key);
            check(bool(surface)&&trial->command("draft_trial_start",key)=="OK PLAY","surface profile");
            check(trial->ground().sample({0,0,0}).surface==*surface&&trial->ground().sample({1000,0,1000}).surface==*surface,"uniform physical surface");
            for(int i=0;i<180;++i)check(bool(trial->advance(33333334ns,{})),"surface standard ticks");
            const auto measured=trial->command("draft_trial_result");
            check(measured.find(std::string("Test surface: ")+cv::play::DraftTrial::surface_name(*surface))!=std::string::npos&&measured.find("Standard drive v1 complete")!=std::string::npos,"surface result");
            check(trial->command("edit")=="OK EDIT"&&trial->save()==draft&&trial->command("draft_trial_archive").starts_with("DRAFT ARCHIVE1\n"),"surface archive");
        }
        check(trial->command("draft_trial_start","standard_v1_unknown")!="OK PLAY","invalid surface");
        check(trial->command("draft_trial_start","standard_v1")=="OK PLAY","restart standard");
        check(bool(trial->advance(8333334ns,{}))&&trial->command("edit")=="OK EDIT"&&trial->command("draft_trial_archive")=="Draft test archive unavailable","incomplete standard not archived");
    }
    {
        cv::play::DraftTrial trial;
        trial.ticks=120;trial.observe_motion({0,0,0},{3,8,4},{0,0,0},{3,0,4},{0,1,0});
        check(std::abs(trial.path-5)<1e-8&&trial.accel_start_speed==0&&trial.accel_end_speed==5,"planar acceleration samples");
        trial.ticks=480;trial.observe_motion({3,8,4},{3,10,4},{},{},{1,0,0});
        check(std::abs(trial.peak_turn_tilt-90)<1e-8,"turn inclination ignores heading");
        trial.ticks=600;trial.observe_motion({3,10,4},{6,20,8},{3,0,4},{0,0,2},{0,1,0});
        check(std::abs(trial.brake_path-5)<1e-8&&trial.brake_start_speed==5&&trial.brake_end_speed==2&&std::abs(trial.path-10)<1e-8,"brake phase path and speeds");
    }
    // Map capability checks use a separate fixture: map_exit deliberately
    // retains the chosen map, which would change the later default-drive test.
    {
        auto map_ui=e::Workbench::create();check(bool(map_ui),"map UI fixture");
        check(map_ui->command("edit")=="OK EDIT","map fixture editor");
        check(map_ui->command("map_edit")=="OK MAP"&&(map_ui->editor_ui_state()&e::Workbench::ui_map),"map context");
        check(map_ui->command("map_new")=="New flat map"&&(map_ui->editor_ui_state()&e::Workbench::ui_undo),"map history capability");
        check(map_ui->command("undo")=="OK"&&(map_ui->editor_ui_state()&e::Workbench::ui_redo),"map redo capability");
        check(map_ui->command("map_exit")=="OK EDIT"&&!(map_ui->editor_ui_state()&e::Workbench::ui_map),"return vehicle context");
    }
    const auto bytes=w->save();check(bool(bytes),"save");
    check(!w->load("invalid")&&w->design()==initial,"invalid import");
    check(w->command("clear")=="OK"&&w->load(*bytes)&&w->design()==initial,"load");
    check(w->game_ui_flags()==0,"no driving capabilities in editor");
    check(w->command("play")=="OK PLAY"&&!w->editing()&&w->vehicle().world().body_count()==5,"fresh test drive");
    check(w->command("clear")=="Open EDIT first","cannot edit running session");
    for(const auto name:{"sprint","slalom","endurance"}){
        auto map=cv::engineering::race_trial(name);
        check(map&&cv::maps::valid(*map)&&map->goals.size()>=3,"valid time trial");
        const auto key=cv::engineering::career_map_id(*map);
        check(key.starts_with(std::string("race_")+name+"_"),"official race identity");
        auto bytes=cv::maps::encode(*map);cv::maps::Definition decoded;
        check(bytes&&cv::maps::decode(*bytes,decoded)&&cv::engineering::career_map_id(decoded)==key,"roundtrip map identity");
        auto modified=*map;modified.time_limit+=1;
        check(cv::engineering::career_map_id(modified).starts_with("custom_")&&cv::engineering::career_map_id(modified)!=key,"changed race not official");
        auto run=cv::play::Session::from_map(*map,initial);
        check(bool(run)&&run->mission()&&run->mission()->total()==map->goals.size(),"time trial admission");
        for(int i=0;i<60;++i)check(bool(run->advance(8333334ns,{})),"time trial physics");
        check(run->mission()->completed()==0,"no stationary gate credit");
    }
    check(!cv::engineering::race_trial("unknown"),"unknown race rejected");
    check(w->command("edit")=="OK EDIT","editor for race");
    check(w->command("map_race_trial","sprint")=="Time trial selected; choose PLAY","race selection");
    check(w->command("play")=="OK PLAY","race play");
    check((w->game_ui_flags()&e::Workbench::hud_mission)&&!(w->game_ui_flags()&e::Workbench::hud_training),"race mission HUD");
    check(w->command("mission_record")=="No completed objective to record","no premature record");
    check(w->command("edit")=="OK EDIT","return from race");
    for(const auto name:{"hill_haul","recovery","bridge_freight","high_transfer"}){
        auto map=cv::engineering::contract(name);
        check(map&&cv::maps::valid(*map),"valid combined contract");
        auto bytes2=cv::maps::encode(*map);cv::maps::Definition decoded2;
        check(bytes2&&cv::maps::decode(*bytes2,decoded2)&&cv::maps::encode(decoded2)==bytes2,"combined map roundtrip");
        check(cv::engineering::career_map_id(*map).starts_with(std::string(name)+"_"),"combined map identity");
        check(map->goals.size()>=4&&map->rules.min_block_integrity>0,"combined contract constraints");
        const auto attached=std::count_if(map->goals.begin(),map->goals.end(),[](const auto& g){return g.condition==cv::maps::CargoCondition::attached;});
        const auto released=std::count_if(map->goals.begin(),map->goals.end(),[](const auto& g){return g.condition==cv::maps::CargoCondition::released;});
        check(attached>=2&&released>=1,"cargo stages");
        auto draft=cv::engineering::preset(std::string_view(name)=="high_transfer"?"crane":"tow");
        check(draft&&cv::maps::admission(*map,*draft).empty(),"reference draft admission");
        auto run=cv::play::Session::from_map(*map,*draft);
        check(run&&run->mission()&&run->mission()->freight(),"combined freight instantiation");
        for(int i=0;i<24;++i)check(bool(run->advance(8333334ns,{})),"combined physics");
        check(run->mission()->result()==cv::maps::Result::running,"no premature outcome");
        check(w->command("map_contract",name)=="Official contract selected; choose PLAY","select combined contract");
        auto briefing=w->command("map_briefing");
        check(briefing.starts_with("MAP BRIEFING\n")&&briefing.ends_with("\nOK"),"briefing from actual map and admission");
        auto invalid=*map;invalid.goals[0].body=999999;
        check(!cv::maps::valid(invalid),"invalid goal body rejected");
    }
    {
        auto fixture=e::Workbench::create();check(bool(fixture),"expedition briefing fixture");
        check(fixture->command("edit")=="OK EDIT","expedition briefing editor");
        const auto draft=fixture->design();const auto before=fixture->save();
        for(const auto& recipe:cv::engineering::career_recipes){
            const auto identity=cv::engineering::career_identity(cv::engineering::career_recipe_label(recipe),123);
            const auto advice=cv::engineering::expedition_advice(identity);
            if(advice.preset.empty())continue;
            const auto map=cv::engineering::career_recipe_map(recipe);
            const auto vehicle=cv::engineering::preset(advice.preset);
            check(map&&vehicle&&cv::maps::admission(*map,*vehicle).empty()&&!advice.hint.empty(),"recommended valid vehicle");
            const auto command=recipe.kind==cv::engineering::CareerRecipeKind::race?"map_race_trial":"map_contract";
            const auto selected=fixture->command(command,recipe.key);
            check(selected=="Official contract selected; choose PLAY"||selected=="Time trial selected; choose PLAY","recommendation map selection");
            const auto briefing=fixture->command("map_briefing");
            check(briefing.starts_with("MAP BRIEFING\n")&&briefing.find("\t"+std::string(advice.preset)+"\t"+std::string(advice.hint)+"\n")!=std::string::npos,"official advice in briefing");
            check(fixture->command("map_briefing")==briefing&&fixture->design()==draft&&fixture->save()==before,"briefing and advice read only");
            check(fixture->command("preset_inspect",advice.preset).starts_with("TEMPLATE STATS\n")&&fixture->design()==draft,"recommended preview read only");
        }
        auto map=cv::engineering::contract("forest_patrol");check(bool(map),"custom advice fixture");
        map->spawn.x+=1;
        const auto bytes=cv::maps::encode(*map);
        check(bytes&&fixture->command("map_import",*bytes)=="Map imported","modified map import");
        const auto custom=fixture->command("map_briefing");
        check(custom.find("\tpatrol_rover\t")==std::string::npos&&custom.find("targets.")==std::string::npos,"modified map does not inherit advice");
        check(fixture->command("map_demo")=="OK EDIT"&&fixture->command("map_briefing")=="Select or import a map first","advice cleared with map");
    }
    check(w->command("map_demo")=="OK EDIT"&&w->command("map_briefing")=="Select or import a map first","no stale briefing");
    std::cout<<"workbench checks passed\n";
}
