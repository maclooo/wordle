#include <httplib.h>

#include "dictionary.h"
#include "game_session.h"
#include "word_checker.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iostream>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

#ifdef _WIN32
#include <bcrypt.h>
#endif

#ifndef PUBLIC_DIR
#define PUBLIC_DIR "public"
#endif

#ifndef DATA_DIR
#define DATA_DIR "data"
#endif

namespace {

using SessionClock = std::chrono::steady_clock;
constexpr auto SESSION_TIMEOUT = std::chrono::hours(2);
constexpr std::size_t SESSION_LIMIT = 1024;
constexpr std::size_t SESSION_LIMIT_PER_ADDRESS = 5;
constexpr std::size_t SESSION_ID_BYTES = 24;
constexpr std::string_view SESSION_COOKIE = "wordle_session=";

struct PlayerSession {
    explicit PlayerSession(Dictionary& dictionary, SessionClock::time_point now,
        const std::string& address)
        : game(dictionary), lastActive(now), clientAddress(address) {}

    GameSession game;
    std::string message;
    SessionClock::time_point lastActive;
    std::string clientAddress;
    std::optional<std::size_t> animatedAttempt;
};

std::string sessionCookie(const httplib::Request& request) {
    const std::string header = request.get_header_value("Cookie");
    std::string_view cookies(header);
    while (!cookies.empty()) {
        const auto separator = cookies.find(';');
        auto cookie = cookies.substr(0, separator);
        const auto start = cookie.find_first_not_of(" \t");
        if (start != std::string_view::npos) {
            cookie = cookie.substr(start, cookie.find_last_not_of(" \t") - start + 1);
            if (cookie.substr(0, SESSION_COOKIE.size()) == SESSION_COOKIE) {
                const auto value = cookie.substr(SESSION_COOKIE.size());
                if (value.size() == SESSION_ID_BYTES * 2 &&
                    value.find_first_not_of("0123456789abcdef") == std::string_view::npos) {
                    return std::string(value);
                }
                return {};
            }
        }
        if (separator == std::string_view::npos) {
            break;
        }
        cookies.remove_prefix(separator + 1);
    }
    return {};
}

std::string makeSessionId() {
    std::array<unsigned char, SESSION_ID_BYTES> bytes{};
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()),
            BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        throw std::runtime_error("Cannot generate session ID");
    }
#else
    std::ifstream random("/dev/urandom", std::ios::binary);
    if (!random.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) {
        throw std::runtime_error("Cannot generate session ID");
    }
#endif
    constexpr char hex[] = "0123456789abcdef";
    std::string id;
    id.reserve(bytes.size() * 2);
    for (unsigned char byte : bytes) {
        id += hex[byte >> 4];
        id += hex[byte & 15];
    }
    return id;
}

PlayerSession* findOrCreateSession(const httplib::Request& request,
    httplib::Response& response, Dictionary& dictionary,
    std::unordered_map<std::string, PlayerSession>& sessions,
    bool createIfMissing = true) {
    const auto now = SessionClock::now();
    response.set_header("Cache-Control", "no-store");

    if (const auto existing = sessions.find(sessionCookie(request)); existing != sessions.end()) {
        if (now - existing->second.lastActive < SESSION_TIMEOUT) {
            existing->second.lastActive = now;
            return &existing->second;
        }
        sessions.erase(existing);
    }

    for (auto it = sessions.begin(); it != sessions.end();) {
        if (now - it->second.lastActive >= SESSION_TIMEOUT) {
            it = sessions.erase(it);
        }
        else {
            ++it;
        }
    }

    if (!createIfMissing) {
        response.set_redirect("/", 303);
        return nullptr;
    }

    const auto addressSessions = std::count_if(sessions.begin(), sessions.end(),
        [&](const auto& entry) {
            return entry.second.clientAddress == request.remote_addr;
        });
    if (addressSessions >= SESSION_LIMIT_PER_ADDRESS) {
        response.status = 429;
        response.set_content("Слишком много новых сессий. Попробуйте позже.",
            "text/plain; charset=utf-8");
        return nullptr;
    }

    if (sessions.size() >= SESSION_LIMIT) {
        response.status = 503;
        response.set_content("Сервер занят. Попробуйте позже.", "text/plain; charset=utf-8");
        return nullptr;
    }

    std::string id;
    do {
        id = makeSessionId();
    } while (sessions.find(id) != sessions.end());

    auto created = sessions.try_emplace(id, dictionary, now, request.remote_addr);
    response.set_header("Set-Cookie",
        std::string(SESSION_COOKIE) + id + "; Path=/; HttpOnly; SameSite=Lax");
    return &created.first->second;
}

std::string readFile(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Cannot open file: " + path);
    }

    std::ostringstream content;
    content << file.rdbuf();
    return content.str();
}

