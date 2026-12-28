#include <app/saves/gui/suspend_points_item.hpp>
#include <gtest/gtest.h>
#include <gui/game_image_provider.hpp>

namespace firelight::saves {

class SuspendPointsItemTest : public testing::Test, ServiceAccessor {
protected:
  void SetUp() override {
    m_previousImages = getGameImageProvider();
    setGameImageProvider(&m_images);
    m_hash = testing::UnitTest::GetInstance()->current_test_info()->name();
  }

  void TearDown() override { setGameImageProvider(m_previousImages); }

  void write(const int slot) { getSaveManager()->writeSuspendPoint(m_hash, 1, slot, {.state = {1, 2, 3}}); }

  bool hasPoint(const int slot) { return getSaveManager()->readSuspendPoint(m_hash, 1, slot).has_value(); }

  void open(SuspendPointsItem &item) {
    item.setSaveSlotNumber(1);
    item.setContentHash(QString::fromStdString(m_hash));
  }

  static QList<int> filledRows(const SuspendPointsItem &item) {
    const auto *model = item.getSuspendPoints();
    QList<int> rows;
    for (auto row = 0; row < model->rowCount({}); ++row) {
      if (model->data(model->index(row), SuspendPointListModel::HasData).toBool()) {
        rows.append(row);
      }
    }
    return rows;
  }

  gui::GameImageProvider m_images;
  gui::GameImageProvider *m_previousImages = nullptr;
  std::string m_hash;
};

TEST_F(SuspendPointsItemTest, ShowsTheFirstAndLastSlots) {
  write(1);
  write(16);

  SuspendPointsItem item;
  open(item);

  EXPECT_EQ(filledRows(item), (QList<int>{0, 15}));
  EXPECT_EQ(item.getSuspendPoints()->rowCount({}), 16);
}

TEST_F(SuspendPointsItemTest, ChangingTheSaveSlotShowsItsPoints) {
  write(1);

  SuspendPointsItem item;
  item.setContentHash(QString::fromStdString(m_hash));
  item.setSaveSlotNumber(1);

  EXPECT_EQ(filledRows(item), QList<int>{0});
}

TEST_F(SuspendPointsItemTest, ANewPointShowsUpInItsSlot) {
  SuspendPointsItem item;
  open(item);

  write(1);
  write(16);

  EXPECT_EQ(filledRows(item), (QList<int>{0, 15}));
  EXPECT_EQ(item.getSuspendPoints()->rowCount({}), 16);
}

TEST_F(SuspendPointsItemTest, DeletesOnlyTheGivenSlot) {
  write(1);
  write(2);
  SuspendPointsItem item;
  open(item);

  item.deleteSuspendPoint(1);

  EXPECT_FALSE(hasPoint(1));
  EXPECT_TRUE(hasPoint(2));
  EXPECT_EQ(filledRows(item), QList<int>{1});
}

} // namespace firelight::saves
