#pragma once

#include <chrono>
#include <optional>

namespace m2::input {

class LeaveCountdown {
public:
    using Clock=std::chrono::steady_clock;
    static constexpr int DurationSeconds=60;

    bool IsOpen()const{return deadline_.has_value();}
    void Open(Clock::time_point now=Clock::now()){
        if(!deadline_)deadline_=now+std::chrono::seconds(DurationSeconds);
    }
    void Close(){deadline_.reset();}
    int SecondsRemaining(Clock::time_point now=Clock::now())const{
        if(!deadline_||now>=*deadline_)return 0;
        return static_cast<int>(std::chrono::ceil<std::chrono::seconds>(*deadline_-now).count());
    }

private:
    std::optional<Clock::time_point> deadline_;
};

} // namespace m2::input
