#pragma once
#include <android/native_activity.h>
#include <memory>
#include <cstdint>
#include <m2/input/WorldCamera.h>

namespace d3dlite { class Device; }

// Original resources and Python-produced layouts share one fitted logical
// canvas. Login and the four selection slots use real encrypted server data;
// the selected world connection loads one original terrain cell. Models,
// movement, inventory semantics and combat remain outside this phase.
class GameResources {
public:
    GameResources();
    ~GameResources();
    bool Init(d3dlite::Device& device, ANativeActivity* activity);
    void Term();
    void Resize(int width, int height, const ARect& content);
    void Draw(d3dlite::Device& device);
    void Input(int action, float x, float y);
    void Motion(m2::input::TouchAction action,int changedId,const std::vector<m2::input::TouchPoint>& touches,std::int64_t eventNs);
    bool Key(int key);
    void Pause();
    bool PollingNeeded() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