std::string renderBoard(const GameSession& session,
    const std::optional<std::size_t>& animatedAttempt) {
    std::string board = "      <div class=\"board\" role=\"grid\" aria-label=\"Пять попыток по пять букв\">\n";

    for (std::size_t row = 0; row < 5; ++row) {
        board += "        <div class=\"board-row\" role=\"row\" aria-label=\"Попытка " +
            std::to_string(row + 1) + "\">\n";

        for (std::size_t column = 0; column < 5; ++column) {
            board += "          <div class=\"cell";

            if (row < session.getAttempts().size()) {
                const auto& attempt = session.getAttempts()[row];
                const auto status = attempt.statuses[column];

                if (animatedAttempt && row == *animatedAttempt) {
                    board += " flip-in";
                }

                if (status == LetterStatus::RED) {
                    board += " cell-red";
                }
                else if (status == LetterStatus::YELLOW) {
                    board += " cell-yellow";
                }
                else {
                    board += " cell-green";
                }

                board += "\" role=\"gridcell\"";
                if (animatedAttempt && row == *animatedAttempt) {
                    board += " style=\"animation-delay:";
                    board += std::to_string(column * 250);
                    board += "ms\"";
                }
                board += ">";

                board += static_cast<char>(std::toupper(
                    static_cast<unsigned char>(attempt.word[column])));
                board += "</div>\n";
            }
            else {
                board += "\" role=\"gridcell\"></div>\n";
            }
        }

        board += "        </div>\n";
    }

    board += "      </div>";
    return board;
}

std::string renderPage(const std::string& pageTemplate,
    const GameSession& session, const std::string& message,
    const std::optional<std::size_t>& animatedAttempt) {
    std::string page = pageTemplate;

    const std::string boardStartMarker = "class=\"board\"";
    auto boardStart = page.find(boardStartMarker);
    if (boardStart == std::string::npos) {
        throw std::runtime_error("Game board section was not found in index.html (board start)");
    }
    boardStart = page.rfind('<', boardStart);

    std::size_t searchFrom = boardStart + 1;
    int depth = 1;
    std::size_t boardEnd = std::string::npos;
    while (depth > 0 && searchFrom < page.size()) {
        auto nextOpen = page.find("<div", searchFrom);
        auto nextClose = page.find("</div>", searchFrom);
        if (nextClose == std::string::npos) break;
        if (nextOpen != std::string::npos && nextOpen < nextClose) {
            ++depth;
            searchFrom = nextOpen + 1;
        }
        else {
            --depth;
            if (depth == 0) {
                boardEnd = nextClose + std::string("</div>").size();
            }
            else {
                searchFrom = nextClose + 1;
            }
        }
    }
    if (boardEnd == std::string::npos) {
        throw std::runtime_error("Game board section was not found in index.html (board end)");
    }

    page.replace(boardStart, boardEnd - boardStart, renderBoard(session, animatedAttempt));

    std::string statusMessage = message;
    if (session.getStatus() == GameStatus::WIN) {
        const auto attempts = session.getAttempts().size();
        const char* attemptsLabel = attempts == 1 ? " попытку." :
            (attempts == 5 ? " попыток." : " попытки.");
        statusMessage = "Победа! Вы угадали слово за " + std::to_string(attempts) + attemptsLabel;
    }
    else if (session.getStatus() == GameStatus::LOSE) {
        statusMessage = "Игра окончена. Загаданное слово: " + session.getSecretWord() + ".";
    }

    const std::string messagesStart = "class=\"messages\"";
    auto msgBlock = page.find(messagesStart);
    if (msgBlock != std::string::npos) {
        auto pOpen = page.find("<p>", msgBlock);
        auto pClose = page.find("</p>", pOpen);
        if (pOpen != std::string::npos && pClose != std::string::npos) {
            page.replace(pOpen + 3, pClose - pOpen - 3, statusMessage);
        }
    }

    if (session.getStatus() != GameStatus::IN_PROGRESS) {
        auto guessForm = page.find("id=\"guess-form\"");
        if (guessForm != std::string::npos) {
            auto tagEnd = page.find('>', guessForm);
            if (tagEnd != std::string::npos) {
                auto hiddenPos = page.find(" hidden", guessForm);
                if (hiddenPos == std::string::npos || hiddenPos > tagEnd) {
                    page.insert(tagEnd, " hidden");
                }
            }
        }
        auto restartForm = page.find("id=\"restart-form\"");
        if (restartForm != std::string::npos) {
            auto tagEnd = page.find('>', restartForm);
            if (tagEnd != std::string::npos) {
                auto hiddenPos = page.find(" hidden", restartForm);
                if (hiddenPos != std::string::npos && hiddenPos < tagEnd) {
                    page.erase(hiddenPos, std::string(" hidden").size());
                }
            }
        }
    }

    return page;
}

void redirectHome(httplib::Response& response) {
    response.set_redirect("/", 303);
}

}

