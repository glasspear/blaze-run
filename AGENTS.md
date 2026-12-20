# Blaze Run (`blaze-run`)

Companion UNA Watch Activity app forked from `una-sdk/Examples/Apps/RunLVGL`, adding offline `.uroute` corridor maps, heading-up navigation, turn-by-turn popup cues, off-course alerts, and silent-by-default buzzer behavior with distinct haptic feedback.

- **App Name:** Blaze Run
- **App ID:** `C50AB15D9FDC197B`
- **Type:** `Activity`
- **Shared routes directory:** `/Apps/SharedData/routes/` (`../SharedData/routes/` on watch)
- **Upstream rebase workflow:**
  - `upstream-runlvgl` tracks verbatim `una-sdk/Examples/Apps/RunLVGL/`.
  - All Blaze Run changes on `main` live in isolated `Nav*` files or minimal `// [BLAZE-RUN]` hooks.
  - Run `./scripts/sync_upstream.sh`, then `git rebase upstream-runlvgl` to pull SDK updates.
