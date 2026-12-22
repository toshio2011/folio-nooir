#include "SyncV1EnrollmentActivity.h"

#include <Memory.h>
#include <WiFi.h>

#include "activities/home/FileBrowserActivity.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "network/NearbyVerifiedReceive.h"
#include "network/SyncV1Enrollment.h"
#include "network/SyncV1FileGrantService.h"
#include "network/PluginHubSession.h"
#include "sync/SyncV1DeviceApply.h"

void SyncV1EnrollmentActivity::onEnter() {
  Activity::onEnter();
  if (!SyncV1Enrollment::profile()) status_ = StrId::STR_SYNC_V1_UNPROVISIONED;
  requestUpdate();
}

void SyncV1EnrollmentActivity::onExit() {
  menu_.dismiss();
  if (ownsWifi_) {
    SyncV1Enrollment::disconnect();
    WiFi.disconnect(false);
    WiFi.mode(WIFI_OFF);
  }
  Activity::onExit();
}

void SyncV1EnrollmentActivity::showMenu() {
  const auto* profile = SyncV1Enrollment::profile();
  const auto* active = SyncV1Enrollment::session();
  std::vector<std::string> labels{I18N.get(status_)};
  std::vector<Action> actions{Action::None};
  const auto add = [&](const char* label, Action action) {
    labels.emplace_back(label);
    actions.push_back(action);
  };
  if (profile && profile->host) {
    add(profile->host, Action::None);
    if (!active) add(tr(STR_SYNC_V1_PAIR), Action::Pair);
  }
  if (active) {
    if (active->mayPull || active->mayReceiveFileGrants) add(tr(STR_SYNC_V1_PULL), Action::Pull);
    if (active->mayWriteFiles) add(tr(STR_SYNC_V1_UPLOAD), Action::Upload);
    add(tr(STR_SYNC_V1_DISCONNECT), Action::Disconnect);
  }
  add(tr(STR_BACK), Action::Exit);
  const int back = static_cast<int>(labels.size()) - 1;
  menu_.show(StrId::STR_SYNC_V1_RELAY, labels, back, [this, actions = std::move(actions)](int index) {
    action_ = actions[index];
    reopen_ = true;
  });
  requestUpdate();
}

void SyncV1EnrollmentActivity::pairRelay() {
  if (WiFi.status() != WL_CONNECTED) {
    auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput, true, false);
    if (!wifi) return;
    ownsWifi_ = WiFi.getMode() == WIFI_MODE_NULL;
    startActivityForResult(std::move(wifi), [this](const ActivityResult& result) {
      if (!result.isCancelled && WiFi.status() == WL_CONNECTED)
        action_ = Action::Pair;
      else
        status_ = StrId::STR_ERROR_NETWORK_NOT_FOUND;
      reopen_ = true;
      requestUpdate();
    });
    return;
  }
  status_ = SyncV1Enrollment::connect() ? StrId::STR_AUTH_SUCCESS : StrId::STR_SYNC_V1_PAIR_FAILED;
}

void SyncV1EnrollmentActivity::chooseUpload() {
  auto picker =
      makeUniqueNoThrow<FileBrowserActivity>(renderer, mappedInput, "/", FileBrowserActivity::Mode::PickNearbyBook);
  if (!picker) return;
  startActivityForResult(std::move(picker), [this](const ActivityResult& picked) {
    const auto* file = std::get_if<FilePathResult>(&picked.data);
    if (picked.isCancelled || !file) return;
    auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_SYNC_V1_FILE_ID), "", 64);
    if (!keyboard) return;
    startActivityForResult(std::move(keyboard), [this, path = file->path](const ActivityResult& offer) {
      const auto* text = std::get_if<KeyboardResult>(&offer.data);
      const auto* session = SyncV1Enrollment::session();
      const auto slash = path.find_last_of('/');
      if (offer.isCancelled || !text || !session || slash == std::string::npos) return;
      const auto folder = slash ? path.substr(0, slash) : "/";
      const auto result = NearbyVerifiedReceive::sendToRelay(*session, text->text, folder, path.substr(slash + 1));
      status_ = result == NearbyVerifiedReceive::Result::Ok ? StrId::STR_DONE : StrId::STR_NEARBY_FAILED;
      reopen_ = true;
      requestUpdate();
    });
  });
}

void SyncV1EnrollmentActivity::loop() {
  if (menu_.isActive()) {
    menu_.handleInput(mappedInput, [this] { requestUpdate(); });
    if (!menu_.isActive() && !reopen_) finish();
    return;
  }
  switch (std::exchange(action_, Action::None)) {
    case Action::None:
      break;
    case Action::Exit:
      finish();
      return;
    case Action::Pair:
      pairRelay();
      return;
    case Action::Disconnect:
      SyncV1Enrollment::disconnect();
      status_ = StrId::STR_SYNC_V1_CONSENT;
      break;
    case Action::Pull: {
      const auto* active = SyncV1Enrollment::session();
      const auto pulled = !active           ? SyncV1Snapshot::Result::Invalid
                          : active->mayPull ? SyncV1DeviceApply::pullOne(*active)
                                            : SyncV1Snapshot::Result::Applied;
      status_ = pulled == SyncV1Snapshot::Result::Applied ? StrId::STR_DONE
                : pulled == SyncV1Snapshot::Result::More  ? StrId::STR_SYNC_V1_MORE
                                                          : StrId::STR_SYNC_V1_PULL_FAILED;
      if (active && active->mayReceiveFileGrants && pulled != SyncV1Snapshot::Result::Invalid) {
        size_t completed = 0;
        const auto grants = SyncV1Enrollment::processFileGrants(completed);
        if (grants == SyncV1FileGrantService::Result::Completed && completed)
          status_ = StrId::STR_DONE;
        else if (grants != SyncV1FileGrantService::Result::Completed &&
                 grants != SyncV1FileGrantService::Result::NoPending)
          status_ = StrId::STR_SYNC_V1_PULL_FAILED;
      }
      if (active && active->mayManagePlugins && PluginHubSession::configured() &&
          pulled != SyncV1Snapshot::Result::Invalid) {
        size_t acknowledged = 0;
        size_t completed = 0;
        const auto actions = SyncV1Enrollment::processPluginActions(acknowledged, completed);
        if (actions == SyncV1PluginActionService::Result::Completed && completed)
          status_ = StrId::STR_DONE;
        else if (actions != SyncV1PluginActionService::Result::Completed &&
                 actions != SyncV1PluginActionService::Result::NoPending)
          status_ = StrId::STR_SYNC_V1_PULL_FAILED;
      }
      break;
    }
    case Action::Upload:
      chooseUpload();
      return;
  }
  if (std::exchange(reopen_, false)) showMenu();
}

void SyncV1EnrollmentActivity::render(RenderLock&&) {
  renderer.clearScreen();
  if (menu_.processRender(renderer, mappedInput)) return;
  renderer.drawCenteredText(UI_10_FONT_ID, renderer.getScreenHeight() / 2, I18N.get(status_));
  renderer.displayBuffer();
}
