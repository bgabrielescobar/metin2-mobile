#include "TextInput.h"
#include "ActivityCall.h"

#include <android/log.h>
#include <jni.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <utility>
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace m2::input {
namespace {

std::mutex mutex;
std::vector<Event> events;
ALooper* boundLooper=nullptr;
std::atomic<bool> keyboardVisible{false};
constexpr std::size_t QueueLimit=256;
std::mutex testMutex;
int testReader=-1,testKeepalive=-1;
std::string testMarker,testBuffer;
unsigned testNewlines=0;
bool testDiscard=false;
std::atomic<bool> testAllowed{false};
std::atomic<unsigned> testGeneration{1};

void Wipe(std::string& text) noexcept {
    volatile char* bytes=text.empty()?nullptr:text.data();
    for(std::size_t i=0;i<text.size();++i)bytes[i]=0;
    text.clear();
}

void Queue(Event event,unsigned privateGeneration=0) {
    std::lock_guard<std::mutex> lock(mutex);
    if(privateGeneration && (!testAllowed.load(std::memory_order_acquire) ||
                             privateGeneration!=testGeneration.load(std::memory_order_acquire)))return;
    if(event.type==EventType::Background) {
        events.clear();
    } else if(!events.empty() &&
              ((event.type==EventType::Changed && events.back().type==EventType::Changed && events.back().field==event.field) ||
               (event.type==EventType::Insets && events.back().type==EventType::Insets) ||
               (event.type==EventType::SystemInsets && events.back().type==EventType::SystemInsets))) {
        Wipe(events.back().text);
        events.back()=std::move(event);
        if(boundLooper)ALooper_wake(boundLooper);
        return;
    }
    if(events.size()>=QueueLimit) {
        Wipe(events.front().text);
        events.erase(events.begin());
    }
    events.push_back(std::move(event));
    if(boundLooper)ALooper_wake(boundLooper);
}

void AppendUtf8(std::string& output,std::uint32_t point) {
    if(point<=0x7f)output.push_back(static_cast<char>(point));
    else if(point<=0x7ff) {
        output.push_back(static_cast<char>(0xc0|(point>>6)));
        output.push_back(static_cast<char>(0x80|(point&63)));
    } else if(point<=0xffff) {
        output.push_back(static_cast<char>(0xe0|(point>>12)));
        output.push_back(static_cast<char>(0x80|((point>>6)&63)));
        output.push_back(static_cast<char>(0x80|(point&63)));
    } else {
        output.push_back(static_cast<char>(0xf0|(point>>18)));
        output.push_back(static_cast<char>(0x80|((point>>12)&63)));
        output.push_back(static_cast<char>(0x80|((point>>6)&63)));
        output.push_back(static_cast<char>(0x80|(point&63)));
    }
}

std::string FromJava(JNIEnv* env,jstring input) {
    if(!input)return {};
    const jsize size=env->GetStringLength(input);
    if(size<0 || size>256)return {};
    const jchar* utf16=env->GetStringChars(input,nullptr);
    if(!utf16)return {};
    std::string output;output.reserve(static_cast<std::size_t>(size)*3);
    for(jsize i=0;i<size;++i) {
        std::uint32_t point=utf16[i];
        if(point>=0xd800 && point<=0xdbff) {
            if(i+1<size && utf16[i+1]>=0xdc00 && utf16[i+1]<=0xdfff) {
                point=0x10000+((point-0xd800)<<10)+(utf16[++i]-0xdc00);
            } else point=0xfffd;
        } else if(point>=0xdc00 && point<=0xdfff)point=0xfffd;
        // Do not admit control characters even if an IME bypasses the filter.
        if(point<0x20 || (point>=0x7f && point<=0x9f) || point==0x2028 || point==0x2029)continue;
        AppendUtf8(output,point);
    }
    env->ReleaseStringChars(input,utf16);
    return output;
}

jstring ToJava(JNIEnv* env,const std::string& input) {
    std::vector<jchar> utf16;utf16.reserve(input.size());
    for(std::size_t offset=0;offset<input.size();) {
        const auto first=static_cast<unsigned char>(input[offset++]);
        std::uint32_t point=first;unsigned continuation=0;
        if(first<0x80) {}
        else if(first>=0xc2 && first<=0xdf){point=first&31;continuation=1;}
        else if(first>=0xe0 && first<=0xef){point=first&15;continuation=2;}
        else if(first>=0xf0 && first<=0xf4){point=first&7;continuation=3;}
        else point=0xfffd;
        bool valid=offset+continuation<=input.size();
        for(unsigned i=0;valid && i<continuation;++i) {
            const auto next=static_cast<unsigned char>(input[offset+i]);
            if((next&0xc0)!=0x80)valid=false;
            else point=(point<<6)|(next&63);
        }
        if(valid && continuation) {
            if((continuation==1 && point<0x80) || (continuation==2 && point<0x800) ||
               (continuation==3 && point<0x10000) || point>0x10ffff || (point>=0xd800 && point<=0xdfff))valid=false;
        }
        if(valid)offset+=continuation;else point=0xfffd;
        if(point<=0xffff)utf16.push_back(static_cast<jchar>(point));
        else {point-=0x10000;utf16.push_back(static_cast<jchar>(0xd800+(point>>10)));utf16.push_back(static_cast<jchar>(0xdc00+(point&1023)));}
    }
    jstring result=env->NewString(utf16.empty()?nullptr:utf16.data(),static_cast<jsize>(utf16.size()));
    volatile jchar* bytes=utf16.empty()?nullptr:utf16.data();
    for(std::size_t i=0;i<utf16.size();++i)bytes[i]=0;
    return result;
}

using m2::android::JavaCall;

bool PrivateMarkerExists(const std::string& path) {
    struct stat state{};
    return !path.empty() && lstat(path.c_str(),&state)==0 && S_ISREG(state.st_mode) && state.st_uid==getuid();
}

void ResetTestBuffer() {
    Wipe(testBuffer);testNewlines=0;testDiscard=false;
}

bool ValidTestText(const std::string& text,unsigned limit) {
    unsigned units=0;
    for(std::size_t offset=0;offset<text.size();) {
        const auto first=static_cast<unsigned char>(text[offset++]);
        std::uint32_t point=first;unsigned count=0;
        if(first<0x80) {}
        else if(first>=0xc2&&first<=0xdf){point=first&31;count=1;}
        else if(first>=0xe0&&first<=0xef){point=first&15;count=2;}
        else if(first>=0xf0&&first<=0xf4){point=first&7;count=3;}
        else return false;
        if(offset+count>text.size())return false;
        for(unsigned i=0;i<count;++i) {
            const auto next=static_cast<unsigned char>(text[offset++]);
            if((next&0xc0)!=0x80)return false;
            point=(point<<6)|(next&63);
        }
        if((count==1&&point<0x80)||(count==2&&point<0x800)||(count==3&&point<0x10000)||
           point>0x10ffff||(point>=0xd800&&point<=0xdfff)||point<0x20||
           (point>=0x7f&&point<=0x9f)||point==0x2028||point==0x2029)return false;
        units+=point>0xffff?2:1;
        if(units>limit)return false;
    }
    return !text.empty();
}

void PollTestInput() {
    std::vector<Event> received;
    unsigned generation=0;
    {
        std::lock_guard<std::mutex> lock(testMutex);
        if(testReader<0)return;
        char incoming[512];
        const ssize_t count=read(testReader,incoming,sizeof(incoming));
        if(count<=0)return;
        generation=testGeneration.load(std::memory_order_acquire);
        const bool enabled=testAllowed.load(std::memory_order_acquire)&&PrivateMarkerExists(testMarker);
        if(!enabled)ResetTestBuffer();
        for(ssize_t i=0;enabled&&i<count;++i) {
            const char byte=incoming[i];
            if(byte=='\n')++testNewlines;
            if(!testDiscard)testBuffer+=byte;
            if(testBuffer.size()>512){Wipe(testBuffer);testDiscard=true;}
            if(testNewlines==2) {
                if(!testDiscard) {
                    const auto separator=testBuffer.find('\n');
                    std::string user=testBuffer.substr(0,separator);
                    std::string password=testBuffer.substr(separator+1,testBuffer.size()-separator-2);
                    if(ValidTestText(user,19)&&ValidTestText(password,16)) {
                        Event name;name.type=EventType::Changed;name.field=Field::Username;name.text=std::move(user);received.push_back(std::move(name));
                        Event secret;secret.type=EventType::Changed;secret.field=Field::Password;secret.text=std::move(password);received.push_back(std::move(secret));
                    }
                    Wipe(user);Wipe(password);
                }
                ResetTestBuffer();
            }
        }
        volatile char* bytes=incoming;for(ssize_t i=0;i<count;++i)bytes[i]=0;
    }
    for(auto& event:received)Queue(std::move(event),generation);
}

} // namespace

Event::~Event(){Wipe(text);}

void BindLooper(ALooper* looper) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        if(looper!=boundLooper) {
            if(looper)ALooper_acquire(looper);
            if(boundLooper)ALooper_release(boundLooper);
            boundLooper=looper;
        }
        if(!looper){events.clear();keyboardVisible.store(false,std::memory_order_release);}
        else if(!events.empty())ALooper_wake(looper);
    }
    if(!looper)CloseTestInput();
}

