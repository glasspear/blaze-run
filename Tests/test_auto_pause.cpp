#include <cassert>
#include <cstdio>

#include "AutoPause.hpp"

int main()
{
    // 1. Disabled: never pauses or resumes.
    {
        AutoPause ap;
        for (int i = 0; i < 10; ++i) {
            assert(ap.tick(false, true, false, true, true, 0.0f) == AutoPause::Action::None);
        }
        assert(!ap.isAutoPaused());
    }

    // 2. Requires 4 consecutive slow ticks to auto-pause.
    {
        AutoPause ap;
        assert(ap.tick(true, true, false, true, true, 0.2f) == AutoPause::Action::None);
        assert(ap.tick(true, true, false, true, true, 0.3f) == AutoPause::Action::None);
        assert(ap.tick(true, true, false, true, true, 0.1f) == AutoPause::Action::None);
        assert(ap.tick(true, true, false, true, true, 0.0f) == AutoPause::Action::Pause);
        assert(ap.isAutoPaused());

        // Requires 2 consecutive moving ticks to auto-resume.
        assert(ap.tick(true, true, true, true, true, 2.5f) == AutoPause::Action::None);
        assert(ap.tick(true, true, true, true, true, 2.8f) == AutoPause::Action::Resume);
        assert(!ap.isAutoPaused());
    }

    // 3. Slow steep trail hike (0.8 m/s) must NOT pause.
    {
        AutoPause ap;
        for (int i = 0; i < 20; ++i) {
            assert(ap.tick(true, true, false, true, true, 0.8f) == AutoPause::Action::None);
        }
        assert(!ap.isAutoPaused());
    }

    // 4. Manual pause must NEVER auto-resume.
    {
        AutoPause ap;
        ap.onManualPause();
        for (int i = 0; i < 10; ++i) {
            assert(ap.tick(true, true, true, true, true, 3.5f) == AutoPause::Action::None);
        }
    }

    // 5. Workouts & intervals suppress auto-pause (allowAutoPause = false).
    {
        AutoPause ap;
        for (int i = 0; i < 10; ++i) {
            assert(ap.tick(true, false, false, true, true, 0.0f) == AutoPause::Action::None);
        }
    }

    // 6. Invalid GPS / speed resets hold counters.
    {
        AutoPause ap;
        assert(ap.tick(true, true, false, true, true, 0.0f) == AutoPause::Action::None);
        assert(ap.tick(true, true, false, true, true, 0.0f) == AutoPause::Action::None);
        assert(ap.tick(true, true, false, true, true, 0.0f) == AutoPause::Action::None);
        assert(ap.tick(true, true, false, false, true, 0.0f) == AutoPause::Action::None);
        assert(ap.tick(true, true, false, true, true, 0.0f) == AutoPause::Action::None);
        assert(!ap.isAutoPaused());
    }

    std::puts("All AutoPause tests PASSED.");
    return 0;
}
