#pragma once
#include "render_links.h"
#include "render_camera.h"
#include <GLES3/gl3.h>
#include <string>
namespace cv::render {
// Caller owns the current GLES3 context and thread. Release before context
// destruction, or abandon after loss. Destructor never makes GL calls.
struct DrawStats {
    std::size_t draws{},instances{},triangles{},uploaded_bytes{},reused_bytes{},upload_batches{},reused_batches{};
    int render_width{},render_height{};
    bool scale_fallback{},post_fallback{},fxaa{},texture{};
    int brightness{100};
    unsigned post_draws{};
    bool base_shader{};
    int samples{};
    bool msaa_fallback{},single_sample_depth{};
    // Scene component counters exclude the separate terrain draw.
    std::size_t source_components{},box_lod_saved{},culled_components{},cylinder_lod_components{},merged_components_saved{};
    std::size_t terrain_chunks{},terrain_culled_chunks{},terrain_triangles{},terrain_culled_triangles{};
    std::size_t terrain_lod_chunks{},terrain_lod_saved{};
    std::size_t vegetation_chunks{},vegetation_culled_chunks{},vegetation_triangles{},vegetation_lod_saved{};
    std::size_t vegetation_draws{},vegetation_instances{},vegetation_shared_vertices{};
    std::size_t vegetation_batch_rebuilds{},vegetation_packed_records{};
};
class GlesRenderer {
    struct GpuMesh {
        GLuint vao{},vertices{},indices{},instances{},baked{};
        GLsizei count{};
        GLenum index_type{GL_UNSIGNED_INT};
        std::size_t capacity{};
        std::vector<PackedInstance> resident;
    };
    struct SceneProgram { GLuint program{}; GLint vp{-1},sampler{-1},baked{-1}; };
    SceneProgram variants_[3]{};
    GLuint base_program_{};
    GLint base_vp_{-1};
    GLuint composite_{},composite_vao_{},material_texture_{};
    GLint scene_sampler_{-1},scene_texel_{-1},fxaa_uniform_{-1},brightness_uniform_{-1};
    bool composite_failed_{},texture_failed_{};
    bool experimental_compound_{}; // candidate rejected by visual CI; default off
    bool ensure_composite();
    bool ensure_material_texture();
    bool present(int,int,int,int,bool,bool,int);
    GLuint target_{},color_{},depth_{};
    int target_width_{},target_height_{},failed_width_{},failed_height_{};
    GLuint msaa_target_{},msaa_color_{},msaa_depth_{};
    int msaa_width_{},msaa_height_{},msaa_samples_{},failed_msaa_width_{},failed_msaa_height_{},failed_msaa_samples_{};
    void release_msaa();
    bool ensure_msaa(int,int,int);
    bool ensure_target(int,int);
    bool ensure_target_depth();
    void release_target_depth();
    void release_target();
    GpuMesh boxes_,cylinders_,cylinders_low_,terrain_,standard_blocks_;
    struct GpuTerrainChunk {
        GpuMesh mesh,coarse;
        TerrainBounds bounds,vegetation_bounds;double lod_error{};
        std::vector<PlantInstance> plants;
        PlantBatchCounts plant_counts;
    };
    std::array<GpuMesh,plant_mesh_count> plant_meshes_{};
    std::array<std::vector<PackedInstance>,plant_mesh_count> plant_batches_{};
    std::size_t plant_shared_vertices_{};
    // Visibility/LOD selection is per terrain generation and GL owner.
    std::vector<PlantSelection> plant_selection_,next_plant_selection_;
    unsigned vegetation_quality_=1; // 0 off, 1 automatic, 2 full
    std::vector<GpuTerrainChunk> terrain_chunks_;
    void release_terrain_chunks();
    std::vector<PackedInstance> full_cylinders_,small_cylinders_;
    std::vector<PackedInstance> visible_boxes_,visible_cylinders_,lod_boxes_,merged_blocks_,visible_blocks_;
    std::string error_;
    struct MeshUploadScratch;
    bool upload(GpuMesh&,const Mesh&);
    bool upload(GpuMesh&,const Mesh&,MeshUploadScratch&);
    bool draw(GpuMesh&,const std::vector<PackedInstance>&,DrawStats&);
    static void destroy(GpuMesh&);
public:
    GlesRenderer()=default;
    GlesRenderer(const GlesRenderer&)=delete;
    GlesRenderer& operator=(const GlesRenderer&)=delete;
    bool initialize();
    void release();
    void abandon();
    bool ready()const{return base_program_!=0;}
    const std::string& error()const{return error_;}
    bool set_terrain(const Mesh&);
    bool set_terrain(const Ground&,double flat_half_extent=32);
    void set_vegetation_quality(unsigned quality){vegetation_quality_=quality<=2?quality:1;}
    void set_vegetation_enabled(bool enabled){set_vegetation_quality(enabled?1:0);}
    // Native experiment only; the Android game never enables this path.
    // Promotion requires passing the unchanged visual acceptance gate.
    void set_experimental_compound(bool enabled){experimental_compound_=enabled;}
    std::optional<DrawStats> render(const Batches&,const Matrix&,int width,int height,int scale=100,bool linear=true,bool material=false,bool fxaa=false,bool texture=false,int brightness=100,int samples=0);
};
}