bool Show(ANativeActivity* activity,Field field,const std::string& text,bool secret,int maxChars) {
    if(field<Field::Username || field>Field::CharacterName)return false;
    if(text.size()>1024 || maxChars<1 || maxChars>128)return false;
    JavaCall call(activity);if(!call.env || !call.type)return false;
    const jmethodID method=call.env->GetMethodID(call.type,"showTextInput","(ILjava/lang/String;ZI)V");
    if(!method)return call.Result("showTextInput") && false;
    jstring value=ToJava(call.env,text);
    if(!value)return call.Result("showTextInput") && false;
    call.env->CallVoidMethod(activity->clazz,method,static_cast<jint>(field),value,secret?JNI_TRUE:JNI_FALSE,static_cast<jint>(maxChars));
    call.env->DeleteLocalRef(value);
    return call.Result("showTextInput");
}
bool Hide(ANativeActivity* activity){JavaCall call(activity);return call.Empty("hideTextInput");}
bool Clear(ANativeActivity* activity) {
    testGeneration.fetch_add(1,std::memory_order_acq_rel);
    {std::lock_guard<std::mutex> lock(mutex);events.clear();}
    {std::lock_guard<std::mutex> lock(testMutex);ResetTestBuffer();}
    JavaCall call(activity);return call.Empty("clearTextInput");
}
bool Commit(ANativeActivity* activity){JavaCall call(activity);return call.Empty("commitTextInput");}

