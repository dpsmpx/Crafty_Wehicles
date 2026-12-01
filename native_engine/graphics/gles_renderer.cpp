#include "gles_renderer.h"
#include <cstddef>
#include <type_traits>
namespace cv::render {
namespace {
constexpr char vs_source[]=R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 vertexColor;
layout(location=3) in mat4 model;
layout(location=7) in mat3 normalMatrix;
layout(location=10) in vec3 tint;
uniform mat4 viewProjection;
out highp vec3 worldNormal;
out mediump vec3 color;
void main(){
    gl_Position=viewProjection*model*vec4(position,1.0);
    worldNormal=normalMatrix*normal;
    color=vertexColor*tint;
}
)GLSL";
constexpr char fs_source[]=R"GLSL(#version 300 es
precision mediump float;
in highp vec3 worldNormal;
in mediump vec3 color;
out vec4 fragColor;
void main(){
    vec3 n=normalize(worldNormal);
    float diffuse=max(dot(n,normalize(vec3(0.35,0.85,0.4))),0.0);
    fragColor=vec4(clamp(color*(0.38+0.62*diffuse),0.0,1.0),1.0);
}
)GLSL";
struct GpuVertex {float position[3],normal[3],color[3];};
static_assert(std::is_standard_layout_v<PackedInstance>);
std::string info(GLuint object,bool shader){
    GLint length=0;
    if(shader)glGetShaderiv(object,GL_INFO_LOG_LENGTH,&length);
    else glGetProgramiv(object,GL_INFO_LOG_LENGTH,&length);
    if(length<=1)return {};
    std::string result(static_cast<std::size_t>(length),'\0');
    GLsizei written=0;
    if(shader)glGetShaderInfoLog(object,length,&written,result.data());
    else glGetProgramInfoLog(object,length,&written,result.data());
    result.resize(static_cast<std::size_t>(written));return result;
}
GLuint compile(GLenum type,const char* source,std::string& error){
    auto s=glCreateShader(type);
    if(!s){error="glCreateShader failed";return 0;}
    glShaderSource(s,1,&source,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){error=info(s,true);glDeleteShader(s);return 0;}
    return s;
}
bool gl_ok(std::string& error,const char* where){
    const auto code=glGetError();
    if(code==GL_NO_ERROR)return true;
    error=std::string(where)+": GL error "+std::to_string(code);return false;
}
void attrib(GLuint id,GLint size,GLsizei stride,std::size_t offset,GLuint divisor=0){
    glEnableVertexAttribArray(id);
    glVertexAttribPointer(id,size,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<const void*>(offset));
    glVertexAttribDivisor(id,divisor);
}
}
void GlesRenderer::destroy(GpuMesh& m){
    if(m.vao)glDeleteVertexArrays(1,&m.vao);
    GLuint buffers[]={m.vertices,m.indices,m.instances};
    glDeleteBuffers(3,buffers);m={};
}
void GlesRenderer::abandon(){program_=0;vp_=-1;boxes_={};cylinders_={};terrain_={};}
void GlesRenderer::release(){
    destroy(boxes_);destroy(cylinders_);destroy(terrain_);
    if(program_)glDeleteProgram(program_);
    abandon();
}
bool GlesRenderer::upload(GpuMesh& target,const Mesh& mesh){
    if(mesh.vertices.empty()||mesh.indices.empty()||mesh.vertices.size()>500000||mesh.indices.size()>1500000||mesh.indices.size()%3){
        error_="invalid mesh size";return false;
    }
    for(auto i:mesh.indices)if(i>=mesh.vertices.size()){error_="mesh index out of bounds";return false;}
    std::vector<GpuVertex> verts;verts.reserve(mesh.vertices.size());
    for(const auto& v:mesh.vertices){
        if(!finite(v.position)||!finite(v.normal)||!finite(v.color)||norm(v.position)>1e6||norm(v.normal)<1e-8){
            error_="invalid mesh vertex";return false;
        }
        verts.push_back({{float(v.position.x),float(v.position.y),float(v.position.z)},
                         {float(v.normal.x),float(v.normal.y),float(v.normal.z)},
                         {float(v.color.x),float(v.color.y),float(v.color.z)}});
    }
    GpuMesh m;
    glGenVertexArrays(1,&m.vao);glBindVertexArray(m.vao);
    glGenBuffers(1,&m.vertices);glBindBuffer(GL_ARRAY_BUFFER,m.vertices);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(verts.size()*sizeof(GpuVertex)),verts.data(),GL_STATIC_DRAW);
    attrib(0,3,sizeof(GpuVertex),offsetof(GpuVertex,position));
    attrib(1,3,sizeof(GpuVertex),offsetof(GpuVertex,normal));
    attrib(2,3,sizeof(GpuVertex),offsetof(GpuVertex,color));
    glGenBuffers(1,&m.indices);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,static_cast<GLsizeiptr>(mesh.indices.size()*sizeof(std::uint32_t)),mesh.indices.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&m.instances);glBindBuffer(GL_ARRAY_BUFFER,m.instances);
    for(GLuint i=0;i<4;++i)attrib(3+i,4,sizeof(PackedInstance),offsetof(PackedInstance,model)+i*4*sizeof(float),1);
    for(GLuint i=0;i<3;++i)attrib(7+i,3,sizeof(PackedInstance),offsetof(PackedInstance,normal)+i*3*sizeof(float),1);
    attrib(10,3,sizeof(PackedInstance),offsetof(PackedInstance,color),1);
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    m.count=static_cast<GLsizei>(mesh.indices.size());
    if(!m.vao||!m.vertices||!m.indices||!m.instances||!gl_ok(error_,"mesh upload")){
        destroy(m);return false;
    }
    destroy(target);target=m;return true;
}
bool GlesRenderer::initialize(){
    if(ready())return true;
    error_.clear();
    if(!glGetString(GL_VERSION)){error_="no current GLES context";return false;}
    GLint major=0,attributes=0;
    glGetIntegerv(GL_MAJOR_VERSION,&major);glGetIntegerv(GL_MAX_VERTEX_ATTRIBS,&attributes);
    if(major<3||attributes<11){error_="GLES 3 with 11 attributes required";return false;}
    const auto vs=compile(GL_VERTEX_SHADER,vs_source,error_);
    if(!vs)return false;
    const auto fs=compile(GL_FRAGMENT_SHADER,fs_source,error_);
    if(!fs){glDeleteShader(vs);return false;}
    program_=glCreateProgram();
    if(!program_){glDeleteShader(vs);glDeleteShader(fs);error_="glCreateProgram failed";return false;}
    glAttachShader(program_,vs);glAttachShader(program_,fs);glLinkProgram(program_);
    glDeleteShader(vs);glDeleteShader(fs);
    GLint ok=0;glGetProgramiv(program_,GL_LINK_STATUS,&ok);
    if(!ok){error_=info(program_,false);release();return false;}
    vp_=glGetUniformLocation(program_,"viewProjection");
    if(vp_<0||!upload(boxes_,primitive(ShapeKind::box))||!upload(cylinders_,primitive(ShapeKind::prism24))){
        if(error_.empty())error_="renderer initialization failed";
        release();return false;
    }
    return true;
}
bool GlesRenderer::set_terrain(const Mesh& mesh){
    if(!ready()){error_="renderer not initialized";return false;}
    return upload(terrain_,mesh);
}
bool GlesRenderer::draw(GpuMesh& mesh,const std::vector<PackedInstance>& instances,DrawStats& stats){
    if(instances.empty())return true;
    if(!mesh.vao||instances.size()>32768){error_="invalid instance batch";return false;}
    for(const auto& i:instances){
        for(float v:i.model)if(!std::isfinite(v)){error_="invalid model matrix";return false;}
        for(float v:i.normal)if(!std::isfinite(v)){error_="invalid normal matrix";return false;}
        for(float v:i.color)if(!std::isfinite(v)){error_="invalid tint";return false;}
    }
    const auto bytes=instances.size()*sizeof(PackedInstance);
    glBindVertexArray(mesh.vao);glBindBuffer(GL_ARRAY_BUFFER,mesh.instances);
    if(bytes>mesh.capacity){
        std::size_t cap=std::max<std::size_t>(mesh.capacity,4096);
        while(cap<bytes)cap*=2;
        glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(cap),nullptr,GL_STREAM_DRAW);
        mesh.capacity=cap;
    }
    glBufferSubData(GL_ARRAY_BUFFER,0,static_cast<GLsizeiptr>(bytes),instances.data());
    glDrawElementsInstanced(GL_TRIANGLES,mesh.count,GL_UNSIGNED_INT,nullptr,static_cast<GLsizei>(instances.size()));
    if(!gl_ok(error_,"draw")){mesh.capacity=0;return false;}
    ++stats.draws;stats.instances+=instances.size();
    stats.triangles+=static_cast<std::size_t>(mesh.count/3)*instances.size();stats.uploaded_bytes+=bytes;
    return true;
}
std::optional<DrawStats> GlesRenderer::render(const Batches& b,const Matrix& vp,int width,int height){
    error_.clear();
    if(!ready()||width<=0||height<=0||width>16384||height>16384){error_="invalid renderer or viewport";return std::nullopt;}
    for(float x:vp)if(!std::isfinite(x)){error_="invalid camera matrix";return std::nullopt;}
    glViewport(0,0,width,height);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CCW);
    glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glClearColor(0.16f,0.22f,0.30f,1);glClearDepthf(1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glUseProgram(program_);glUniformMatrix4fv(vp_,1,GL_FALSE,vp.data());
    DrawStats stats;bool ok=true;
    if(terrain_.vao){
        static const std::vector<PackedInstance> identity=[]{
            PackedInstance p;p.model={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            p.normal={1,0,0,0,1,0,0,0,1};p.color={1,1,1};return std::vector<PackedInstance>{p};
        }();
        ok=draw(terrain_,identity,stats);
    }
    if(ok)ok=draw(boxes_,b.boxes,stats)&&draw(cylinders_,b.cylinders,stats);
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);glUseProgram(0);
    if(!ok||!gl_ok(error_,"frame"))return std::nullopt;
    return stats;
}
}
