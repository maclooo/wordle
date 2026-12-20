#include "word_checker.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

const char* letterStatusToString(LetterStatus s) {
    switch (s) {
    case LetterStatus::GREEN:  return "GREEN";
    case LetterStatus::YELLOW: return "YELLOW";
    case LetterStatus::RED:    return "RED";
    }
    return "UNKNOWN";
}

std::array<LetterStatus, 5> checkGuess(const std::string& guess,
    const std::string& target) {
    const auto isValidWord = [](const std::string& word) {
        return word.size() == 5 &&
            std::all_of(word.begin(), word.end(), [](unsigned char character) {
                return character >= 'a' && character <= 'z';
            });
    };

    if (!isValidWord(guess) || !isValidWord(target)) {
        throw std::invalid_argument("Guess and target must contain five lowercase Latin letters");
    }

    std::array<LetterStatus, 5> result{};
    std::array<int, 26> remaining{};

    for (std::size_t i = 0; i < 5; ++i) {
        if (guess[i] == target[i]) {
            result[i] = LetterStatus::GREEN;
        }
        else {
            result[i] = LetterStatus::RED;
            remaining[target[i] - 'a']++;
        }
    }

    for (std::size_t i = 0; i < 5; ++i) {
        if (result[i] == LetterStatus::GREEN) continue;

        const int idx = guess[i] - 'a';
        if (remaining[idx] > 0) {
            result[i] = LetterStatus::YELLOW;
            remaining[idx]--;
        }
    }

    return result;
}