std::vector<Event> Drain(){PollTestInput();std::lock_guard<std::mutex> lock(mutex);std::vector<Event> result;result.swap(events);return result;}
bool KeyboardVisible(){return keyboardVisible.load(std::memory_order_acquire);}

std::string SavedLoginUser(ANativeActivity* activity,const std::string& server) {
    JavaCall call(activity);if(!call.env||!call.type)return {};
    auto* env=call.env;
    const auto method=env->GetMethodID(call.type,"savedLoginUser","(Ljava/lang/String;)Ljava/lang/String;");
    if(!method){call.Result("savedLoginUser");return {};}
    const auto scope=ToJava(env,server);
    if(!scope){call.Result("savedLoginUser");return {};}
    const auto user=static_cast<jstring>(env->CallObjectMethod(activity->clazz,method,scope));
    std::string result;
    if(call.Result("savedLoginUser")&&user)result=FromJava(env,user);
    if(user)env->DeleteLocalRef(user);
    env->DeleteLocalRef(scope);
    return result;
}

bool ReadSavedLogin(ANativeActivity* activity,const std::string& server,const std::string& username,std::string& password) {
    Wipe(password);
    JavaCall call(activity);if(!call.env||!call.type)return false;
    auto* env=call.env;
    const auto method=env->GetMethodID(call.type,"savedLoginPassword","(Ljava/lang/String;Ljava/lang/String;)[B");
    if(!method)return call.Result("savedLoginPassword")&&false;
    if(env->PushLocalFrame(4)<0)return call.Result("savedLoginPassword")&&false;
    const auto scope=ToJava(env,server),user=ToJava(env,username);
    if(scope&&user){
        const auto bytes=static_cast<jbyteArray>(env->CallObjectMethod(activity->clazz,method,scope,user));
        if(call.Result("savedLoginPassword")&&bytes){
            const auto length=env->GetArrayLength(bytes);
            std::array<jbyte,16> zero{};
            if(length>0&&length<=static_cast<jsize>(zero.size())){
                password.resize(length);
                env->GetByteArrayRegion(bytes,0,length,reinterpret_cast<jbyte*>(password.data()));
                if(!call.Result("savedLoginPassword"))Wipe(password);
                env->SetByteArrayRegion(bytes,0,length,zero.data());
            }
        }
    }
    env->PopLocalFrame(nullptr);
    if(!call.Result("savedLoginPassword"))Wipe(password);
    return !password.empty();
}

