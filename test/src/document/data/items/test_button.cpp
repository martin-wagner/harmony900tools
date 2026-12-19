// SPDX-License-Identifier: LGPL-2.1-or-later

/*
 * Unit tests for document::data::item::Button action-ID parsing (import path).
 */

#include <gtest/gtest.h>

#include "button.h"

using namespace document::data::item;


TEST(ButtonTest, GetDeviceParsesNumericPrefix)
{
  EXPECT_EQ(Button::getDevice("5_press_Hold"), 5u);
}

TEST(ButtonTest, GetDeviceNonNumericPrefixReturnsZero)
{
  // Activity action IDs use a device name instead of a numeric ID;
  // stoul must not throw through the import path.
  EXPECT_EQ(Button::getDevice("TV_power_Hold"), 0u);
}

TEST(ButtonTest, GetDeviceEmptyPrefixReturnsZero)
{
  EXPECT_EQ(Button::getDevice("_press_Hold"), 0u);
}

TEST(ButtonTest, GetDeviceOutOfRangeReturnsZero)
{
  EXPECT_EQ(Button::getDevice("99999999999999999999_press_Hold"), 0u);
}

TEST(ButtonTest, GetDeviceMissingSeparatorReturnsZero)
{
  EXPECT_EQ(Button::getDevice("nopressHold"), 0u);
}

TEST(ButtonTest, GetActionExtractsMiddleSegment)
{
  EXPECT_EQ(Button::getAction("5_press_Hold"), "press");
}

TEST(ButtonTest, GetActionUnknownWithoutSeparators)
{
  EXPECT_EQ(Button::getAction("nopressHold"), "unknown");
  EXPECT_EQ(Button::getAction("5_Hold"), "unknown");
}