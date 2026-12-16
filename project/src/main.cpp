// nfs_shift2 - ReXGlue Recompiled Project

#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

#include <rex/app/title_app.h>
#include <rex/gpu/graphics_system.h>
#include <rex/hid/input_system.h>
#include <rex/hid/pad.h>
#include <rex/input_keys.h>
#include <rex/logging/log_category.h>
#include <rex/platform.h>
#include <rex/result.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>
#include <rex/string/path.h>
#include <rex/ui/ui_system.h>
#include <rex/xam/content_manager.h>

#include "generated/default/nfs_shift2_init.h"

extern std::atomic<bool> g_shift2_skip_intro_movies;

namespace {

enum class ActiveInputMode : u8 {
  kUnknown,
  kKeyboard,
  kController,
};

constexpr std::string_view ModeLabel(ActiveInputMode mode) {
  switch (mode) {
    case ActiveInputMode::kKeyboard:
      return "Keyboard";
    case ActiveInputMode::kController:
      return "Controller";
    case ActiveInputMode::kUnknown:
      return "Unknown";
  }
  return "Unknown";
}

struct KeybindDefault {
  std::string_view setting;
  std::string_view binding;
};

// Shift 2: Unleashed racing + menu keyboard mapping for Xbox 360 user 0.
// Menus navigate via Left Stick (W/S/A/D and Arrow keys) or D-Pad (Numpad 8/2/4/6, Shift+Arrows),
// confirm with Space/Return, and go back with Backspace/N.
// Driving uses W/Up (throttle), S/Down (brake/reverse), A/Left & D/Right (steer),
// Space (handbrake), N (nitrous), Q/E (shift down/up), C/V (camera/look back).
constexpr auto kShift2Keybinds = std::to_array<KeybindDefault>({
    {"hid.keybind_right_trigger", "W,Up"},
    {"hid.keybind_left_trigger", "S,Down"},
    {"hid.keybind_lstick_left", "A,Left"},
    {"hid.keybind_lstick_right", "D,Right"},
    {"hid.keybind_lstick_up", "W,Up"},
    {"hid.keybind_lstick_down", "S,Down"},
    {"hid.keybind_a", "Space,Return"},
    {"hid.keybind_b", "Backspace,N"},
    {"hid.keybind_x", "Q,Z"},
    {"hid.keybind_y", "E,R"},
    {"hid.keybind_left_shoulder", "C,1"},
    {"hid.keybind_right_shoulder", "V,3"},
    {"hid.keybind_lstick_press", "F"},
    {"hid.keybind_rstick_up", "I"},
    {"hid.keybind_rstick_down", "K"},
    {"hid.keybind_rstick_left", "J"},
    {"hid.keybind_rstick_right", "L"},
    {"hid.keybind_rstick_press", "U"},
    {"hid.keybind_dpad_up", "Numpad8,Shift+Up"},
    {"hid.keybind_dpad_down", "Numpad2,Shift+Down"},
    {"hid.keybind_dpad_left", "Numpad4,Shift+Left"},
    {"hid.keybind_dpad_right", "Numpad6,Shift+Right"},
    {"hid.keybind_back", "Tab"},
    {"hid.keybind_start", "P,Escape"},
    {"hid.keybind_guide", ""},
});

// Mapped driving/menu keys polled lock-free on the UI thread to auto-switch
// back from Controller -> Keyboard without triggering on overlay hotkeys (F3 / Backtick).
constexpr auto kSwitchTriggerKeys = std::to_array<rex::VirtualKey>({
    rex::VirtualKey::kW,       rex::VirtualKey::kA,       rex::VirtualKey::kS,
    rex::VirtualKey::kD,       rex::VirtualKey::kUp,      rex::VirtualKey::kDown,
    rex::VirtualKey::kLeft,    rex::VirtualKey::kRight,   rex::VirtualKey::kSpace,
    rex::VirtualKey::kReturn,  rex::VirtualKey::kBack,    rex::VirtualKey::kEscape,
    rex::VirtualKey::kTab,     rex::VirtualKey::kQ,       rex::VirtualKey::kE,
    rex::VirtualKey::kR,       rex::VirtualKey::kZ,       rex::VirtualKey::kN,
    rex::VirtualKey::kC,       rex::VirtualKey::kV,       rex::VirtualKey::kF,
    rex::VirtualKey::kP,       rex::VirtualKey::kI,       rex::VirtualKey::kJ,
    rex::VirtualKey::kK,       rex::VirtualKey::kL,       rex::VirtualKey::kU,
    rex::VirtualKey::k1,       rex::VirtualKey::k3,       rex::VirtualKey::kNumpad2,
    rex::VirtualKey::kNumpad4, rex::VirtualKey::kNumpad6, rex::VirtualKey::kNumpad8,
});

bool IsMappedKeyDown(const rex::hid::IInputSystem& input) {
  for (const rex::VirtualKey key : kSwitchTriggerKeys) {
    if (input.IsKeyDown(key)) {
      return true;
    }
  }
  return false;
}

bool IsPadNonNeutral(const rex::hid::PadState& state) {
  constexpr u8 kTriggerThreshold = 30;
  constexpr i32 kThumbThreshold = 7849;
  if (state.buttons != 0 || state.left_trigger >= kTriggerThreshold ||
      state.right_trigger >= kTriggerThreshold) {
    return true;
  }
  return std::abs(static_cast<i32>(state.thumb_lx)) >= kThumbThreshold ||
         std::abs(static_cast<i32>(state.thumb_ly)) >= kThumbThreshold ||
         std::abs(static_cast<i32>(state.thumb_rx)) >= kThumbThreshold ||
         std::abs(static_cast<i32>(state.thumb_ry)) >= kThumbThreshold;
}

class Shift2Settings final : public rex::SettingOwner {
 public:
  Shift2Settings() : SettingOwner("shift2_input") {}

