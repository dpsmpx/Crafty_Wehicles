#include "map_editor.h"
#include "engineering_presets.h"
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <vector>

namespace {
using namespace cv::maps;
using Clock=std::chrono::steady_clock;
void require(bool ok,const char* message){
    if(!ok){std::cerr<<message<<'\n';std::exit(1);}
}
struct Samples {
    std::vector<double> values;
    void add(Clock::time_point begin){
        values.push_back(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
    }
    void report(std::string_view map,const char* phase){
        std::sort(values.begin(),values.end());
        const auto percentile=[&](double p){
            return values[static_cast<std::size_t>(std::ceil(p*double(values.size())))-1];
        };
        std::cout<<"MAP_EDITOR_LOAD map="<<map<<" phase="<<phase<<" samples="<<values.size()
                 <<" p50_ms="<<percentile(0.5)<<" p95_ms="<<percentile(0.95)
                 <<" max_ms="<<values.back()<<'\n';
    }
};
void run(std::string_view name){
    const auto recipe=cv::engineering::contract(name);
    const unsigned dimension=name=="woodland_trail"?33u:65u;
    require(recipe&&recipe->terrain.nx==dimension&&recipe->terrain.nz==dimension,"map fixture dimension");
    Editor editor;require(editor.replace(*recipe),"initial map");
    const auto canonical=encode(*recipe);
    require(canonical.has_value(),"canonical map fixture");
    Samples encode_cold,save_warm,preview_cold,preview_warm,stage_copy,brush_noop,brush_edit,import_time,undo_redo,parse_time;
    cv::json::NumberWork number_work;
    PreviewCache cache;
    const auto& t=recipe->terrain;
    const Vec3 point{t.x+t.spacing*0.25,0,t.z+t.spacing*0.25};
    const auto material=t.materials.front();
    const auto other=material==Surface::grass?Surface::gravel:Surface::grass;
    const auto height=t.heights.front();
    std::size_t expected_instances=0;
    for(unsigned iteration=0;iteration<24;++iteration){
        auto begin=Clock::now();
        auto bytes=encode(editor.design());encode_cold.add(begin);
        require(bytes==canonical,"direct canonical bytes");
        begin=Clock::now();
        auto warm=editor.save();save_warm.add(begin);
        require(warm==canonical&&editor.save_builds()==1,"repeated export cache");
        begin=Clock::now();
        auto fresh=preview(editor.design());preview_cold.add(begin);
        if(iteration==0)expected_instances=fresh.scene.instances.size();
        require(expected_instances>0&&fresh.scene.instances.size()==expected_instances,"preview geometry stable");
        begin=Clock::now();
        const auto& reused=cache.get(editor);preview_warm.add(begin);
        require(reused.scene.instances.size()==expected_instances&&cache.builds()==1,"reused preview geometry");
        begin=Clock::now();
        Editor stage=editor;stage_copy.add(begin);
        require(stage.snapshot()==editor.snapshot(),"stage shares map");
        begin=Clock::now();
        const bool noop=stage.paint(point,material)||stage.height(point,height,0,true);brush_noop.add(begin);
        require(!noop&&stage.snapshot()==editor.snapshot(),"no-op brush isolation");
        begin=Clock::now();
        const bool edited=stage.paint(point,other);brush_edit.add(begin);
        require(edited&&stage.design().terrain.materials.front()==other&&stage.snapshot()!=editor.snapshot(),"changed brush");
        begin=Clock::now();
        const bool undone=stage.undo(),redone=stage.redo();undo_redo.add(begin);
        require(undone&&redone&&stage.design().terrain.materials.front()==other,"history round trip");
        cv::json::Value parsed;
        cv::json::NumberWork current_work;
        begin=Clock::now();
        const bool parsed_ok=cv::json::Parser(*canonical,&current_work).parse(parsed);parse_time.add(begin);
        require(parsed_ok&&parsed.as<cv::json::Value::Object>()&&current_work.exact_integers>0&&current_work.stream_creations<=1,"bounded numeric parse");
        if(iteration==0)number_work=current_work;
        else require(current_work.exact_integers==number_work.exact_integers&&current_work.stream_numbers==number_work.stream_numbers&&current_work.stream_creations==number_work.stream_creations,"deterministic parser work");
        Editor imported;
        begin=Clock::now();
        const bool accepted=imported.import(*canonical);import_time.add(begin);
        require(accepted&&imported.save()==canonical,"import parity");
    }
    require(editor.save()==canonical&&editor.save_builds()==1&&cache.builds()==1,"source unchanged");
    std::cout<<"MAP_EDITOR_LOAD map="<<name<<" bytes="<<canonical->size()<<" instances="<<expected_instances
             <<" height_samples="<<t.heights.size()<<" material_cells="<<t.materials.size()
             <<" plants="<<recipe->plants.size()<<" repeated_exports=24 lazy_encodes="<<editor.save_builds()
             <<" repeated_previews=24 preview_builds="<<cache.builds()<<'\n';
    encode_cold.report(name,"direct_encode");save_warm.report(name,"cached_export_including_first");
    preview_cold.report(name,"direct_preview");preview_warm.report(name,"cached_preview_including_first");
    stage_copy.report(name,"stage_copy");brush_noop.report(name,"noop_brush");
    brush_edit.report(name,"changed_brush");import_time.report(name,"import");undo_redo.report(name,"undo_redo");
    parse_time.report(name,"json_parse");
    std::cout<<"MAP_EDITOR_LOAD map="<<name<<" exact_integers="<<number_work.exact_integers
             <<" stream_numbers="<<number_work.stream_numbers<<" stream_creations="<<number_work.stream_creations<<'\n';
}
}
int main(){
    std::cout<<std::fixed<<std::setprecision(3);
    run("forest_course");
    run("woodland_trail");
}
