#include "dictionary.h"

#include <gtest/gtest.h>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <atomic>
#include <thread>
#include <vector>

TEST(DictionaryTests, LoadsValidWords)
{
    Dictionary dict;
    std::istringstream in("apple\nbread\nchair\n");

    EXPECT_TRUE(dict.loadFromStream(in));
    EXPECT_TRUE(dict.isLoaded());
    EXPECT_EQ(dict.size(), 3);
}

TEST(DictionaryTests, CaseInsensitiveLookup)
{
    Dictionary dict;
    std::istringstream in("APPLE\nBread\nCHAIR\n");
    ASSERT_TRUE(dict.loadFromStream(in));

    EXPECT_TRUE(dict.isValidWord("apple"));
    EXPECT_TRUE(dict.isValidWord("APPLE"));
    EXPECT_TRUE(dict.isValidWord("Bread"));
}

TEST(DictionaryTests, FiltersByLength)
{
    Dictionary dict;
    std::istringstream in("app\napple\napples\nbread\n");
    ASSERT_TRUE(dict.loadFromStream(in));

    EXPECT_EQ(dict.size(), 2);
    EXPECT_TRUE(dict.isValidWord("apple"));
    EXPECT_TRUE(dict.isValidWord("bread"));
    EXPECT_FALSE(dict.isValidWord("app"));
    EXPECT_FALSE(dict.isValidWord("apples"));
}

TEST(DictionaryTests, RejectsNonLatinAndSymbols)
{
    Dictionary dict;
    std::istringstream in("apple\n12345\nab#de\nтесты\n");
    ASSERT_TRUE(dict.loadFromStream(in));

    EXPECT_EQ(dict.size(), 1);
    EXPECT_TRUE(dict.isValidWord("apple"));
    EXPECT_FALSE(dict.isValidWord("12345"));
    EXPECT_FALSE(dict.isValidWord("ab#de"));
    EXPECT_FALSE(dict.isValidWord("тесты"));
}

TEST(DictionaryTests, DeduplicatesWords)
{
    Dictionary dict;
    std::istringstream in("apple\nAPPLE\nbread\napple\n");
    ASSERT_TRUE(dict.loadFromStream(in));

    EXPECT_EQ(dict.size(), 2);
}

TEST(DictionaryTests, EmptyStreamFailsToLoad)
{
    Dictionary dict;
    std::istringstream in("");

    EXPECT_FALSE(dict.loadFromStream(in));
    EXPECT_FALSE(dict.isLoaded());
    EXPECT_EQ(dict.size(), 0);
}

TEST(DictionaryTests, TrimsWhitespaceAndCrLf)
{
    Dictionary dict;
    std::istringstream in("apple  \r\nbread\n");
    ASSERT_TRUE(dict.loadFromStream(in));

    EXPECT_EQ(dict.size(), 2);
    EXPECT_TRUE(dict.isValidWord("apple"));
    EXPECT_TRUE(dict.isValidWord("bread"));
}

TEST(DictionaryTests, ReloadOverwritesPreviousWords)
{
    Dictionary dict;
    std::istringstream first("apple\n");
    std::istringstream second("bread\n");

    ASSERT_TRUE(dict.loadFromStream(first));
    ASSERT_TRUE(dict.loadFromStream(second));

    EXPECT_EQ(dict.size(), 1);
    EXPECT_FALSE(dict.isValidWord("apple"));
    EXPECT_TRUE(dict.isValidWord("bread"));
}

TEST(DictionaryTests, RandomWordIsFromLoadedSet)
{
    Dictionary dict;
    std::istringstream in("apple\nbread\nchair\n");
    ASSERT_TRUE(dict.loadFromStream(in));

    const std::string word = dict.getRandomWord();
    const bool inSet = (word == "apple" || word == "bread" || word == "chair");
    EXPECT_TRUE(inSet);
}

TEST(DictionaryTests, RandomWordIsThreadSafe)
{
    Dictionary dict;
    std::istringstream in("apple\nbread\nchair\n");
    ASSERT_TRUE(dict.loadFromStream(in));

    std::atomic<bool> allWordsValid{true};
    std::vector<std::thread> workers;

    for (int i = 0; i < 8; ++i) {
        workers.emplace_back([&dict, &allWordsValid]() {
            for (int j = 0; j < 1000; ++j) {
                if (!dict.isValidWord(dict.getRandomWord())) {
                    allWordsValid = false;
                }
            }
        });
    }

    for (auto& worker : workers) {
        worker.join();
    }

    EXPECT_TRUE(allWordsValid);
}

TEST(DictionaryTests, RandomWordUsesCuratedAnswersWhenLoaded)
{
    Dictionary dict;
    std::istringstream words("apple\\nbread\\nchair\\n");
    ASSERT_TRUE(dict.loadFromStream(words));

    const std::string answersPath = "dictionary_answers_test.txt";
    {
        std::ofstream answers(answersPath);
        ASSERT_TRUE(answers.is_open());
        answers << "apple\\nbread\\n";
    }

    ASSERT_TRUE(dict.loadAnswersFromFile(answersPath));
    std::remove(answersPath.c_str());

    for (int i = 0; i < 100; ++i) {
        const std::string word = dict.getRandomWord();
        EXPECT_TRUE(word == "apple" || word == "bread");
    }
}

TEST(DictionaryTests, RejectsAnswerMissingFromGuessDictionary)
{
    Dictionary dict;
    std::istringstream words("apple\\nbread\\n");
    ASSERT_TRUE(dict.loadFromStream(words));

    const std::string answersPath = "dictionary_answers_test.txt";
    {
        std::ofstream answers(answersPath);
        ASSERT_TRUE(answers.is_open());
        answers << "chair\\n";
    }

    EXPECT_FALSE(dict.loadAnswersFromFile(answersPath));
    std::remove(answersPath.c_str());
}

TEST(DictionaryTests, RandomWordOnEmptyThrows)
{
    Dictionary dict;
    EXPECT_THROW(dict.getRandomWord(), std::runtime_error);
}