int main() {
    Dictionary dictionary;
    const std::string wordsPath = std::string(DATA_DIR) + "/words.txt";

    if (!dictionary.loadFromFile(wordsPath) ||
        !dictionary.loadAnswersFromFile(std::string(DATA_DIR) + "/answers.txt")) {
        std::cerr << "Failed to load word lists.\n";
        return 1;
    }

    std::string pageTemplate;
    try {
        pageTemplate = readFile(std::string(PUBLIC_DIR) + "/index.html");
    }
    catch (const std::exception& e) {
        std::cerr << "Failed to load page template: " << e.what() << "\n";
        return 1;
    }

    for (std::size_t i = 0; i + 1 < pageTemplate.size(); ++i) {
        if (pageTemplate[i] == '\r' && pageTemplate[i + 1] == '\n') {
            pageTemplate.erase(i, 1);
        }
    }
    std::unordered_map<std::string, PlayerSession> sessions;
    std::mutex sessionMutex;

    httplib::Server server;

    server.set_mount_point("/static", PUBLIC_DIR);

    server.Get("/", [&](const httplib::Request& request, httplib::Response& response) {
        try {
            std::lock_guard<std::mutex> lock(sessionMutex);
            if (auto* player = findOrCreateSession(request, response, dictionary, sessions)) {
                response.set_content(renderPage(pageTemplate, player->game, player->message,
                    player->animatedAttempt), "text/html; charset=utf-8");
                player->message.clear();
                player->animatedAttempt.reset();
            }
        }
        catch (const std::exception& e) {
            std::cerr << "[GET /] " << e.what() << "\n";
            response.status = 500;
            response.set_content("Внутренняя ошибка сервера.", "text/plain; charset=utf-8");
        }
    });

    server.Post("/guess", [&](const httplib::Request& request, httplib::Response& response) {
        try {
            std::lock_guard<std::mutex> lock(sessionMutex);
            auto* player = findOrCreateSession(request, response, dictionary, sessions, false);
            if (!player) {
                return;
            }
            auto& session = player->game;
            auto& message = player->message;

            if (session.getStatus() != GameStatus::IN_PROGRESS) {
                redirectHome(response);
                return;
            }

            if (!request.has_param("word")) {
                message = "Введите слово из пяти букв.";
                redirectHome(response);
                return;
            }

            std::string word = request.get_param_value("word");
            std::transform(word.begin(), word.end(), word.begin(),
                [](unsigned char character) {
                    return static_cast<char>(std::tolower(character));
                });

            if (word.size() != 5 ||
                !std::all_of(word.begin(), word.end(), [](unsigned char character) {
                    return character >= 'a' && character <= 'z';
                })) {
                message = "Слово должно состоять из пяти латинских букв.";
                redirectHome(response);
                return;
            }

            if (!dictionary.isValidWord(word)) {
                message = "Такого слова нет в словаре.";
                redirectHome(response);
                return;
            }

            session.addAttempt(word, checkGuess(word, session.getSecretWord()));
            player->animatedAttempt = session.getAttempts().size() - 1;
            message.clear();
            redirectHome(response);
        }
        catch (const std::exception& e) {
            std::cerr << "[POST /guess] " << e.what() << "\n";
            response.status = 500;
            response.set_content("Внутренняя ошибка сервера.", "text/plain; charset=utf-8");
        }
    });

    server.Post("/restart", [&](const httplib::Request& request, httplib::Response& response) {
        try {
            std::lock_guard<std::mutex> lock(sessionMutex);
            if (auto* player = findOrCreateSession(request, response, dictionary, sessions, false)) {
                player->game.resetGame();
                player->message.clear();
                player->animatedAttempt.reset();
                redirectHome(response);
            }
        }
        catch (const std::exception& e) {
            std::cerr << "[POST /restart] " << e.what() << "\n";
            response.status = 500;
            response.set_content("Внутренняя ошибка сервера.", "text/plain; charset=utf-8");
        }
    });

    server.Get("/ping", [](const httplib::Request&, httplib::Response& response) {
        response.set_content("pong", "text/plain");
    });

    server.Get("/check", [&](const httplib::Request& request, httplib::Response& response) {
        if (!request.has_param("word")) {
            response.status = 400;
            response.set_content("Missing 'word' parameter", "text/plain");
            return;
        }

        const bool valid = dictionary.isValidWord(request.get_param_value("word"));
        response.set_content(valid ? "valid" : "invalid", "text/plain");
    });

    server.set_error_handler([](const httplib::Request&, httplib::Response& res) {
        if (!res.body.empty()) {
            return;
        }
        res.set_content("<h1>Ошибка " + std::to_string(res.status) + "</h1>",
            "text/html; charset=utf-8");
    });

    if (!server.bind_to_port("0.0.0.0", 8080)) {
        std::cerr << "Failed to bind server to port 8080. The port may already be in use.\n";
        return 1;
    }
    std::cout << "Server listening on http://localhost:8080\n";
    if (!server.listen_after_bind()) {
        std::cerr << "Server failed while listening.\n";
        return 1;
    }
    return 0;
}
