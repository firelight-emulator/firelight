#include <firelight/input/key_table.hpp>

#include <gtest/gtest.h>
#include <set>
#include <string>

namespace firelight::input {

TEST(KeyTest, ValuesAreUsbHidUsages) {
  EXPECT_EQ(static_cast<int>(Key::A), 4);
  EXPECT_EQ(static_cast<int>(Key::Digit0), 39);
  EXPECT_EQ(static_cast<int>(Key::Up), 82);
  EXPECT_EQ(static_cast<int>(Key::KeypadEquals), 103);
  EXPECT_EQ(static_cast<int>(Key::LeftShift), 225);
  EXPECT_EQ(static_cast<int>(Key::RightMeta), 231);
}

TEST(KeyTest, EveryKeyIsListedOnce) {
  std::set<Key> keys;
  std::set<std::string> names;
  for (const auto &row : keyTable()) {
    EXPECT_TRUE(keys.insert(row.key).second) << row.name;
    EXPECT_TRUE(names.insert(row.name).second) << row.name;
  }
}

TEST(KeyTest, EveryNameReadsBack) {
  for (const auto &row : keyTable()) {
    EXPECT_EQ(keyName(row.key), row.name);
    EXPECT_EQ(keyFromName(row.name), row.key) << row.name;
    EXPECT_FALSE(keyLabel(row.key).empty()) << row.name;
  }
  EXPECT_EQ(keyFromName("Key_F1"), std::nullopt);
}

TEST(KeyTest, NoTwoKeysShareANativeCode) {
  for (const auto column : {&KeyRow::windowsScanCode, &KeyRow::linuxEvdev, &KeyRow::macVirtualKey}) {
    std::set<uint16_t> seen;
    for (const auto &row : keyTable()) {
      if (row.*column != NO_NATIVE_CODE) {
        EXPECT_TRUE(seen.insert(row.*column).second) << row.name;
      }
    }
  }
}

TEST(KeyTest, EveryNativeCodeFindsItsKey) {
  for (const auto &row : keyTable()) {
    if (row.windowsScanCode != NO_NATIVE_CODE) {
      EXPECT_EQ(keyFromWindowsScanCode(row.windowsScanCode), row.key) << row.name;
    }
    if (row.linuxEvdev != NO_NATIVE_CODE) {
      EXPECT_EQ(keyFromLinuxKeycode(row.linuxEvdev + 8), row.key) << row.name;
    }
    if (row.macVirtualKey != NO_NATIVE_CODE) {
      EXPECT_EQ(keyFromMacVirtualKey(row.macVirtualKey), row.key) << row.name;
    }
  }
}

TEST(KeyTest, WindowsTellsExtendedKeysApart) {
  EXPECT_EQ(keyFromWindowsScanCode(0xE048), Key::Up);
  EXPECT_EQ(keyFromWindowsScanCode(0x48), Key::Keypad8);
  EXPECT_EQ(keyFromWindowsScanCode(0xE01C), Key::KeypadEnter);
  EXPECT_EQ(keyFromWindowsScanCode(0x1C), Key::Return);
  EXPECT_EQ(keyFromWindowsScanCode(0xE01D), Key::RightCtrl);
  EXPECT_EQ(keyFromWindowsScanCode(0x1D), Key::LeftCtrl);
  EXPECT_EQ(keyFromWindowsScanCode(0x45), Key::Pause);
  EXPECT_EQ(keyFromWindowsScanCode(0xE045), Key::NumLock);
}

TEST(KeyTest, LinuxKeycodesAreEvdevPlusEight) {
  EXPECT_EQ(keyFromLinuxKeycode(103 + 8), Key::Up);
  EXPECT_EQ(keyFromLinuxKeycode(30 + 8), Key::A);
  EXPECT_EQ(keyFromLinuxKeycode(3), std::nullopt);
}

TEST(KeyTest, MacCodeZeroIsA) {
  EXPECT_EQ(keyFromMacVirtualKey(0), Key::A);
  EXPECT_EQ(keyFromMacVirtualKey(NO_NATIVE_CODE), std::nullopt);
}

TEST(KeyTest, UnknownCodesFindNothing) {
  EXPECT_EQ(keyFromWindowsScanCode(0), std::nullopt);
  EXPECT_EQ(keyFromWindowsScanCode(0x1FF), std::nullopt);
  EXPECT_EQ(keyFromLinuxKeycode(1000), std::nullopt);
  EXPECT_EQ(keyFromMacVirtualKey(0x7F), std::nullopt);
}

} // namespace firelight::input