  REX_SETTING(bool, auto_switch, true,
              "Automatically switch between keyboard and controller mappings");
  REX_SETTING(bool, skip_intro_movies, true,
              "Skip full-screen intro/cutscene .bik videos while keeping UI FEMovies");
  REX_SETTING(std::string, dlc_dir, "dlc",
              "Directory scanned on launch for Shift 2 Xbox 360 DLC STFS packages (00000002)");
  REX_SETTING(std::string, script, "",
              "Test script of timed button presses, in seconds since start. "
              "\"20:start,26:a,40-60:rt\" presses START at 20 s, A at 26 s and holds throttle from "
              "40 to 60 s. Buttons: a b x y start back up down left right lb rb lt rt");
};

struct ScriptStep {
  double start;
  double end;
  rex::VirtualKey key;
  std::string_view name;
  bool down = false;
};

struct ScriptButton {
  std::string_view name;
  rex::VirtualKey key;
};

constexpr auto kScriptButtons = std::to_array<ScriptButton>({
    {"a", rex::VirtualKey::kSpace},  {"b", rex::VirtualKey::kBack},  {"x", rex::VirtualKey::kQ},
    {"y", rex::VirtualKey::kE},      {"start", rex::VirtualKey::kP}, {"back", rex::VirtualKey::kTab},
    {"up", rex::VirtualKey::kUp},    {"down", rex::VirtualKey::kDown},
    {"left", rex::VirtualKey::kA},   {"right", rex::VirtualKey::kD},
    {"lb", rex::VirtualKey::kC},     {"rb", rex::VirtualKey::kV},
    {"lt", rex::VirtualKey::kS},     {"rt", rex::VirtualKey::kW},
});

std::vector<ScriptStep> ParseScript(std::string_view text) {
  std::vector<ScriptStep> steps;
  size_t i = 0;
  const auto is_separator = [](char c) { return c == ' ' || c == ',' || c == ';'; };
  while (i < text.size()) {
    while (i < text.size() && is_separator(text[i])) ++i;
    size_t j = i;
    while (j < text.size() && !is_separator(text[j])) ++j;
    if (j == i) break;
    const std::string_view step = text.substr(i, j - i);
    i = j;
    const size_t colon = step.find(':');
    bool ok = colon != std::string_view::npos;
    double start = 0.0, end = 0.0;
    const ScriptButton* button = nullptr;
    if (ok) {
      const std::string times(step.substr(0, colon));
      const std::string_view name = step.substr(colon + 1);
      for (const ScriptButton& b : kScriptButtons) {
        if (b.name == name) button = &b;
      }
      char* stop = nullptr;
      start = std::strtod(times.c_str(), &stop);
      if (stop == times.c_str()) {
        ok = false;
      } else if (*stop == '-') {
        end = std::strtod(stop + 1, &stop);
      } else {
        end = start + 0.25;
      }
      ok = ok && button != nullptr && end > start;
    }
    if (!ok) {
      REXHID_WARN("shift2_input.script: ignoring step \"{}\"", step);
      continue;
    }
    steps.push_back({start, end, button->key, button->name});
  }
  return steps;
}

void InstallMissingDlcPackages(rex::xam::IContentManager& content_manager,
                               const std::filesystem::path& dlc_dir) {
  std::error_code ec;
  if (dlc_dir.empty() || !std::filesystem::exists(dlc_dir, ec)) {
    return;
  }

  std::unordered_set<std::string> installed_names;
  for (const auto& pkg : content_manager.ListInstalledPackages()) {
    installed_names.insert(pkg.data.GetFileName());
  }

  for (std::filesystem::recursive_directory_iterator it(
           dlc_dir, std::filesystem::directory_options::skip_permission_denied, ec);
       !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
    const auto& entry = *it;
    if (!entry.is_regular_file(ec)) {
      continue;
    }
    const std::filesystem::path path = entry.path();
    // Skip title updates (000B0000); mount only marketplace DLC packages (00000002).
    if (path.parent_path().filename() != "00000002") {
      continue;
    }
    const std::string name = rex::string::PathToUTF8(path.filename());
    if (installed_names.contains(name)) {
      continue;
    }
    auto res = content_manager.InstallContent(
        path, rex::xam::InstallOptions{.require_running_title = true, .extract = true});
    if (res) {
      installed_names.insert(name);
      REXSYS_INFO("Installed Shift 2 DLC package: {}", name);
    } else {
      REXSYS_WARN("Skipping DLC package '{}': {}", name, res.error().message);
    }
  }
}

}  // namespace

