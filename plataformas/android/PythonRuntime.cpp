#include "PythonRuntime.h"
#include <Python.h>
#include <m2/assets/PackReader.h>
#include <android/asset_manager.h>
#include <android/log.h>
#include <sodium.h>
#include <dlfcn.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <sstream>

namespace {
using m2::assets::PackReader;
PythonRuntime* active=nullptr;
unsigned successfulInitializations=0;
bool builtinsRegistered=false;
struct SourceRecord { std::string pack,sha; std::size_t size=0; };
std::vector<std::pair<std::string,PackReader*>> sources;
std::map<std::string,SourceRecord> reads;
std::string nativeDirectory;
std::string Hash(const unsigned char* bytes,std::size_t size) {
    unsigned char digest[crypto_hash_sha256_BYTES];char result[65];
    crypto_hash_sha256(digest,bytes,size);sodium_bin2hex(result,sizeof(result),digest,sizeof(digest));return result;
}
std::string Quote(const std::string& value) {
    std::string result="\"";
    for(unsigned char c:value){if(c=='"'||c=='\\')result+='\\';if(c>=32)result+=static_cast<char>(c);}
    return result+'"';
}
bool Lookup(const char* path,PackReader::Bytes* bytes) {
    for(const auto& source:sources) {
        const auto normalized=PackReader::NormalizeName(path);
        const auto& index=source.second->Index();
        if(!bytes) {
            if(std::any_of(index.begin(),index.end(),[&](const auto& entry){return PackReader::NormalizeName(entry.file_name)==normalized;}))return true;
        } else if(source.second->Read(path,*bytes)) {
            reads[normalized]={source.first,Hash(bytes->data(),bytes->size()),bytes->size()};return true;
        }
    }
    return false;
}
PyObject* PackExist(PyObject*,PyObject* args) {
    const char* name;if(!PyArg_ParseTuple(args,"s",&name))return nullptr;
    return PyLong_FromLong(Lookup(name,nullptr)?1:0);
}
PyObject* PackGet(PyObject*,PyObject* args) {
    const char* name;if(!PyArg_ParseTuple(args,"s",&name))return nullptr;
    const auto path=PackReader::NormalizeName(name);const auto extension=std::filesystem::path(path).extension();
    if(extension!=".py" && extension!=".pyc" && extension!=".txt"){
        PyErr_SetString(PyExc_ValueError,"pack.Get supports .py/.pyc/.txt resources");return nullptr;
    }
    PackReader::Bytes bytes;
    if(!Lookup(name,&bytes)){PyErr_SetString(PyExc_FileNotFoundError,name);return nullptr;}
    return PyBytes_FromStringAndSize(reinterpret_cast<const char*>(bytes.data()),bytes.size());
}
PyObject* LocalePath(PyObject*,PyObject*){return PyUnicode_FromString("locale/es");}
PyObject* CommonPath(PyObject*,PyObject*){return PyUnicode_FromString("locale/common");}
PyObject* Abort(PyObject*,PyObject*){PyErr_SetString(PyExc_RuntimeError,"Original script requested app.Abort");return nullptr;}
PyObject* Trace(PyObject*,PyObject* args) {
    const char* text;if(!PyArg_ParseTuple(args,"s",&text))return nullptr;
    if(*text && std::string(text)!="\n")__android_log_print(ANDROID_LOG_INFO,"M2Python","%s",text);
    Py_RETURN_NONE;
}
PyObject* ExtensionPath(PyObject*,PyObject* args) {
    const char* name;if(!PyArg_ParseTuple(args,"s",&name))return nullptr;
    const std::string module=name;
    if(module.empty() || module.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)
        return PyUnicode_FromString("");
    const auto path=nativeDirectory+"/libpy_"+module+".so";
    return PyUnicode_FromString(std::filesystem::is_regular_file(path)?path.c_str():"");
}
PyMethodDef packMethods[]={{"Exist",PackExist,METH_VARARGS,nullptr},{"Get",PackGet,METH_VARARGS,nullptr},{nullptr,nullptr,0,nullptr}};
PyMethodDef appMethods[]={{"GetLocalePath",LocalePath,METH_NOARGS,nullptr},{"GetLocalePathCommon",CommonPath,METH_NOARGS,nullptr},{"Abort",Abort,METH_NOARGS,nullptr},{nullptr,nullptr,0,nullptr}};
PyMethodDef platformMethods[]={{"Trace",Trace,METH_VARARGS,nullptr},{"ExtensionPath",ExtensionPath,METH_VARARGS,nullptr},{nullptr,nullptr,0,nullptr}};
PyMethodDef dbgMethods[]={{"LogBox",Trace,METH_VARARGS,nullptr},{"TraceError",Trace,METH_VARARGS,nullptr},{nullptr,nullptr,0,nullptr}};
PyModuleDef packDef={PyModuleDef_HEAD_INIT,"pack",nullptr,-1,packMethods,nullptr,nullptr,nullptr,nullptr};
PyModuleDef appDef={PyModuleDef_HEAD_INIT,"app",nullptr,-1,appMethods,nullptr,nullptr,nullptr,nullptr};
PyModuleDef platformDef={PyModuleDef_HEAD_INIT,"_m2platform",nullptr,-1,platformMethods,nullptr,nullptr,nullptr,nullptr};
PyModuleDef dbgDef={PyModuleDef_HEAD_INIT,"dbg",nullptr,-1,dbgMethods,nullptr,nullptr,nullptr,nullptr};
PyObject* InitPack(){return PyModule_Create(&packDef);}PyObject* InitApp(){return PyModule_Create(&appDef);}
PyObject* InitPlatform(){return PyModule_Create(&platformDef);}PyObject* InitDbg(){return PyModule_Create(&dbgDef);}
std::string PythonError() {
    PyObject* exception=PyErr_GetRaisedException();
    if(!exception)return "Unknown Python error";
    PyObject* text=PyObject_Str(exception);std::string result="Python execution failed";
    if(text){const char* value=PyUnicode_AsUTF8(text);if(value)result=value;Py_DECREF(text);}
    PyObject* traceback=PyImport_ImportModule("traceback");
    PyObject* lines=traceback?PyObject_CallMethod(traceback,"format_exception","O",exception):nullptr;
    PyObject* empty=PyUnicode_FromString("");PyObject* joined=lines&&empty?PyUnicode_Join(empty,lines):nullptr;
    if(joined){const char* value=PyUnicode_AsUTF8(joined);if(value)result=value;}
    Py_XDECREF(joined);Py_XDECREF(empty);Py_XDECREF(lines);Py_XDECREF(traceback);Py_DECREF(exception);PyErr_Clear();return result;
}
std::string String(PyObject* dictionary,const char* key,const char* fallback="") {
    PyObject* value=PyDict_GetItemString(dictionary,key);if(!value)return fallback;
    if(!PyUnicode_Check(value))throw std::runtime_error(std::string("UI field must be text: ")+key);
    Py_ssize_t size=0;const char* text=PyUnicode_AsUTF8AndSize(value,&size);
    if(!text || size>8192 || std::char_traits<char>::length(text)!=static_cast<std::size_t>(size))throw std::runtime_error("Invalid UI string");
    return std::string(text,size);
}
float Number(PyObject* dictionary,const char* key,float fallback=0) {
    PyObject* value=PyDict_GetItemString(dictionary,key);if(!value)return fallback;
    if(!PyFloat_Check(value) && !PyLong_Check(value))throw std::runtime_error(std::string("UI field must be numeric: ")+key);
    const double number=PyFloat_AsDouble(value);
    if(PyErr_Occurred() || !std::isfinite(number) || std::abs(number)>32768)throw std::runtime_error("UI numeric value out of range");
    return static_cast<float>(number);
}
PythonUiNode Node(PyObject* dictionary,std::size_t& count,int depth=0) {
    if(!PyDict_Check(dictionary) || ++count>2048 || depth>32)throw std::runtime_error("Invalid or excessive UI tree");
    PythonUiNode node;node.name=String(dictionary,"name");node.type=String(dictionary,"type","window");
    node.text=String(dictionary,"text");node.image=String(dictionary,"image");node.defaultImage=String(dictionary,"default_image");
    node.overImage=String(dictionary,"over_image");node.downImage=String(dictionary,"down_image");
    node.horizontalAlign=String(dictionary,"horizontal_align");node.verticalAlign=String(dictionary,"vertical_align");
    node.textHorizontalAlign=String(dictionary,"text_horizontal_align");node.textVerticalAlign=String(dictionary,"text_vertical_align");
    node.allAlign=String(dictionary,"all_align");
    node.x=Number(dictionary,"x");node.y=Number(dictionary,"y");node.width=Number(dictionary,"width");node.height=Number(dictionary,"height");
    node.xScale=Number(dictionary,"x_scale",1);node.yScale=Number(dictionary,"y_scale",1);
    node.secret=Number(dictionary,"secret_flag")!=0;node.inputLimit=static_cast<int>(Number(dictionary,"input_limit"));
    if(node.width<0 || node.height<0 || node.xScale<=0 || node.yScale<=0)throw std::runtime_error("Invalid UI dimensions");
    PyObject* children=PyDict_GetItemString(dictionary,"children");
    if(children) {
        if(!PyTuple_Check(children) && !PyList_Check(children))throw std::runtime_error("UI children must be a sequence");
        const auto size=PySequence_Size(children);if(size<0 || size>2048)throw std::runtime_error("Excessive UI children");
        for(Py_ssize_t i=0;i<size;++i){PyObject* child=PySequence_GetItem(children,i);if(!child)throw std::runtime_error(PythonError());
            try{node.children.push_back(Node(child,count,depth+1));}catch(...){Py_DECREF(child);throw;}Py_DECREF(child);}
    }
    return node;
}
void ParserContracts() {
    PyObject* globals=PyDict_New();PyDict_SetItemString(globals,"__builtins__",PyEval_GetBuiltins());
    for(const char* source:{"[]","{'name':'bad\\x00name'}","{'x':float('nan')}","{'children':[{}]*2049}"}) {
        PyObject* value=PyRun_String(source,Py_eval_input,globals,globals);
        if(!value){Py_DECREF(globals);throw std::runtime_error(PythonError());}
        bool rejected=false;std::size_t count=0;
        try{Node(value,count);}catch(const std::runtime_error&){rejected=true;PyErr_Clear();}
        Py_DECREF(value);
        if(!rejected){Py_DECREF(globals);throw std::runtime_error("UI parser accepted invalid input");}
    }
    Py_DECREF(globals);
}
std::string Asset(ANativeActivity* activity,const char* name,std::size_t limit) {
    AAsset* asset=AAssetManager_open(activity->assetManager,name,AASSET_MODE_STREAMING);
    if(!asset)throw std::runtime_error(std::string("Missing APK asset: ")+name);
    const auto size=AAsset_getLength64(asset);
    if(size<0 || static_cast<std::uint64_t>(size)>limit){AAsset_close(asset);throw std::runtime_error("APK asset too large");}
    std::string bytes(static_cast<std::size_t>(size),'\0');std::size_t offset=0;
    while(offset<bytes.size()) {const int count=AAsset_read(asset,bytes.data()+offset,std::min<std::size_t>(65536,bytes.size()-offset));
        if(count<=0){AAsset_close(asset);throw std::runtime_error("Incomplete APK asset");}offset+=count;}
    AAsset_close(asset);return bytes;
}
void Stage(ANativeActivity* activity,const std::string& asset,const std::filesystem::path& path,std::size_t limit,std::string* digest=nullptr) {
    const auto bytes=Asset(activity,asset.c_str(),limit);const auto temporary=path.string()+".tmp";
    if(digest)*digest=Hash(reinterpret_cast<const unsigned char*>(bytes.data()),bytes.size());
    FILE* file=std::fopen(temporary.c_str(),"wb");if(!file)throw std::runtime_error("Cannot stage Python data");
    const bool written=std::fwrite(bytes.data(),1,bytes.size(),file)==bytes.size();const bool closed=std::fclose(file)==0;
    if(!written || !closed || std::rename(temporary.c_str(),path.string().c_str())!=0){std::remove(temporary.c_str());throw std::runtime_error("Cannot commit Python data");}
}
}

