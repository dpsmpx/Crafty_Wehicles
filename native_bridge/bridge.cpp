#include "live_pose.h"
#include "scene_packet.h"
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/string.hpp>
#ifdef ANDROID_ENABLED
#include "offscreen.h"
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
 bool request_frames(int64_t w,int64_t h,Vector3 eye,Vector3 target,int frames){
#ifdef ANDROID_ENABLED
  cv_live::Frame frame;
  if(w<2||h<2||w>4000000||h>4000000||!mailbox.read(frame)||frame.generation!=epoch)return false;
  return preview.start(sceneBytes,frame,int(w),int(h),{{float(eye.x),float(eye.y),float(eye.z),float(target.x),float(target.y),float(target.z)}},&mailbox,frames);
#else
  (void)w;(void)h;(void)eye;(void)target;(void)frames;return false;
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
