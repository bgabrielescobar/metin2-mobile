#pragma once

#include <android/looper.h>
#include <android/native_activity.h>
#include <string>
#include <vector>
#include <array>

namespace m2::input {

enum class Field : int { None=0, Username=1, Password=2, Chat=3, InventorySearch=4, CharacterName=5, WhisperPeer=6, WhisperBody=7, GuildName=8, Yang=9, ShopTitle=10, StorageKey=11, QuestAnswer=12 };
enum class EventType : int { Changed=0, Next=1, Done=2, Hidden=3, Insets=4, Background=5, SystemInsets=6 };

struct Event {
    EventType type=EventType::Changed;
    Field field=Field::None;
    std::string text;
    // Android Editable indices, in UTF-16 code units (not UTF-8 byte offsets).
    int selectionStart=-1,selectionEnd=-1;
    int composingStart=-1,composingEnd=-1;
    int imeBottomPx=0;
    bool imeVisible=false;
    std::array<int,4> systemInsets{};

    Event()=default;
    Event(const Event&)=default;
    Event& operator=(const Event&)=default;
    Event(Event&&) noexcept=default;
    Event& operator=(Event&&) noexcept=default;
    ~Event();
};

// Bind for the lifetime of android_main. JNI callbacks wake this looper even
// while the IME owns window focus. Pass nullptr before destroying the app.
void BindLooper(ALooper* looper);

// These methods may be called from the native app thread. They attach that
// thread to Java when needed and post editor changes to the Android UI thread.
// A true result means that the Java call was accepted, not that the keyboard
// is already visible; actual visibility is reported through Insets events.
bool Show(ANativeActivity* activity,Field field,const std::string& text,bool secret,int maxChars);
bool Hide(ANativeActivity* activity);
bool Clear(ANativeActivity* activity);
// Finishes composition and queues Changed followed by Done before hiding.
bool Commit(ANativeActivity* activity);

std::vector<Event> Drain();
bool KeyboardVisible();

std::string SavedLoginUser(ANativeActivity* activity,const std::string& server);
bool ReadSavedLogin(ANativeActivity* activity,const std::string& server,const std::string& username,std::string& password);
bool SaveLogin(ANativeActivity* activity,const std::string& server,const std::string& username,const std::string& password);
bool ForgetLogin(ANativeActivity* activity);

// Debug app-only test bridge. It remains disabled without the private marker
// files/enable-auth-qa. Credentials pass through a 0600 FIFO, never a regular
// file or command-line argument. Drain polls it and emits Changed events only.
bool ConfigureTestInput(ANativeActivity* activity);
bool TestInputEnabled();
void CloseTestInput();

} // namespace m2::input