struct PythonRuntime::Impl {
    std::string directory,error,version,stdlibHash;
    bool initialized=false,ready=false;
    PythonUiNode layout,selectLayout;
    std::vector<std::unique_ptr<PackReader>> readers;
    std::size_t nodeCount=0,selectNodeCount=0;
    void Report() const {
        if(directory.empty())return;
        std::ostringstream json;
        json<<"{\"python_initialized\":"<<(initialized?"true":"false")<<",\"ready\":"<<(ready?"true":"false")
            <<",\"version\":"<<Quote(version)<<",\"stdlib_sha256\":"<<Quote(stdlibHash)<<",\"error\":"<<Quote(error)<<",\"initializations\":"<<successfulInitializations<<",\"layout_nodes\":"<<nodeCount
            <<",\"layout_entry\":\"uiscript/loginwindow.py\",\"select_layout_nodes\":"<<selectNodeCount
            <<",\"select_layout_entry\":\"uiscript/selectcharacterwindow.py\",\"locale_path\":\"locale/es\",\"contracts_passed\":"<<(ready?10:0)
            <<",\"parser_contracts_passed\":"<<(ready?4:0)<<",\"network_login_ready\":false,\"gameplay_ready\":false,\"reads\":[";
        bool first=true;for(const auto& record:reads){if(!first)json<<',';first=false;
            json<<"{\"entry\":"<<Quote(record.first)<<",\"pack\":"<<Quote(record.second.pack)<<",\"resource_bytes\":"<<record.second.size
                <<",\"resource_sha256\":"<<Quote(record.second.sha)<<'}';}
        json<<"]}\n";const auto value=json.str();
        if(FILE* file=std::fopen((directory+"/python-runtime.json").c_str(),"w")){std::fwrite(value.data(),1,value.size(),file);std::fclose(file);}
    }
};
PythonRuntime::PythonRuntime():impl_(new Impl){active=this;}
PythonRuntime::~PythonRuntime(){Shutdown();if(active==this)active=nullptr;}
PythonRuntime* PythonRuntime::Active(){return active;}
bool PythonRuntime::Ready() const{return impl_->ready;}
const std::string& PythonRuntime::Error() const{return impl_->error;}
const PythonUiNode& PythonRuntime::LoginLayout() const{return impl_->layout;}
const PythonUiNode& PythonRuntime::SelectLayout() const{return impl_->selectLayout;}
bool PythonRuntime::Initialize(ANativeActivity* activity) {
    auto& a=*impl_;if(a.initialized)return a.ready;
    a.directory=activity->internalDataPath?activity->internalDataPath:"";reads.clear();sources.clear();
    try {
        if(a.directory.empty())throw std::runtime_error("Missing private activity directory");
        const auto home=std::filesystem::path(a.directory)/"python";
        std::filesystem::create_directories(home/"packs");
        Stage(activity,"python/python314.zip",home/"python314.zip",64*1024*1024,&a.stdlibHash);
        for(const auto* name:{"root.pck","uiscript.pck","locale.pck"}) {
            Stage(activity,std::string("packs/")+name,home/"packs"/name,32*1024*1024);
            auto reader=std::make_unique<PackReader>();
            if(!reader->OpenFile(home/"packs"/name,&a.error))throw std::runtime_error(a.error);
            sources.emplace_back(name,reader.get());a.readers.push_back(std::move(reader));
        }
        Dl_info info{};
        if(!dladdr(reinterpret_cast<void*>(Py_Initialize),&info) || !info.dli_fname)throw std::runtime_error("Cannot locate installed CPython library");
        nativeDirectory=std::filesystem::path(info.dli_fname).parent_path().string();
        if(!builtinsRegistered){
            if(PyImport_AppendInittab("pack",InitPack)<0 || PyImport_AppendInittab("app",InitApp)<0 ||
               PyImport_AppendInittab("_m2platform",InitPlatform)<0 || PyImport_AppendInittab("dbg",InitDbg)<0)throw std::runtime_error("Cannot register Python platform modules");
            builtinsRegistered=true;
        }
        PyPreConfig pre;PyPreConfig_InitIsolatedConfig(&pre);pre.utf8_mode=1;
        PyStatus status=Py_PreInitialize(&pre);if(PyStatus_Exception(status))throw std::runtime_error(status.err_msg?status.err_msg:"Python preinitialization failed");
        PyConfig config;PyConfig_InitIsolatedConfig(&config);
        config.site_import=0;config.use_environment=0;config.write_bytecode=0;config.install_signal_handlers=0;config.parse_argv=0;
        config.module_search_paths_set=1;
        status=PyConfig_SetBytesString(&config,&config.home,home.string().c_str());
        if(!PyStatus_Exception(status))status=PyConfig_SetString(&config,&config.program_name,L"metin2-android");
        if(!PyStatus_Exception(status)) {
            wchar_t* path=Py_DecodeLocale((home/"python314.zip").string().c_str(),nullptr);
            if(!path){PyConfig_Clear(&config);throw std::runtime_error("Cannot decode Python home");}
            status=PyWideStringList_Append(&config.module_search_paths,path);PyMem_RawFree(path);
        }
        if(!PyStatus_Exception(status))status=Py_InitializeFromConfig(&config);
        const std::string statusError=PyStatus_Exception(status)?(status.err_msg?status.err_msg:"Python initialization failed"):"";
        PyConfig_Clear(&config);
        if(!statusError.empty())throw std::runtime_error(statusError);
        ++successfulInitializations;a.initialized=true;a.version=Py_GetVersion();
        ParserContracts();
        const auto bootstrap=Asset(activity,"python/bootstrap.py",256*1024);
        PyObject* globals=PyDict_New();PyDict_SetItemString(globals,"__builtins__",PyEval_GetBuiltins());
        PyObject* code=Py_CompileString(bootstrap.c_str(),"apk://python/bootstrap.py",Py_file_input);
        PyObject* executed=code?PyEval_EvalCode(code,globals,globals):nullptr;
        Py_XDECREF(code);
        if(!executed){Py_DECREF(globals);throw std::runtime_error(PythonError());}Py_DECREF(executed);
        PyObject* layout=PyDict_GetItemString(globals,"LOGIN_LAYOUT");
        if(!layout){Py_DECREF(globals);throw std::runtime_error("Original Python layout was not produced");}
        PyObject* selectLayout=PyDict_GetItemString(globals,"SELECT_LAYOUT");
        if(!selectLayout){Py_DECREF(globals);throw std::runtime_error("Original character selection layout was not produced");}
        try{a.layout=Node(layout,a.nodeCount);a.selectLayout=Node(selectLayout,a.selectNodeCount);}catch(...){Py_DECREF(globals);throw;}Py_DECREF(globals);
        if(a.layout.name!="LoginWindow" || a.nodeCount<10)throw std::runtime_error("Unexpected original login layout");
        if(a.selectLayout.name!="SelectCharacterWindow" || a.selectNodeCount<20)throw std::runtime_error("Unexpected original character selection layout");
        a.ready=true;
        __android_log_print(ANDROID_LOG_INFO,"M2Python","Python runtime: PASS; version=%s; layout_nodes=%zu; contracts=10",a.version.c_str(),a.nodeCount);
    } catch(const std::exception& error){a.error=error.what();__android_log_print(ANDROID_LOG_ERROR,"M2Python","Python runtime: FAIL; %s",a.error.c_str());}
    a.Report();return a.ready;
}
void PythonRuntime::Shutdown() {
    if(impl_->initialized){Py_FinalizeEx();impl_->initialized=false;impl_->ready=false;}
    sources.clear();impl_->readers.clear();
}