class NfsShift2App : public rex::app::TitleApp {
 public:
  NfsShift2App() : TitleApp("nfs_shift2", GetRecompiledModule()) {}

 protected:
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    REX_TRY_VOID(settings.Register(shift2_settings_));
    REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, "title.game_root",
                                  "game"));
    REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, "title.update_root",
                                  "update"));
    REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, "app.user_root",
                                  "user"));
#if REX_PLATFORM_WIN32
    REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, "gpu.driver", "d3d12"));
    REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, "hid.drivers", "sdl3,xinput"));
#else
    REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, "gpu.driver", "vulkan"));
    REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, "hid.drivers", "sdl3"));
#endif
    REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, "hid.mnk_mode", "true"));
    for (const auto& kb : kShift2Keybinds) {
      REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, kb.setting, kb.binding));
    }
    return rex::Ok();
  }

  rex::Result<void> OnInit() override {
    g_shift2_skip_intro_movies.store(shift2_settings_.skip_intro_movies.Get(),
                                     std::memory_order_relaxed);
    auto& hid = GetInput().GetSettings();
    const auto layer = hid.mnk_mode.GetLayer();
    respect_explicit_override_ = layer > rex::SettingLayer::kTitle;
    if (!respect_explicit_override_) {
      const bool has_pad = GetInput().GetPadInfo(0).has_value();
      had_physical_pad_ = has_pad;
      const ActiveInputMode initial =
          has_pad ? ActiveInputMode::kController : ActiveInputMode::kKeyboard;
      requested_mode_.store(initial, std::memory_order_relaxed);
      ApplyInputMode(initial, "startup detection");
      StartMonitorThread();
    } else {
      const ActiveInputMode initial =
          hid.mnk_mode.Get() ? ActiveInputMode::kKeyboard : ActiveInputMode::kController;
      active_mode_.store(initial, std::memory_order_relaxed);
      requested_mode_.store(initial, std::memory_order_relaxed);
      REXHID_INFO("Input mode locked by config/CLI override: {}", ModeLabel(initial));
    }
    return rex::Ok();
  }

  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& title) override {
    REX_TRY_VOID(TitleApp::OnTitleLaunch(title));
    InstallMissingDlcPackages(title.GetContentManager(),
                              rex::string::to_path(shift2_settings_.dlc_dir.Get()));
    return rex::Ok();
  }

  void OnRun() override {
    if (rex::app::IsShutdownRequested()) {
      return;
    }
    auto last_report = std::chrono::steady_clock::now();
    const auto run_start = last_report;
    script_ = ParseScript(shift2_settings_.script.Get());
    if (!script_.empty()) {
      REXHID_INFO("shift2_input.script: {} steps", script_.size());
    }
    while (RunFrame()) {
      RunScript(std::chrono::duration<double>(std::chrono::steady_clock::now() - run_start).count());
      SyncModeOnUIThread();
      const auto now = std::chrono::steady_clock::now();
      if (now - last_report >= std::chrono::seconds(2)) {
        last_report = now;
        const rex::gpu::FrameStats stats = GetGraphics().GetFrameStats();
        REXHID_INFO("perf: {:.0f} fps, {:.1f} ms per frame, {} frames", stats.fps,
                    stats.frame_time_ms, stats.frame_count);
      }
    }
  }

  void OnStop() override {
    StopMonitorThread();
    TitleApp::OnStop();
  }

 private:
  void RunScript(double seconds) {
    for (ScriptStep& step : script_) {
      const bool want = seconds >= step.start && seconds < step.end;
      if (want == step.down) {
        continue;
      }
      step.down = want;
      rex::InputEvent event;
      event.type = want ? rex::InputEvent::Type::kKeyDown : rex::InputEvent::Type::kKeyUp;
      event.key = step.key;
      GetInput().OnInputEvent(event);
    }
  }

  // Never call locking InputSystem methods (GetPadInfo / GetState) from the UI thread while
  // guest threads are running (SDL3InputDriver::Pump calls RunOnUIThread, causing AB-BA deadlock).
  void StartMonitorThread() {
    stop_monitor_.store(false, std::memory_order_relaxed);
    monitor_done_.store(false, std::memory_order_relaxed);
    monitor_thread_ = std::thread([this]() { MonitorLoop(); });
  }

  void StopMonitorThread() {
    if (!monitor_thread_.joinable()) {
      return;
    }
    stop_monitor_.store(true, std::memory_order_relaxed);
    while (!monitor_done_.load(std::memory_order_acquire)) {
      if (!RunFrame()) {
        break;
      }
    }
    monitor_thread_.join();
  }

  void MonitorLoop() {
    auto& input = GetInput();
    while (!stop_monitor_.load(std::memory_order_relaxed)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      if (stop_monitor_.load(std::memory_order_relaxed)) {
        break;
      }
      if (respect_explicit_override_ || !shift2_settings_.auto_switch.Get()) {
        continue;
      }

      const bool has_pad = input.GetPadInfo(0).has_value();
      if (has_pad != had_physical_pad_) {
        had_physical_pad_ = has_pad;
        RequestMode(has_pad ? ActiveInputMode::kController : ActiveInputMode::kKeyboard);
        continue;
      }

      if (!has_pad) {
        if (active_mode_.load(std::memory_order_relaxed) != ActiveInputMode::kKeyboard) {
          RequestMode(ActiveInputMode::kKeyboard);
        }
        continue;
      }

      if (active_mode_.load(std::memory_order_relaxed) == ActiveInputMode::kKeyboard &&
          !IsMappedKeyDown(input)) {
        if (auto reading = input.GetState(0); reading && IsPadNonNeutral(reading->state)) {
          RequestMode(ActiveInputMode::kController);
        }
      }
    }
    monitor_done_.store(true, std::memory_order_release);
  }

  void RequestMode(ActiveInputMode mode) {
    requested_mode_.store(mode, std::memory_order_release);
    if (rex::ui::IUISystem* ui = FindUI()) {
      ui->PostTask([]() {});
    }
  }

  void SyncModeOnUIThread() {
    if (respect_explicit_override_ || !shift2_settings_.auto_switch.Get()) {
      return;
    }
    auto& input = GetInput();
    if (GetUI().IsFocused() && IsMappedKeyDown(input)) {
      if (active_mode_.load(std::memory_order_relaxed) != ActiveInputMode::kKeyboard) {
        requested_mode_.store(ActiveInputMode::kKeyboard, std::memory_order_relaxed);
        ApplyInputMode(ActiveInputMode::kKeyboard, "keyboard input detected");
      }
      return;
    }

    const ActiveInputMode desired = requested_mode_.load(std::memory_order_acquire);
    if (desired != ActiveInputMode::kUnknown &&
        desired != active_mode_.load(std::memory_order_relaxed)) {
      const char* reason = (desired == ActiveInputMode::kController)
                               ? "controller active/connected"
                               : "no controller / disconnected";
      ApplyInputMode(desired, reason);
    }
  }

  void ApplyInputMode(ActiveInputMode next, std::string_view reason) {
    if (next == active_mode_.load(std::memory_order_relaxed)) {
      return;
    }
    auto& hid = GetInput().GetSettings();
    const bool enable_mnk = (next == ActiveInputMode::kKeyboard);
    if (auto res = hid.mnk_mode.Set(rex::SettingLayer::kRuntime, enable_mnk); !res) {
      REXHID_WARN("Failed to switch hid.mnk_mode ({}): {}", reason, res.error().message);
      return;
    }
    if (enable_mnk && hid.mnk_passthrough.Get()) {
      (void)hid.mnk_passthrough.Set(rex::SettingLayer::kRuntime, false);
    }
    active_mode_.store(next, std::memory_order_release);
    REXHID_INFO("Active input mode switched to {} ({})", ModeLabel(next), reason);

    if (rex::ui::IUISystem* ui = FindUI(); ui && ui->HasWindow()) {
      const std::string title =
          enable_mnk ? "Shift 2: Unleashed [Keyboard]" : "Shift 2: Unleashed [Controller]";
      (void)ui->GetSettings().title.Set(rex::SettingLayer::kRuntime, title);
    }
  }

  Shift2Settings shift2_settings_;
  std::vector<ScriptStep> script_;
  std::atomic<ActiveInputMode> active_mode_{ActiveInputMode::kUnknown};
  std::atomic<ActiveInputMode> requested_mode_{ActiveInputMode::kUnknown};
  std::atomic<bool> stop_monitor_{false};
  std::atomic<bool> monitor_done_{true};
  std::thread monitor_thread_;
  bool had_physical_pad_ = false;
  bool respect_explicit_override_ = false;
};

REX_TITLE_APP(NfsShift2App)
