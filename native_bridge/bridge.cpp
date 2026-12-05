#include "live_pose.h"
#include "scene_packet.h"
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/image.hpp>
#include <atomic>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#ifdef ANDROID_ENABLED
#include "offscreen.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#endif
using namespace godot;

class CVNativePoseBridge : public RefCounted {
 GDCLASS(CVNativePoseBridge, RefCounted)
 cv_live::Mailbox mailbox;
 cv_scene::Counts sceneCounts{};
 std::vector<uint8_t> sceneBytes;
 uint32_t epoch=0;
#ifdef ANDROID_ENABLED
 cv_offscreen::Job preview;
 std::atomic<uintptr_t> hostDisplay{0},hostContext{0};
 RID sharedRid;
 RID streamProxy;
 std::array<GLuint,3> streamIds{};
 std::array<RID,3> streamRids{};
 std::atomic<bool> presentQueued{false},streamReady{false},streamFault{false};
 int streamW=0,streamH=0;
#endif
protected:
 static void _bind_methods(){
  ClassDB::bind_method(D_METHOD("begin_generation","generation"),&CVNativePoseBridge::begin_generation);
  ClassDB::bind_method(D_METHOD("submit_packet","packet"),&CVNativePoseBridge::submit_packet);
  ClassDB::bind_method(D_METHOD("latest_sequence"),&CVNativePoseBridge::latest_sequence);
  ClassDB::bind_method(D_METHOD("latest_payload"),&CVNativePoseBridge::latest_payload);
  ClassDB::bind_method(D_METHOD("set_geometry","generation","packet"),&CVNativePoseBridge::set_geometry);
  ClassDB::bind_method(D_METHOD("geometry_vertices"),&CVNativePoseBridge::geometry_vertices);
  ClassDB::bind_method(D_METHOD("geometry_triangles"),&CVNativePoseBridge::geometry_triangles);
  ClassDB::bind_method(D_METHOD("request_preview","width","height","eye","target"),&CVNativePoseBridge::request_preview);
  ClassDB::bind_method(D_METHOD("request_batch","width","height","eye","target"),&CVNativePoseBridge::request_batch);
  ClassDB::bind_method(D_METHOD("capture_host_context"),&CVNativePoseBridge::capture_host_context);
  ClassDB::bind_method(D_METHOD("request_shared","width","height","eye","target"),&CVNativePoseBridge::request_shared);
  ClassDB::bind_method(D_METHOD("wrap_shared_texture","width","height"),&CVNativePoseBridge::wrap_shared_texture);
  ClassDB::bind_method(D_METHOD("shared_rid"),&CVNativePoseBridge::shared_rid);
  ClassDB::bind_method(D_METHOD("release_shared_texture"),&CVNativePoseBridge::release_shared_texture);
  ClassDB::bind_method(D_METHOD("stop_preview"),&CVNativePoseBridge::stop_preview);
  ClassDB::bind_method(D_METHOD("start_stream","width","height","eye","target"),&CVNativePoseBridge::start_stream);
  ClassDB::bind_method(D_METHOD("update_stream","eye","target"),&CVNativePoseBridge::update_stream);
  ClassDB::bind_method(D_METHOD("queue_present"),&CVNativePoseBridge::queue_present);
  ClassDB::bind_method(D_METHOD("present_on_render"),&CVNativePoseBridge::present_on_render);
  ClassDB::bind_method(D_METHOD("stream_rid"),&CVNativePoseBridge::stream_rid);
  ClassDB::bind_method(D_METHOD("stream_ready"),&CVNativePoseBridge::stream_ready);
  ClassDB::bind_method(D_METHOD("release_stream"),&CVNativePoseBridge::release_stream);
  ClassDB::bind_method(D_METHOD("stream_stats"),&CVNativePoseBridge::stream_stats);
  ClassDB::bind_method(D_METHOD("preview_state"),&CVNativePoseBridge::preview_state);
  ClassDB::bind_method(D_METHOD("preview_message"),&CVNativePoseBridge::preview_message);
  ClassDB::bind_method(D_METHOD("take_preview"),&CVNativePoseBridge::take_preview);
 }
public:
 bool begin_generation(int64_t generation){
  if(generation<=0||generation>UINT32_MAX||!mailbox.begin(uint32_t(generation)))return false;
  #ifdef ANDROID_ENABLED
  preview.stop();
  #endif
  epoch=uint32_t(generation);sceneBytes.clear();sceneCounts={};return true;
 }
 bool set_geometry(int64_t generation,const PackedByteArray& packet){
  cv_scene::Counts next;
  if(generation!=epoch||!epoch||!sceneBytes.empty()||!cv_scene::validate(packet.ptr(),size_t(packet.size()),next))return false;
  sceneBytes.assign(packet.ptr(),packet.ptr()+packet.size());sceneCounts=next;return true;
 }
 bool request_preview(int64_t w,int64_t h,Vector3 eye,Vector3 target){return request_frames(w,h,eye,target,1);}
 bool request_batch(int64_t w,int64_t h,Vector3 eye,Vector3 target){return request_frames(w,h,eye,target,30);}
 // Capture only on Godot's render thread; do not make its context current on
 // the physics thread. Caller synchronizes the command queue once per request.
 bool start_stream(int64_t w,int64_t h,Vector3 eye,Vector3 target){
#ifdef ANDROID_ENABLED
  if(w<2||h<2||w>4000000||h>4000000)return false;
  cv_live::Frame frame;
  const uintptr_t d=hostDisplay.load(),ctx=hostContext.load();
  if(!d||!ctx||!mailbox.read(frame)||frame.generation!=epoch||sharedRid.is_valid()||streamProxy.is_valid())return false;
  streamFault.store(false);
  streamW=int(w);streamH=int(h);
  return preview.start(sceneBytes,frame,streamW,streamH,{{float(eye.x),float(eye.y),float(eye.z),float(target.x),float(target.y),float(target.z)}},&mailbox,1,d,ctx,true);
#else
  (void)w;(void)h;(void)eye;(void)target;return false;
#endif
 }
 bool update_stream(Vector3 eye,Vector3 target){
#ifdef ANDROID_ENABLED
  cv_live::Frame frame;
  return !streamFault.load()&&mailbox.read(frame)&&preview.update_camera(frame,{{float(eye.x),float(eye.y),float(eye.z),float(target.x),float(target.y),float(target.z)}});
#else
  (void)eye;(void)target;return false;
#endif
 }
 void queue_present(){
#ifdef ANDROID_ENABLED
  if(!presentQueued.exchange(true))RenderingServer::get_singleton()->call_on_render_thread(Callable(this,"present_on_render"));
#endif
 }
 void present_on_render(){
#ifdef ANDROID_ENABLED
  if(eglGetCurrentContext()==reinterpret_cast<EGLContext>(hostContext.load())&&eglGetCurrentDisplay()==reinterpret_cast<EGLDisplay>(hostDisplay.load())){
   const auto id=preview.acquire_stream_texture();
   if(id&&!glIsTexture(id)){streamFault.store(true);}
   if(id&&glIsTexture(id)){
    auto* rs=RenderingServer::get_singleton();
    bool imported=false;
    for(size_t i=0;i<streamIds.size();i++)if(!streamIds[i]||streamIds[i]==id){
     if(!streamIds[i]){streamIds[i]=id;streamRids[i]=rs->texture_create_from_native_handle(RenderingServer::TEXTURE_TYPE_2D,Image::FORMAT_RGBA8,id,streamW,streamH,1);}
     if(streamRids[i].is_valid()){
      if(!streamProxy.is_valid())streamProxy=rs->texture_proxy_create(streamRids[i]);
      else rs->texture_proxy_update(streamProxy,streamRids[i]);
      streamReady.store(streamProxy.is_valid());
      imported=streamProxy.is_valid();
     }
     break;
    }
    if(!imported)streamFault.store(true);
   }
  }else{streamFault.store(true);}
  presentQueued.store(false);
#endif
 }
 bool stream_ready(){
#ifdef ANDROID_ENABLED
  return streamReady.load();
#else
  return false;
#endif
 }
 RID stream_rid(){
#ifdef ANDROID_ENABLED
  return streamProxy;
#else
  return RID();
#endif
 }
 void release_stream(){
#ifdef ANDROID_ENABLED
  auto* rs=RenderingServer::get_singleton();
  if(streamProxy.is_valid())rs->free_rid(streamProxy);
  streamProxy=RID();
  for(auto& rid:streamRids){if(rid.is_valid())rs->free_rid(rid);rid=RID();}
  streamIds={};streamReady.store(false);streamFault.store(false);
  if(eglGetCurrentContext()==reinterpret_cast<EGLContext>(hostContext.load()))glFinish();
#endif
 }
 PackedInt64Array stream_stats(){
  PackedInt64Array values;
#ifdef ANDROID_ENABLED
  for(auto v:preview.stream_stats())values.append(int64_t(v));
#endif
  return values;
 }
 void stop_preview(){
#ifdef ANDROID_ENABLED
  if(!sharedRid.is_valid()&&!streamProxy.is_valid())preview.stop();
#endif
 }
 void capture_host_context(){
#ifdef ANDROID_ENABLED
  if(!RenderingServer::get_singleton()->is_on_render_thread()){hostDisplay.store(0);hostContext.store(0);return;}
  const auto display=eglGetCurrentDisplay();
  const auto context=eglGetCurrentContext();
  hostDisplay.store(reinterpret_cast<uintptr_t>(display));
  hostContext.store(reinterpret_cast<uintptr_t>(context));
#endif
 }
 bool request_shared(int64_t w,int64_t h,Vector3 eye,Vector3 target){return request_frames(w,h,eye,target,1,true);}
 void wrap_shared_texture(int64_t w,int64_t h){
#ifdef ANDROID_ENABLED
  // This method is dispatched on the owning Godot render thread.
  if(sharedRid.is_valid()||eglGetCurrentContext()!=reinterpret_cast<EGLContext>(hostContext.load())||eglGetCurrentDisplay()!=reinterpret_cast<EGLDisplay>(hostDisplay.load()))return;
  const GLuint id=preview.texture();
  if(!id||!glIsTexture(id))return;
  sharedRid=RenderingServer::get_singleton()->texture_create_from_native_handle(RenderingServer::TEXTURE_TYPE_2D,Image::FORMAT_RGBA8,id,int(w),int(h),1);
#else
  (void)w;(void)h;
#endif
 }
 RID shared_rid(){
#ifdef ANDROID_ENABLED
  return sharedRid;
#else
  return RID();
#endif
 }
 void release_shared_texture(){
#ifdef ANDROID_ENABLED
  // Called on render thread AFTER removing the canvas item. Native owner
  // retains the texture until the wrapper RID is released.
  if(sharedRid.is_valid()){RenderingServer::get_singleton()->free_rid(sharedRid);sharedRid=RID();}
  // Freeing the wrapper does not wait for GPU sampling to complete.
  if(eglGetCurrentContext()==reinterpret_cast<EGLContext>(hostContext.load()))glFinish();
  preview.release_texture();
#endif
 }
 bool request_frames(int64_t w,int64_t h,Vector3 eye,Vector3 target,int frames,bool shared=false){
#ifdef ANDROID_ENABLED
  cv_live::Frame frame;
  if(w<2||h<2||w>4000000||h>4000000||!mailbox.read(frame)||frame.generation!=epoch)return false;
  const uintptr_t d=shared?hostDisplay.load():0,ctx=shared?hostContext.load():0;
  if(shared&&(!d||!ctx))return false;
  return preview.start(sceneBytes,frame,int(w),int(h),{{float(eye.x),float(eye.y),float(eye.z),float(target.x),float(target.y),float(target.z)}},&mailbox,frames,d,ctx);
#else
  (void)w;(void)h;(void)eye;(void)target;(void)frames;(void)shared;return false;
#endif
 }
 int64_t preview_state(){
#ifdef ANDROID_ENABLED
  return preview.state();
#else
  return 0;
#endif
 }
 String preview_message(){
#ifdef ANDROID_ENABLED
  return String::utf8(preview.message().c_str());
#else
  return "Android only";
#endif
 }
 PackedByteArray take_preview(){
  PackedByteArray bytes;
#ifdef ANDROID_ENABLED
  auto pixels=preview.take();
  if(!pixels.empty()){bytes.resize(pixels.size());std::memcpy(bytes.ptrw(),pixels.data(),pixels.size());}
#endif
  return bytes;
 }
 int64_t geometry_vertices(){return sceneCounts.vertices;}
 int64_t geometry_triangles(){return sceneCounts.indices/3;}
 bool submit_packet(const PackedByteArray& packet){
  return !sceneBytes.empty()&&packet.size()==int64_t(cv_live::packetBytes)&&mailbox.submit(packet.ptr(),size_t(packet.size()));
 }
 int64_t latest_sequence(){
  cv_live::Frame frame;
  return mailbox.read(frame)?int64_t(frame.sequence):-1;
 }
 PackedByteArray latest_payload(){
  cv_live::Frame frame;
  PackedByteArray bytes;
  if(mailbox.read(frame)){
   bytes.resize(sizeof(frame.poses));
   std::memcpy(bytes.ptrw(),frame.poses.data(),sizeof(frame.poses));
  }
  return bytes;
 }
};
void initialize_bridge(ModuleInitializationLevel level){
 if(level==MODULE_INITIALIZATION_LEVEL_SCENE)ClassDB::register_class<CVNativePoseBridge>();
}
void uninitialize_bridge(ModuleInitializationLevel){}
extern "C" GDExtensionBool GDE_EXPORT cv_pose_bridge_init(
 GDExtensionInterfaceGetProcAddress get_proc,GDExtensionClassLibraryPtr library,GDExtensionInitialization* initialization){
 GDExtensionBinding::InitObject init(get_proc,library,initialization);
 init.register_initializer(initialize_bridge);
 init.register_terminator(uninitialize_bridge);
 init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
 return init.init();
}
