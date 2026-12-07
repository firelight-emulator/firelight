#include <firelight/util/fuzzy_string_matcher.hpp>

#include <gtest/gtest.h>

namespace firelight::strings {

TEST(FuzzyStringMatchTest, AnEmptyPatternMatchesAnything) {
  EXPECT_EQ(fuzzyStringMatch("Zelda", ""), 0);
  EXPECT_EQ(fuzzyStringMatch("", ""), 0);
}

TEST(FuzzyStringMatchTest, EmptyTextMatchesNothing) { EXPECT_EQ(fuzzyStringMatch("", "z"), -1); }

TEST(FuzzyStringMatchTest, EveryPatternLetterMustAppearInOrder) {
  EXPECT_GE(fuzzyStringMatch("Zelda", "zld"), 0);
  EXPECT_EQ(fuzzyStringMatch("Zelda", "dlz"), -1);
  EXPECT_EQ(fuzzyStringMatch("Zelda", "zeldas"), -1);
  EXPECT_EQ(fuzzyStringMatch("Zelda", "q"), -1);
}

TEST(FuzzyStringMatchTest, PatternCaseIsIgnored) {
  EXPECT_EQ(fuzzyStringMatch("Super Mario", "SM"), fuzzyStringMatch("Super Mario", "sm"));
  EXPECT_EQ(fuzzyStringMatch("Zelda", "ZELDA"), fuzzyStringMatch("Zelda", "zelda"));
  EXPECT_GE(fuzzyStringMatch("Pokémon", "POKÉMON"), 0);
}

TEST(FuzzyStringMatchTest, ConsecutiveLettersScoreHigher) {
  EXPECT_GT(fuzzyStringMatch("zelda", "zel"), fuzzyStringMatch("zxexl", "zel"));
}

TEST(FuzzyStringMatchTest, WordStartsScoreHigher) {
  const auto midWord = fuzzyStringMatch("xy", "y");

  EXPECT_GT(fuzzyStringMatch("x y", "y"), midWord);
  EXPECT_GT(fuzzyStringMatch("x_y", "y"), midWord);
  EXPECT_GT(fuzzyStringMatch("xY", "y"), midWord);
  EXPECT_GT(fuzzyStringMatch("Super Mario", "sm"), fuzzyStringMatch("Asmodeus", "sm"));
}

TEST(FuzzyStringMatchTest, EarlierMatchesScoreHigher) {
  EXPECT_GT(fuzzyStringMatch("Metroid", "m"), fuzzyStringMatch("Super Metroid", "m"));
}

TEST(FuzzyStringMatchTest, AMatchFarIntoTheTextStillMatches) {
  EXPECT_GE(fuzzyStringMatch("Final Fantasy", "y"), 0);
  EXPECT_GE(fuzzyStringMatch("abcdefghijkl", "l"), 0);
}

} // namespace firelight::strings
