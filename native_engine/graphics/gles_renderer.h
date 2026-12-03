#pragma once
#include "render_links.h"
#include "render_camera.h"
#include <GLES3/gl3.h>
#include <string>
namespace cv::render {
// Caller owns the current GLES3 context and thread. Release before context
// destruction, or abandon after loss. Destructor never makes GL calls.
struct DrawStats {
    std::size_t draws{},instances{},triangles{},uploaded_bytes{};
    int render_width{},render_height{};
    bool scale_fallback{};
};
class GlesRenderer {
    struct GpuMesh {GLuint vao{},vertices{},indices{},instances{};GLsizei count{};std::size_t capacity{};};
    GLuint program_{};
    GLint vp_{-1},detail_{-1};
    GLuint target_{},color_{},depth_{};
    int target_width_{},target_height_{},failed_width_{},failed_height_{};
    bool ensure_target(int,int);
    void release_target();
    GpuMesh boxes_,cylinders_,terrain_;
    std::string error_;
    bool upload(GpuMesh&,const Mesh&);
    bool draw(GpuMesh&,const std::vector<PackedInstance>&,DrawStats&);
    static void destroy(GpuMesh&);
public:
    GlesRenderer()=default;
    GlesRenderer(const GlesRenderer&)=delete;
    GlesRenderer& operator=(const GlesRenderer&)=delete;
    bool initialize();
    void release();
    void abandon();
    bool ready()const{return program_!=0;}
    const std::string& error()const{return error_;}
    bool set_terrain(const Mesh&);
    std::optional<DrawStats> render(const Batches&,const Matrix&,int width,int height,int scale=100,bool linear=true,bool material=false);
};
}
