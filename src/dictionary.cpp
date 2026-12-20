#include "dictionary.h"

#include <fstream>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <random>
#include <stdexcept>

Dictionary::Dictionary()
    : randomEngine_(std::random_device{}()) {
}

bool Dictionary::loadFromFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[Dictionary] Cannot open file: " << path << "\n";
        return false;
    }
    return loadFromStream(file);
}

bool Dictionary::loadFromStream(std::istream& is) {
    words_.clear();
    wordsSet_.clear();

    std::string line;
    while (std::getline(is, line)) {
        while (!line.empty() &&
            (line.back() == '\r' || line.back() == ' ' || line.back() == '\n')) {
            line.pop_back();
        }
        if (line.empty()) continue;

        std::string word = toLower(line);

        if (word.size() != 5) continue;

        bool onlyLetters = true;
        for (char c : word) {
            if (c < 'a' || c > 'z') { onlyLetters = false; break; }
        }
        if (!onlyLetters) continue;

        // Добавляем только если слово ещё не встречалось
        if (wordsSet_.insert(word).second) {
            words_.push_back(word);
        }
    }

    std::cout << "[Dictionary] Loaded " << words_.size() << " unique words\n";
    return !words_.empty();
}

std::string Dictionary::getRandomWord() {
    if (words_.empty()) {
        throw std::runtime_error("Dictionary is empty");
    }
    std::lock_guard<std::mutex> lock(randomMutex_);
    std::uniform_int_distribution<std::size_t> distribution(0, words_.size() - 1);
    return words_[distribution(randomEngine_)];
}

bool Dictionary::isValidWord(const std::string& word) const {
    std::string lower = toLower(word);
    return wordsSet_.find(lower) != wordsSet_.end();
}

std::string Dictionary::toLower(const std::string& s) {
    std::string result = s;
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char c) { return std::tolower(c); });
    return result;
}