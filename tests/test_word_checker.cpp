#include "word_checker.h"

#include <gtest/gtest.h>
#include <array>
#include <stdexcept>

TEST(WordCheckerTests, ExactMatch)
{
    const std::array<LetterStatus, 5> expected{
        LetterStatus::GREEN, LetterStatus::GREEN, LetterStatus::GREEN,
        LetterStatus::GREEN, LetterStatus::GREEN
    };
    EXPECT_EQ(checkGuess("apple", "apple"), expected);
}

TEST(WordCheckerTests, NoCommonLetters)
{
    const std::array<LetterStatus, 5> expected{
        LetterStatus::RED, LetterStatus::RED, LetterStatus::RED,
        LetterStatus::RED, LetterStatus::RED
    };
    EXPECT_EQ(checkGuess("abcde", "fghij"), expected);
}

TEST(WordCheckerTests, AllLettersMisplaced)
{
    const std::array<LetterStatus, 5> expected{
        LetterStatus::YELLOW, LetterStatus::YELLOW, LetterStatus::YELLOW,
        LetterStatus::YELLOW, LetterStatus::YELLOW
    };
    EXPECT_EQ(checkGuess("pleap", "apple"), expected);
}

TEST(WordCheckerTests, ExtraDuplicatesInGuessStayRed)
{
    const std::array<LetterStatus, 5> expected{
        LetterStatus::YELLOW, LetterStatus::RED, LetterStatus::RED,
        LetterStatus::GREEN, LetterStatus::GREEN
    };
    EXPECT_EQ(checkGuess("ataka", "ramka"), expected);
}

TEST(WordCheckerTests, RepeatedGuessLetterAbsentFromTarget)
{
    const std::array<LetterStatus, 5> expected{
        LetterStatus::RED, LetterStatus::RED, LetterStatus::RED,
        LetterStatus::RED, LetterStatus::RED
    };
    EXPECT_EQ(checkGuess("aaaab", "ccdde"), expected);
}

TEST(WordCheckerTests, DuplicateCountMatchesTarget)
{
    const std::array<LetterStatus, 5> expected{
        LetterStatus::GREEN, LetterStatus::YELLOW, LetterStatus::RED,
        LetterStatus::RED, LetterStatus::GREEN
    };
    EXPECT_EQ(checkGuess("allee", "apple"), expected);
}

TEST(WordCheckerTests, RejectsInvalidGuess)
{
    EXPECT_THROW(checkGuess("app!e", "apple"), std::invalid_argument);
    EXPECT_THROW(checkGuess("abcd", "apple"), std::invalid_argument);
    EXPECT_THROW(checkGuess("ABCDE", "apple"), std::invalid_argument);
}

TEST(WordCheckerTests, RejectsInvalidTarget)
{
    EXPECT_THROW(checkGuess("apple", "app!e"), std::invalid_argument);
    EXPECT_THROW(checkGuess("apple", "abcd"), std::invalid_argument);
}

TEST(WordCheckerTests, StatusToString)
{
    EXPECT_STREQ(letterStatusToString(LetterStatus::GREEN), "GREEN");
    EXPECT_STREQ(letterStatusToString(LetterStatus::YELLOW), "YELLOW");
    EXPECT_STREQ(letterStatusToString(LetterStatus::RED), "RED");
}