bool SaveLogin(ANativeActivity* activity,const std::string& server,const std::string& username,const std::string& password) {
    if(password.empty()||password.size()>16)return false;
    JavaCall call(activity);if(!call.env||!call.type)return false;
    auto* env=call.env;
    const auto method=env->GetMethodID(call.type,"saveLogin","(Ljava/lang/String;Ljava/lang/String;[B)Z");
    if(!method)return call.Result("saveLogin")&&false;
    if(env->PushLocalFrame(4)<0)return call.Result("saveLogin")&&false;
    const auto scope=ToJava(env,server),user=ToJava(env,username);
    const auto length=static_cast<jsize>(password.size());
    const auto bytes=env->NewByteArray(length);
    bool stored=false;
    if(scope&&user&&bytes){
        env->SetByteArrayRegion(bytes,0,length,reinterpret_cast<const jbyte*>(password.data()));
        if(call.Result("saveLogin"))stored=env->CallBooleanMethod(activity->clazz,method,scope,user,bytes)==JNI_TRUE;
        call.Result("saveLogin");
        std::array<jbyte,16> zero{};
        env->SetByteArrayRegion(bytes,0,length,zero.data());
    }
    env->PopLocalFrame(nullptr);
    return call.Result("saveLogin")&&stored;
}

bool ForgetLogin(ANativeActivity* activity) {
    JavaCall call(activity);if(!call.env||!call.type)return false;
    const auto method=call.env->GetMethodID(call.type,"forgetLogin","()Z");
    if(!method)return call.Result("forgetLogin")&&false;
    const auto removed=call.env->CallBooleanMethod(activity->clazz,method);
    return call.Result("forgetLogin")&&removed==JNI_TRUE;
}

bool ConfigureTestInput(ANativeActivity* activity) {
    CloseTestInput();
    if(!activity||!activity->internalDataPath)return false;
    JavaCall call(activity);if(!call.env||!call.type)return false;
    const jmethodID check=call.env->GetMethodID(call.type,"isDebuggable","()Z");
    if(!check)return call.Result("isDebuggable")&&false;
    const jboolean debug=call.env->CallBooleanMethod(activity->clazz,check);
    if(!call.Result("isDebuggable")||debug!=JNI_TRUE)return false;
    const std::string marker=std::string(activity->internalDataPath)+"/enable-auth-qa";
    if(!PrivateMarkerExists(marker))return false;
    const std::string fifo=std::string(activity->internalDataPath)+"/qa-auth-input";
    struct stat state{};
    if(lstat(fifo.c_str(),&state)<0) {
        if(errno!=ENOENT||mkfifo(fifo.c_str(),0600)!=0)return false;
        if(lstat(fifo.c_str(),&state)!=0)return false;
    }
    if(!S_ISFIFO(state.st_mode)||state.st_uid!=getuid()||(state.st_mode&0777)!=0600) {
        __android_log_print(ANDROID_LOG_ERROR,"M2Text","Private auth test input is not an owned 0600 FIFO");
        return false;
    }
    std::lock_guard<std::mutex> lock(testMutex);
    testReader=open(fifo.c_str(),O_RDONLY|O_NONBLOCK|O_CLOEXEC);
    if(testReader<0)return false;
    // Holding an empty writer prevents a no-writer FIFO from reporting EOF.
    // No data is written here; the test helper sends its secret through stdin.
    testKeepalive=open(fifo.c_str(),O_WRONLY|O_NONBLOCK|O_CLOEXEC);
    if(testKeepalive<0){close(testReader);testReader=-1;return false;}
    testMarker=marker;ResetTestBuffer();testAllowed.store(true,std::memory_order_release);return true;
}

