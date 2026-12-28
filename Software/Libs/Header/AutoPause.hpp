/**
 ******************************************************************************
 * @file    AutoPause.hpp
 * @brief   [BLAZE-RUN] Hysteresis-based GPS auto-pause for free runs.
 ******************************************************************************
 */

#ifndef AUTO_PAUSE_HPP
#define AUTO_PAUSE_HPP

#include <cstdint>

class AutoPause {
public:
    static constexpr float   kPauseSpeedMs    = 0.55f; // ~2.0 km/h (stopped)
    static constexpr float   kResumeSpeedMs   = 1.10f; // ~4.0 km/h (moving)
    static constexpr uint8_t kPauseHoldTicks  = 4;     // 4 consecutive slow ticks
    static constexpr uint8_t kResumeHoldTicks = 2;     // 2 consecutive moving ticks

    enum class Action : uint8_t {
        None = 0,
        Pause,
        Resume
    };

    void reset()
    {
        mAutoPaused = false;
        mSlowTicks  = 0;
        mFastTicks  = 0;
    }

    void onManualPause()
    {
        // Manual pauses must never be auto-resumed.
        mAutoPaused = false;
        mSlowTicks  = 0;
        mFastTicks  = 0;
    }

    void onManualResume()
    {
        mAutoPaused = false;
        mSlowTicks  = 0;
        mFastTicks  = 0;
    }

    bool isAutoPaused() const { return mAutoPaused; }

    Action tick(bool enabled,
                bool allowAutoPause,
                bool isPaused,
                bool gpsFix,
                bool speedValid,
                float speedMs)
    {
        if (!enabled || !allowAutoPause) {
            if (mAutoPaused && isPaused) {
                mAutoPaused = false;
            }
            mSlowTicks = 0;
            mFastTicks = 0;
            return Action::None;
        }

        if (!gpsFix || !speedValid) {
            mSlowTicks = 0;
            mFastTicks = 0;
            return Action::None;
        }

        if (!isPaused) {
            mFastTicks = 0;
            if (speedMs < kPauseSpeedMs) {
                if (mSlowTicks < kPauseHoldTicks) {
                    ++mSlowTicks;
                }
                if (mSlowTicks >= kPauseHoldTicks) {
                    mAutoPaused = true;
                    mSlowTicks  = 0;
                    return Action::Pause;
                }
            } else {
                mSlowTicks = 0;
            }
            return Action::None;
        }

        // Only auto-resume if AutoPause itself triggered this pause.
        if (!mAutoPaused) {
            mSlowTicks = 0;
            mFastTicks = 0;
            return Action::None;
        }

        mSlowTicks = 0;
        if (speedMs >= kResumeSpeedMs) {
            if (mFastTicks < kResumeHoldTicks) {
                ++mFastTicks;
            }
            if (mFastTicks >= kResumeHoldTicks) {
                mAutoPaused = false;
                mFastTicks  = 0;
                return Action::Resume;
            }
        } else {
            mFastTicks = 0;
        }

        return Action::None;
    }

private:
    bool    mAutoPaused = false;
    uint8_t mSlowTicks  = 0;
    uint8_t mFastTicks  = 0;
};

#endif // AUTO_PAUSE_HPP
