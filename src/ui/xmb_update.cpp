// System update (OTA) for the XMB: checking GitHub and downloading the
// package run on update_thread_, so the screen keeps drawing and shows the
// download progress (size of the partial file against the release asset
// size). Installing the package happens after PortalOS exits, in
// runportal.sh, with its own progress screen (--ota-ui).

#include <algorithm>
#include <cstdio>
#include <filesystem>

#include "core/i18n.hpp"
#include "ui/style.hpp"
#include "ui/xmb.hpp"

namespace portal {

void XmbApp::start_update_task(bool download) {
  if (update_task_.load() != kUpdateIdle) return;
  if (update_thread_.joinable()) update_thread_.join();
  update_task_done_.store(false);
  update_dl_bytes_ = 0;
  update_poll_timer_ = 0.0f;
  update_task_.store(download ? kUpdateDownloading : kUpdateChecking);
  const UpdateInfo info = update_info_;
  const std::string root = cfg_.data_root;
  const std::string repo = cfg_.update_repo;
  update_thread_ = std::thread([this, download, info, root, repo]() {
    UpdateInfo result = info;
    std::string msg;
    bool staged = false;
    if (download) {
      staged = download_and_stage_update(info, root, msg);
    } else {
      result = check_github_update(repo);
    }
    {
      std::lock_guard<std::mutex> lock(update_mutex_);
      update_result_ = result;
      update_msg_ = msg;
      update_staged_ = staged;
    }
    update_task_done_.store(true);
  });
}

bool XmbApp::poll_update_task(float dt) {
  const int task = update_task_.load();
  if (task == kUpdateIdle) return false;
  if (task == kUpdateDownloading) {
    update_poll_timer_ -= dt;
    if (update_poll_timer_ <= 0.0f) {
      update_poll_timer_ = 0.25f;
      std::error_code ec;
      const auto sz = std::filesystem::file_size(ota_partial_download_path(cfg_.data_root), ec);
      if (!ec) update_dl_bytes_ = static_cast<long long>(sz);
    }
  }
  if (!update_task_done_.load()) return false;

  if (update_thread_.joinable()) update_thread_.join();
  update_task_done_.store(false);
  update_task_.store(kUpdateIdle);
  std::lock_guard<std::mutex> lock(update_mutex_);
  if (task == kUpdateChecking) {
    update_info_ = update_result_;
    show_toast(update_info_.available
                   ? ("Update: v" + update_info_.latest_version)
                   : (update_info_.error.empty() ? std::string(tr(cfg_.language, "upd.uptodate"))
                                                 : update_info_.error));
    return false;
  }
  if (!update_staged_) {
    show_toast(update_msg_);
    return false;
  }
  return true;
}

void XmbApp::draw_update_task(Renderer& r, float x, float y, float w) {
  const int task = update_task_.load();
  if (task == kUpdateIdle) return;
  const Color4 white{1.0f, 1.0f, 1.0f, 0.95f};
  const Color4 muted{0.80f, 0.80f, 0.80f, 0.92f};
  if (task == kUpdateChecking) {
    const int dots = static_cast<int>(time_sec_ * 2.5f) % 4;
    r.draw_text(std::string(tr(cfg_.language, "upd.checking")) + std::string(dots, '.'), x, y, 19,
                white);
    return;
  }

  const long long total = update_info_.asset_size;
  const bool known = total > 0;
  const bool verifying = known && update_dl_bytes_ >= total;
  const float pct = known ? std::clamp(static_cast<float>(update_dl_bytes_) / total, 0.0f, 1.0f)
                          : 0.0f;
  r.draw_text(tr(cfg_.language, verifying ? "upd.verifying" : "upd.downloading"), x, y, 19, white);
  char buf[64];
  if (known) {
    std::snprintf(buf, sizeof(buf), "%.1f / %.1f MB", update_dl_bytes_ / 1048576.0,
                  total / 1048576.0);
  } else {
    std::snprintf(buf, sizeof(buf), "%.1f MB", update_dl_bytes_ / 1048576.0);
  }
  r.draw_text(buf, x + w, y, 19, muted, false, true);

  const float bar_y = y + 32.0f;
  const float bar_h = 22.0f;
  r.draw_rounded_rect(x, bar_y, w, bar_h, 11.0f, {0.0f, 0.0f, 0.0f, 0.35f});
  const Color4 fill = theme_glow_color(current_theme_, cfg_.monthly_colors, 0.92f);
  if (known) {
    r.draw_rounded_rect(x, bar_y, std::max(bar_h, w * pct), bar_h, 11.0f, fill);
  } else {
    // Size unknown: a block that sweeps across the bar.
    const float phase = std::fmod(time_sec_ * 0.5f, 1.0f);
    r.draw_rounded_rect(x + phase * (w - 120.0f), bar_y, 120.0f, bar_h, 11.0f, fill);
  }
  r.draw_text(tr(cfg_.language, "upd.wait_dl"), x, bar_y + 34.0f, 16, {1.0f, 0.85f, 0.55f, 0.95f});
}

}  // namespace portal