bool TestInputEnabled(){return testAllowed.load(std::memory_order_acquire);}

void CloseTestInput() {
    testAllowed.store(false,std::memory_order_release);
    testGeneration.fetch_add(1,std::memory_order_acq_rel);
    std::lock_guard<std::mutex> lock(testMutex);
    if(testKeepalive>=0)close(testKeepalive);
    if(testReader>=0)close(testReader);
    testKeepalive=testReader=-1;testMarker.clear();ResetTestBuffer();
}

} // namespace m2::input

extern "C" JNIEXPORT void JNICALL Java_dev_metin2local_portable_GameActivity_nativeTextChanged(
        JNIEnv* env,jclass,jint field,jstring text,jint start,jint end,jint composingStart,jint composingEnd) {
    using namespace m2::input;
    if(field<static_cast<int>(Field::Username)||field>static_cast<int>(Field::CharacterName))return;
    Event event;event.type=EventType::Changed;event.field=static_cast<Field>(field);event.text=FromJava(env,text);
    if(env->ExceptionCheck()){env->ExceptionClear();return;}
    const int length=text?env->GetStringLength(text):0;
    event.selectionStart=std::clamp(static_cast<int>(start),0,length);event.selectionEnd=std::clamp(static_cast<int>(end),0,length);
    event.composingStart=composingStart>=0?std::clamp(static_cast<int>(composingStart),0,length):-1;
    event.composingEnd=composingEnd>=0?std::clamp(static_cast<int>(composingEnd),0,length):-1;
    Queue(std::move(event));
}
extern "C" JNIEXPORT void JNICALL Java_dev_metin2local_portable_GameActivity_nativeAction(JNIEnv*,jclass,jint action,jint field) {
    using namespace m2::input;
    if(action!=static_cast<int>(EventType::Next) && action!=static_cast<int>(EventType::Done) &&
       action!=static_cast<int>(EventType::Hidden) && action!=static_cast<int>(EventType::Background))return;
    Event event;event.type=static_cast<EventType>(action);
    event.field=(field>=static_cast<int>(Field::Username)&&field<=static_cast<int>(Field::CharacterName))?static_cast<Field>(field):Field::None;
    if(event.type==EventType::Background) {
        keyboardVisible.store(false,std::memory_order_release);
        testAllowed.store(false,std::memory_order_release);
        testGeneration.fetch_add(1,std::memory_order_acq_rel);
        std::lock_guard<std::mutex> lock(testMutex);ResetTestBuffer();
    }
    Queue(std::move(event));
}
extern "C" JNIEXPORT void JNICALL Java_dev_metin2local_portable_GameActivity_nativeImeChanged(JNIEnv*,jclass,jboolean visible,jint bottom) {
    using namespace m2::input;
    const bool showing=visible==JNI_TRUE;keyboardVisible.store(showing,std::memory_order_release);
    Event event;event.type=EventType::Insets;event.imeVisible=showing;event.imeBottomPx=showing?std::clamp(static_cast<int>(bottom),0,16384):0;
    Queue(std::move(event));
}
extern "C" JNIEXPORT void JNICALL Java_dev_metin2local_portable_GameActivity_nativeSystemInsets(JNIEnv*,jclass,jint left,jint top,jint right,jint bottom) {
    using namespace m2::input;Event event;event.type=EventType::SystemInsets;
    event.systemInsets={std::clamp(int(left),0,16384),std::clamp(int(top),0,16384),std::clamp(int(right),0,16384),std::clamp(int(bottom),0,16384)};
    Queue(std::move(event));
}
