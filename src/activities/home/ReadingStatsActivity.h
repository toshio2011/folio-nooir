#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#include "StatisticsSnapshot.h"
#include "activities/Activity.h"
#include "components/OptionPopup.h"

class ReadingStatsActivity final : public Activity {
 public:
  enum class Tab : uint8_t { Overview, Calendar, Books, Achievements };
  enum class BookDetailAction : uint8_t { Rating, Dates };

  ReadingStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string bookPath = {},
                       bool calendarMode = false);

  ~ReadingStatsActivity() override;
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool hasModalOverlay() const override { return calendarActionsPopup.isActive(); }
  // Snapshot construction retains per-day and per-book vectors; keep the
  // optional BLE controller out of this memory-sensitive screen.
  bool bluetoothResourceSensitive() const override { return true; }

 private:
  std::string entryBookPath;
  bool calendarEntry = false;
  bool directBookEntry = false;
  bool bookDetail = false;
  bool ignoreInitialConfirm = false;
  BookDetailAction bookDetailAction = BookDetailAction::Rating;
  Tab activeTab = Tab::Overview;
  StatisticsSnapshot snapshot;
  size_t selectedBook = 0;
  size_t selectedAchievement = 0;
  int calendarYear = 0;
  int calendarMonth = 0;
  int selectedCalendarDay = 1;
  int minCalendarMonth = 0;
  int maxCalendarMonth = 0;
  uint32_t calendarMaxSeconds = 0;
  std::array<ReadingDayStat, 31> calendarDays{};
  OptionPopup calendarActionsPopup;
  std::string journalNotePreview;
  uint32_t manualJournalDateKey = 0;
  uint32_t pendingJournalDateKey = 0;
  bool journalNoteUnavailable = false;
  bool journalNoteSaveFailed = false;
  bool journalDateInvalid = false;
  bool journalEditPending = false;
  bool swallowCalendarConfirmRelease = false;
  bool swallowCalendarBackRelease = false;
  bool swallowJournalEditorBackRelease = false;

  int contentTop() const;
  int contentBottom() const;
  int tabBarTop() const;
  void switchTab(int direction);
  void moveSelection(int direction);
  void handleConfirm();
  void openBookRating();
  void openBookDates();
  void showCalendarActions();
  void promptManualJournalDate();
  void queueJournalEdit();
  void openJournalEditor();
  void refreshJournalPreview();
  void handleTap(int x, int y);
  void initializeCalendar();
  void prepareCalendarMonth(bool preserveDay = false);
  void changeMonth(int direction);
  void cycleCalendarDay();
  ReadingDayStat selectedCalendarStat() const;

  void renderTabs() const;
  void renderOverview();
  void renderCalendar();
  void renderBooks();
  void renderBookDetail();
  void renderAchievements();
  void drawSevenDayChart(int x, int y, int width, int height) const;
};
