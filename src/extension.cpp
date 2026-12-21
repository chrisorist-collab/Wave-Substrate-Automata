// Godot 4.4 stable C ABI. A RefCounted owns exactly one World.
#include "world.hpp"
#include "gdextension_interface.h"
#include <cmath>
#include <cstdio>

namespace {
using namespace wave;
GDExtensionInterfaceGetProcAddress proc;
GDExtensionClassLibraryPtr library;
#define API(type, name) reinterpret_cast<GDExtensionInterface##type>(proc(#name))
struct Name {
    alignas(8) unsigned char storage[16]{};
    explicit Name(const char* text) {
        API(StringNameNewWithLatin1Chars,string_name_new_with_latin1_chars)(storage,text,false);
    }
    ~Name() { API(VariantGetPtrDestructor,variant_get_ptr_destructor)(GDEXTENSION_VARIANT_TYPE_STRING_NAME)(storage); }
    operator void*() { return storage; }
};
constexpr auto FLOAT=GDEXTENSION_VARIANT_TYPE_FLOAT;
constexpr auto ARRAY64=GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT64_ARRAY;
void* create(void*) {
    Name parent("RefCounted"),type("WaveWorld");
    auto object=API(ClassdbConstructObject,classdb_construct_object)(parent);
    API(ObjectSetInstance,object_set_instance)(object,type,new World);
    return object;
}
void destroy(void*,void* world) { delete static_cast<World*>(world); }

std::vector<double> snapshot(const World& w,V eye={},bool frame=false) {
    std::vector<double> data{double(w.now),double(w.active.size()+w.recoils.size()),double(w.cells.size()),
        double(w.formed),double(w.released),double(w.culled)};
    data.reserve(6+14*(w.active.size()+w.recoils.size()+w.cells.size()));
    V previous{};
    R distance{};
    bool have_distance=false;
    const Packet* next=nullptr;
    R remaining{};
    const R guard=sensor_margin(w.cells.size());
    auto encode=[&](const Packet& p,const R& at,const V& x,const R& r,int polarity,Id owner,const R& metric) {
        if(!have_distance || previous.x!=p.start.x || previous.y!=p.start.y || previous.z!=p.start.z) {
            distance=sqrt((eye-p.start).norm2());
            previous=p.start;
            have_distance=true;
        }
        R lag=distance-p.peak(at);
        if(frame && abs(lag)>r+guard) {
            // Preserve the nearest future arrival for the HUD, even in darkness.
            if(lag>r && (!next || lag-r<remaining)) { next=&p; remaining=lag-r; }
            return;
        }
        for(auto& t:p.tones) {
            R phase=mod1(t.phase+lag/t.lambda);
            data.insert(data.end(),{double(x.x),double(x.y),double(x.z),double(r),
                double(p.dir.x),double(p.dir.y),double(p.dir.z),double(t.lambda),
                double(t.amp),double(phase),double(polarity),double(owner),
                double(metric),double(lag)});
        }
    };
    for(auto& p:w.active) encode(p,w.now,p.start,p.width,0,p.id,0);
    for(auto& p:w.recoils) encode(p,w.now,p.start,p.width,0,p.id,1);
    if(frame) {
        frame=false;
        if(next) encode(*next,w.now,next->start,next->width,0,next->id,next->emitter?1:0);
        for(const auto& c:w.cells)
            data.insert(data.end(),{double(c.x.x),double(c.x.y),double(c.x.z),double(core),
                0.,0.,0.,0.,0.,0.,double(c.sign),double(c.id),double(c.peak),0.});
    } else {
        for(auto& c:w.cells) for(auto& a:c.parents)
            encode(a.packet,a.frozen,c.x,core,c.sign,c.id,c.peak);
    }
    return data;
}
void output(void* result,const std::vector<double>& data,GDExtensionCallError* err) {
    auto clean=API(VariantDestroy,variant_destroy);
    clean(result);
    API(VariantConstruct,variant_construct)(ARRAY64,result,nullptr,0,err);
    if(data.empty()) return;
    alignas(8) unsigned char tmp[64]{},ret[64]{};
    int64_t len=int64_t(data.size());
    auto ctor=API(GetVariantFromTypeConstructor,get_variant_from_type_constructor);
    ctor(GDEXTENSION_VARIANT_TYPE_INT)(tmp,&len);
    const void* args[]={tmp};
    Name resize("resize");
    API(VariantCall,variant_call)(result,resize,args,1,ret,err);
    clean(tmp);
    static auto type_of=API(VariantGetType,variant_get_type);
    static auto read_int=API(GetVariantToTypeConstructor,get_variant_to_type_constructor)(GDEXTENSION_VARIANT_TYPE_INT);
    int64_t status=-1;
    if(err->error==GDEXTENSION_CALL_OK && type_of(ret)==GDEXTENSION_VARIANT_TYPE_INT)
        read_int(&status,ret);
    clean(ret);
    if(status!=0 || type_of(result)!=ARRAY64) throw std::runtime_error("Snapshot resize failed");
    // Godot 4.4+ exposes the packed array inside an initialized Variant.
    // Resize first, then take one writable pointer for the whole payload.
    static auto getter=API(GetVariantGetInternalPtrFunc,variant_get_ptr_internal_getter);
    static auto internal=getter?getter(ARRAY64):nullptr;
    static auto index=API(PackedFloat64ArrayOperatorIndex,packed_float64_array_operator_index);
    if(!internal || !index) {
        auto put=API(VariantSetIndexed,variant_set_indexed);
        auto number=ctor(FLOAT);
        for(int64_t i=0;i<len;++i) {
            double d=data[i];
            number(tmp,&d);
            GDExtensionBool valid,oob;
            put(result,i,tmp,&valid,&oob);
            clean(tmp);
            if(!valid || oob) throw std::runtime_error("Snapshot write failed");
        }
        return;
    }
    auto dst=index(internal(result),0);
    if(!dst) throw std::runtime_error("Snapshot allocation failed");
    std::copy(data.begin(),data.end(),dst);
}
void invoke(void* mode,void* world,const void* const* args,GDExtensionInt n,
            void* ret,GDExtensionCallError* err) {
    auto& w=*static_cast<World*>(world);
    err->error=GDEXTENSION_CALL_OK;
    static auto type_of=API(VariantGetType,variant_get_type);
    static auto read_float=API(GetVariantToTypeConstructor,get_variant_to_type_constructor)(FLOAT);
    auto number=[&](int i){
        if(type_of(args[i])!=FLOAT)
            throw std::invalid_argument("Expected float");
        double x;
        read_float(&x,const_cast<void*>(args[i]));
        if(!std::isfinite(x)) throw std::invalid_argument("Non-finite argument");
        return x;
    };
    try {
        if(mode && n!=4) throw std::invalid_argument("observe requires travel and observer position");
        if(n==1) {
            double travel=number(0);
            if(travel==-2) {
                Energy mobile=0,stored=0,radiated=0;
                for(auto& p:w.active) mobile+=p.energy;
                for(auto& c:w.cells) stored+=c.stored;
                for(auto& p:w.recoils) radiated+=p.energy;
                output(ret,{double(amount(w.injected)),double(amount(mobile)),double(amount(stored)),
                            double(amount(radiated)),double(amount(w.escaped)),double(amount(w.injected-w.accounted()))},err);
                return;
            }
            if(travel==-1) w=World{};
            else w.advance(travel);
        } else if(n==3) {
            output(ret,snapshot(w,{number(0),number(1),number(2)}),err);
            return;
        } else if(n==4) {
            V eye{number(1),number(2),number(3)};
            w.advance(number(0),eye);
            output(ret,snapshot(w,eye,mode!=nullptr),err);
            return;
        } else if(n==8) {
            w.inject(number(0),{number(1),number(2),number(3)},number(4),
                     {number(5),number(6),number(7)});
        } else if(n==5 || n==6) {
            w.inject(number(0),{number(1),number(2),number(3)},number(4),{},half_width,n==6?number(5):1.);
        } else if(n!=0) throw std::invalid_argument("Unsupported exchange argument count");
        output(ret,snapshot(w),err);
    } catch(const std::exception& e) {
        std::fprintf(stderr,"WaveWorld: %s\n",e.what());
        err->error=GDEXTENSION_CALL_ERROR_INVALID_ARGUMENT;
        err->argument=0; err->expected=FLOAT;
    }
}
void init(void*,GDExtensionInitializationLevel level) {
    if(level!=GDEXTENSION_INITIALIZATION_SCENE) return;
    Name type("WaveWorld"),parent("RefCounted"),method("exchange"),empty("");
    GDExtensionClassCreationInfo2 info{};
    info.is_exposed=true; info.create_instance_func=create; info.free_instance_func=destroy;
    API(ClassdbRegisterExtensionClass2,classdb_register_extension_class2)(library,type,parent,&info);
    GDExtensionClassMethodInfo m{};
    GDExtensionPropertyInfo out{};
    alignas(8) unsigned char hint[16]{};
    API(StringNewWithUtf8Chars,string_new_with_utf8_chars)(hint,"");
    out.type=ARRAY64; out.name=empty; out.class_name=empty; out.hint_string=hint; out.usage=6;
    m.name=method; m.call_func=invoke;
    m.method_flags=GDEXTENSION_METHOD_FLAG_NORMAL|GDEXTENSION_METHOD_FLAG_VARARG;
    m.has_return_value=true; m.return_value_info=&out;
    auto register_method=API(ClassdbRegisterExtensionClassMethod,classdb_register_extension_class_method);
    register_method(library,type,&m);
    Name observe("observe");
    static int frame_mode;
    m.name=observe;
    m.method_userdata=&frame_mode;
    register_method(library,type,&m);
    API(VariantGetPtrDestructor,variant_get_ptr_destructor)(GDEXTENSION_VARIANT_TYPE_STRING)(hint);
}
void finish(void*,GDExtensionInitializationLevel level) {
    if(level!=GDEXTENSION_INITIALIZATION_SCENE) return;
    Name type("WaveWorld");
    API(ClassdbUnregisterExtensionClass,classdb_unregister_extension_class)(library,type);
}
}
extern "C" __declspec(dllexport) GDExtensionBool wave_init(GDExtensionInterfaceGetProcAddress get,
        GDExtensionClassLibraryPtr lib,GDExtensionInitialization* cfg) {
    library=lib; proc=get;
    cfg->minimum_initialization_level=GDEXTENSION_INITIALIZATION_SCENE;
    cfg->initialize=init; cfg->deinitialize=finish; cfg->userdata=nullptr;
    return true;
}
