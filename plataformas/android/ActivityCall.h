#pragma once
#include <android/log.h>
#include <android/native_activity.h>

namespace m2::android {
struct JavaCall {
    ANativeActivity* activity;
    JNIEnv* env=nullptr;
    jclass type=nullptr;
    bool attached=false;
    explicit JavaCall(ANativeActivity* value):activity(value) {
        if(!activity || !activity->vm || !activity->clazz)return;
        const jint result=activity->vm->GetEnv(reinterpret_cast<void**>(&env),JNI_VERSION_1_6);
        if(result==JNI_EDETACHED) {
            if(activity->vm->AttachCurrentThread(&env,nullptr)!=JNI_OK){env=nullptr;return;}
            attached=true;
        } else if(result!=JNI_OK){env=nullptr;return;}
        type=env->GetObjectClass(activity->clazz);
        if(env->ExceptionCheck()){env->ExceptionClear();type=nullptr;}
    }
    ~JavaCall() {
        if(env && type)env->DeleteLocalRef(type);
        if(attached)activity->vm->DetachCurrentThread();
    }
    bool Result(const char* method,const char* tag="M2Text") {
        if(!env)return false;
        if(env->ExceptionCheck()) {
            env->ExceptionClear();
            __android_log_print(ANDROID_LOG_ERROR,tag,"Java method failed: %s",method);
            return false;
        }
        return true;
    }
    bool Empty(const char* name) {
        if(!env || !type)return false;
        const jmethodID method=env->GetMethodID(type,name,"()V");
        if(!method)return Result(name) && false;
        env->CallVoidMethod(activity->clazz,method);
        return Result(name);
    }
};
} // namespace m2::android
