#pragma once

#include <string>
#include <vector>
#include <unordered_set>
#include <iostream>
#include <random>
#include <mutex>

class Dictionary {
public:
    Dictionary();

    bool loadFromFile(const std::string& path);
    bool loadAnswersFromFile(const std::string& path);
    bool loadFromStream(std::istream& is);
    std::string getRandomWord();
    bool isValidWord(const std::string& word) const;

    size_t size() const { return words_.size(); }
    bool isLoaded() const { return !words_.empty(); }

private:
    std::vector<std::string> words_;
    std::vector<std::string> answerWords_;
    std::unordered_set<std::string> wordsSet_;
    std::mt19937 randomEngine_;
    std::mutex randomMutex_;

    static std::string toLower(const std::string& s);
};
