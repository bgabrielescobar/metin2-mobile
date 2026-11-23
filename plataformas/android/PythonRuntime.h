#pragma once
#include <android/native_activity.h>
#include <memory>
#include <string>
#include <vector>

struct PythonUiNode {
    std::string name,type,text,image,defaultImage,overImage,downImage;
    std::string horizontalAlign,verticalAlign,textHorizontalAlign,textVerticalAlign,allAlign;
    float x=0,y=0,width=0,height=0,xScale=1,yScale=1;
    bool secret=false;
    int inputLimit=0;
    std::vector<PythonUiNode> children;
};

// Owned by android_main, independently of EGL surfaces. All calls use that
// same native thread; no interpreter or borrowed PyObject escapes into drawing.
class PythonRuntime {
public:
    PythonRuntime();
    ~PythonRuntime();
    bool Initialize(ANativeActivity* activity);
    void Shutdown();
    bool Ready() const;
    const std::string& Error() const;
    const PythonUiNode& LoginLayout() const;
    const PythonUiNode& SelectLayout() const;
    static PythonRuntime* Active();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
