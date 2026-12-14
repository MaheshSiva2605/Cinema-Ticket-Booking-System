

// Cinema Ticket Booking System (CTBS) - terminal application (C++17 + MySQL C API)
// Version 3: follows the final proposal and Workshop 1 report (Chapters 1 - 3).
//   Modules: 1.0 User & Login, 2.0 Movie, 3.0 Showtime, 4.0 Seat & Booking, 5.0 Reporting
//   Tables : user, movie, hall, seat, showtime, booking, booking_seat
#include <mysql.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <conio.h>
#include <io.h>
#include <windows.h>
#endif

using std::cin;
using std::cout;
using std::getline;
using std::string;
using std::to_string;
using std::vector;

namespace {

    // ---------------------------------------------------------------------------
    // Settings
    // ---------------------------------------------------------------------------
    // The MySQL password is NOT written in the code. It is read from db_config.txt.
    struct DbConfig {
        string host = "127.0.0.1";
        string user = "root";
        string password;
        unsigned int port = 3306;
    };

    DbConfig config;
    const char* CONFIG_FILE = "db_config.txt";
    const string DB_NAME = "cinema_ticket_booking";
    const string CURRENCY = "RM ";

    const int SEAT_ROWS = 5;                 // rows A - E (BR8)
    const int SEATS_PER_ROW = 8;             // seats 1 - 8 (BR8)
    const int GROUP_MIN_TICKETS = 4;         // BR13
    const double GROUP_DISCOUNT_RATE = 0.10; // BR13: 10% group discount

    const string RESET = "\033[0m";
    const string BOLD = "\033[1m";
    const string RED = "\033[31m";
    const string GREEN = "\033[32m";
    const string YELLOW = "\033[33m";
    const string MAGENTA = "\033[35m";
    const string CYAN = "\033[36m";
    const string WHITE = "\033[97m";

    MYSQL* database = nullptr;

    struct User {
        int id = 0;
        string username;
        string fullName;
        string role;   // "ADMIN" or "CUSTOMER"
    };

    struct BookingTotal {
        int tickets = 0;
        double ticketPrice = 0;
        double subtotal = 0;
        double discount = 0;
        double total = 0;
    };

    // ---------------------------------------------------------------------------
    // Console helpers
    // ---------------------------------------------------------------------------
    void enableAnsiColors() {
#ifdef _WIN32
        HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        if (output != INVALID_HANDLE_VALUE && GetConsoleMode(output, &mode)) {
            SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
#endif
    }

    void clearScreen() {
#ifdef _WIN32
        std::system("cls");
#else
        std::system("clear");
#endif
    }

    string trim(const string& text) {
        const size_t first = text.find_first_not_of(" \t\r\n");
        if (first == string::npos) return "";
        const size_t last = text.find_last_not_of(" \t\r\n");
        return text.substr(first, last - first + 1);
    }

    string toUpper(string text) {
        std::transform(text.begin(), text.end(), text.begin(),
            [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return text;
    }

    string currentDateTime() {
        const std::time_t time = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm localTime{};
#ifdef _WIN32
        localtime_s(&localTime, &time);
#else
        localtime_r(&time, &localTime);
#endif
        std::ostringstream result;
        result << std::put_time(&localTime, "%A, %d %B %Y  %I:%M %p");
        return result.str();
    }

    void header(const string& title) {
        clearScreen();
        cout << CYAN << BOLD << "===============================================================\n";
        cout << "            CINEMA TICKET BOOKING SYSTEM  (CTBS)\n";
        cout << "===============================================================" << RESET << "\n";
        cout << YELLOW << "  " << currentDateTime() << RESET << "\n";
        cout << MAGENTA << "  " << title << RESET << "\n";
        cout << CYAN << "---------------------------------------------------------------" << RESET << "\n";
    }

    void pauseScreen() {
        cout << "\n" << YELLOW << "Press Enter to continue..." << RESET;
        string ignored;
        getline(cin, ignored);
    }

    void printTableLine(int width = 63) {
        cout << CYAN << string(width, '-') << RESET << "\n";
    }

    void error(const string& message) { cout << RED << message << RESET << "\n"; }
    void success(const string& message) { cout << GREEN << message << RESET << "\n"; }
    void notice(const string& message) { cout << YELLOW << message << RESET << "\n"; }

    string money(double amount) {
        std::ostringstream text;
        text << std::fixed << std::setprecision(2) << amount;
        return text.str();
    }

    double roundMoney(double amount) {
        return std::round(amount * 100.0) / 100.0;
    }

    // ---------------------------------------------------------------------------
    // Input helpers (every value typed by the user is validated)
    // ---------------------------------------------------------------------------
    string input(const string& prompt, bool required = true) {
        while (true) {
            cout << WHITE << prompt << RESET;
            string value;
            if (!getline(cin, value)) {
                cout << "\nInput closed. Exiting.\n";
                if (database) mysql_close(database);
                std::exit(0);
            }
            value = trim(value);
            if (!required || !value.empty()) return value;
            error("This value is required. Please try again.");
        }
    }

    bool parseInt(const string& text, int minimum, int maximum, int& result) {
        try {
            size_t position = 0;
            const int number = std::stoi(text, &position);
            if (position == text.size() && number >= minimum && number <= maximum) {
                result = number;
                return true;
            }
        }
        catch (...) {
        }
        return false;
    }

    bool parseMoney(const string& text, double minimum, double maximum, double& result) {
        try {
            size_t position = 0;
            const double number = std::stod(text, &position);
            if (position == text.size() && number >= minimum && number <= maximum) {
                result = number;
                return true;
            }
        }
        catch (...) {
        }
        return false;
    }

    int inputIntRange(const string& prompt, int minimum, int maximum) {
        while (true) {
            int number = 0;
            if (parseInt(input(prompt), minimum, maximum, number)) return number;
            error("Enter a whole number from " + to_string(minimum) + " to " + to_string(maximum) + ".");
        }
    }

    int inputInt(const string& prompt, int minimum = 0) {
        return inputIntRange(prompt, minimum, INT_MAX);
    }

    string inputPassword(const string& prompt, bool required = true) {
        while (true) {
            cout << WHITE << prompt << RESET;
            string value;
#ifdef _WIN32
            if (_isatty(_fileno(stdin))) {
                while (true) {
                    const int ch = _getch();
                    if (ch == '\r' || ch == '\n') {
                        cout << "\n";
                        break;
                    }
                    if (ch == 3) {
                        cout << "\nInput cancelled. Exiting.\n";
                        if (database) mysql_close(database);
                        std::exit(0);
                    }
                    if (ch == 0 || ch == 0xE0) {
                        _getch();
                        continue;
                    }
                    if (ch == '\b' || ch == 127) {
                        if (!value.empty()) {
                            value.pop_back();
                            cout << "\b \b";
                        }
                    }
                    else if (ch >= 32 && ch <= 126) {
                        value.push_back(static_cast<char>(ch));
                        cout << '*';
                    }
                }
            }
            else {
                if (!getline(cin, value)) {
                    cout << "\nInput closed. Exiting.\n";
                    if (database) mysql_close(database);
                    std::exit(0);
                }
            }
#else
            if (!getline(cin, value)) {
                cout << "\nInput closed. Exiting.\n";
                if (database) mysql_close(database);
                std::exit(0);
            }
#endif
            value = trim(value);
            if (!required || !value.empty()) return value;
            error("This value is required. Please try again.");
        }
    }

    std::optional<string> inputPasswordOrBack(const string& prompt) {
        while (true) {
            const string value = inputPassword(prompt, false);
            if (value == "0") return std::nullopt;
            if (!value.empty()) return value;
            error("This value is required. Please try again (or enter 0 to go back).");
        }
    }

    std::optional<string> inputOrBack(const string& prompt) {
        while (true) {
            const string value = input(prompt, false);
            if (value == "0") return std::nullopt;
            if (!value.empty()) return value;
            error("This value is required. Please try again (or enter 0 to go back).");
        }
    }

    std::optional<string> inputTextOrBack(const string& prompt, size_t maxLength) {
        while (true) {
            const auto value = inputOrBack(prompt);
            if (!value) return std::nullopt;
            if (value->size() <= maxLength) return value;
            error("Maximum length is " + to_string(maxLength) + " characters.");
        }
    }

    string optionalTextOrBack(const string& prompt, size_t maxLength, bool& cancelled) {
        cancelled = false;
        while (true) {
            const string value = input(prompt, false);
            if (value == "0") { cancelled = true; return ""; }
            if (value.empty() || value.size() <= maxLength) return value;
            error("Maximum length is " + to_string(maxLength) + " characters, leave blank, or enter 0 to go back.");
        }
    }

    std::optional<int> inputIntRangeOrBack(const string& prompt, int minimum, int maximum) {
        while (true) {
            const string text = input(prompt, false);
            if (text == "0") return std::nullopt;
            int number = 0;
            if (parseInt(text, minimum, maximum, number)) return number;
            error("Enter a whole number from " + to_string(minimum) + " to " + to_string(maximum) + " (or 0 to go back).");
        }
    }

    std::optional<int> inputIntOrBack(const string& prompt, int minimum = 1) {
        return inputIntRangeOrBack(prompt, minimum, INT_MAX);
    }

    std::optional<double> inputMoneyOrBack(const string& prompt, double minimum, double maximum) {
        while (true) {
            const string text = input(prompt, false);
            if (text == "0") return std::nullopt;
            double number = 0;
            if (parseMoney(text, minimum, maximum, number)) return number;
            error("Enter a valid amount from " + money(minimum) + " to " + money(maximum) + " (or 0 to go back).");
        }
    }

    // Optional versions: blank means "keep the current value"; "0" sets cancelled = true.
    std::optional<int> optionalInt(const string& prompt, int minimum, int maximum, bool& cancelled) {
        cancelled = false;
        while (true) {
            const string text = input(prompt, false);
            if (text == "0") { cancelled = true; return std::nullopt; }
            if (text.empty()) return std::nullopt;
            int number = 0;
            if (parseInt(text, minimum, maximum, number)) return number;
            error("Enter a whole number from " + to_string(minimum) + " to " + to_string(maximum) + ", leave blank, or enter 0 to go back.");
        }
    }

    std::optional<double> optionalMoney(const string& prompt, double minimum, double maximum, bool& cancelled) {
        cancelled = false;
        while (true) {
            const string text = input(prompt, false);
            if (text == "0") { cancelled = true; return std::nullopt; }
            if (text.empty()) return std::nullopt;
            double number = 0;
            if (parseMoney(text, minimum, maximum, number)) return number;
            error("Enter a valid amount, leave blank, or enter 0 to go back.");
        }
    }

    bool askYesNo(const string& prompt) {
        while (true) {
            const string answer = toUpper(input(prompt + " (Y/N): "));
            if (answer == "Y" || answer == "YES") return true;
            if (answer == "N" || answer == "NO") return false;
            error("Please answer Y or N.");
        }
    }

    bool isLeapYear(int year) { return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }

    int daysInMonth(int year, int month) {
        static const int days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
        return (month == 2 && isLeapYear(year)) ? 29 : days[month - 1];
    }

    // DD/MM/YYYY  ->  YYYY-MM-DD (the format MySQL uses)
    bool parseDate(const string& text, string& sqlDate) {
        int day = 0, month = 0, year = 0;
        char slash1 = 0, slash2 = 0;
        std::istringstream stream(text);
        if (!(stream >> day >> slash1 >> month >> slash2 >> year) || slash1 != '/' || slash2 != '/') return false;
        stream >> std::ws;
        if (!stream.eof()) return false;
        if (year < 2000 || year > 2100 || month < 1 || month > 12 || day < 1 || day > daysInMonth(year, month)) return false;
        std::ostringstream formatted;
        formatted << std::setfill('0') << std::setw(4) << year << '-' << std::setw(2) << month << '-' << std::setw(2) << day;
        sqlDate = formatted.str();
        return true;
    }

    // HH:MM  ->  HH:MM:00
    bool parseTime(const string& text, string& sqlTime) {
        int hour = -1, minute = -1;
        char colon = 0;
        std::istringstream stream(text);
        if (!(stream >> hour >> colon >> minute) || colon != ':') return false;
        stream >> std::ws;
        if (!stream.eof() || hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
        std::ostringstream formatted;
        formatted << std::setfill('0') << std::setw(2) << hour << ':' << std::setw(2) << minute << ":00";
        sqlTime = formatted.str();
        return true;
    }

    std::optional<string> inputDateOrBack(const string& prompt) {
        while (true) {
            const string text = input(prompt, false);
            if (text == "0") return std::nullopt;
            string result;
            if (parseDate(text, result)) return result;
            error("Use the format DD/MM/YYYY, for example 30/10/2026 (or 0 to go back).");
        }
    }

    std::optional<string> inputTimeOrBack(const string& prompt) {
        while (true) {
            const string text = input(prompt, false);
            if (text == "0") return std::nullopt;
            string result;
            if (parseTime(text, result)) return result;
            error("Use the format HH:MM (24-hour), for example 21:30 (or 0 to go back).");
        }
    }

    std::optional<string> optionalDate(const string& prompt, bool& cancelled) {
        cancelled = false;
        while (true) {
            const string text = input(prompt, false);
            if (text == "0") { cancelled = true; return std::nullopt; }
            if (text.empty()) return std::nullopt;
            string result;
            if (parseDate(text, result)) return result;
            error("Use the format DD/MM/YYYY, leave blank, or enter 0 to go back.");
        }
    }

    std::optional<string> optionalTime(const string& prompt, bool& cancelled) {
        cancelled = false;
        while (true) {
            const string text = input(prompt, false);
            if (text == "0") { cancelled = true; return std::nullopt; }
            if (text.empty()) return std::nullopt;
            string result;
            if (parseTime(text, result)) return result;
            error("Use the format HH:MM, leave blank, or enter 0 to go back.");
        }
    }

    bool validUsername(const string& name) {
        if (name.size() < 3 || name.size() > 30) return false;
        return std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; });
    }

    bool validEmail(const string& email) {
        const size_t at = email.find('@');
        return email.size() <= 100 && at != string::npos && at > 0 && email.find('.', at) != string::npos &&
            email.back() != '.' && email.find(' ') == string::npos;
    }

    bool validPhone(const string& phone) {
        return phone.size() >= 10 && phone.size() <= 11 &&
            std::all_of(phone.begin(), phone.end(), [](unsigned char c) { return std::isdigit(c); });
    }

    std::optional<string> inputValidatedOrBack(const string& prompt, bool (*isValid)(const string&), const string& message) {
        while (true) {
            const auto value = inputOrBack(prompt);
            if (!value) return std::nullopt;
            if (isValid(*value)) return value;
            error(message);
        }
    }

    enum class FormResult { Saved, Cancelled, Failed };

    // ---------------------------------------------------------------------------
    // Database helpers
    // ---------------------------------------------------------------------------
    string escapeSql(const string& value) {
        vector<char> escaped(value.size() * 2 + 1);
        const unsigned long length = mysql_real_escape_string(database, escaped.data(), value.c_str(),
            static_cast<unsigned long>(value.size()));
        return string(escaped.data(), length);
    }

    string cell(MYSQL_ROW row, unsigned int index) {
        return row[index] ? string(row[index]) : string();
    }

    bool execute(const string& sql, bool quiet = false) {
        if (mysql_query(database, sql.c_str()) == 0) return true;
        if (!quiet) error("Database error: " + string(mysql_error(database)));
        return false;
    }

    MYSQL_RES* query(const string& sql) {
        if (!execute(sql)) return nullptr;
        MYSQL_RES* result = mysql_store_result(database);
        if (!result && mysql_field_count(database) != 0) {
            error("Could not read database result: " + string(mysql_error(database)));
        }
        return result;
    }

    string scalar(const string& sql) {
        MYSQL_RES* result = query(sql);
        if (!result) return "";
        MYSQL_ROW row = mysql_fetch_row(result);
        const string value = row ? cell(row, 0) : "";
        mysql_free_result(result);
        return value;
    }

    int intScalar(const string& sql) {
        const string value = scalar(sql);
        int number = 0;
        return parseInt(value, INT_MIN, INT_MAX, number) ? number : 0;
    }

    bool rowsChanged() { return mysql_affected_rows(database) > 0; }

    string joinChanges(const vector<string>& changes) {
        string result;
        for (size_t i = 0; i < changes.size(); ++i) result += (i ? ", " : "") + changes[i];
        return result;
    }

    // ---------------------------------------------------------------------------
    // Passwords: the password column stores a 16-character salt followed by
    // SHA-256(salt + password), so the real password is never saved.
    // ---------------------------------------------------------------------------
    string randomSalt() {
        static std::mt19937_64 generator{ std::random_device{}() };
        static const char digits[] = "0123456789abcdef";
        string salt;
        for (int i = 0; i < 16; ++i) salt += digits[generator() % 16];
        return salt;
    }

    bool createUser(const string& fullName, const string& username, const string& password, const string& email,
        const string& phone, const string& role) {
        const string salt = randomSalt();
        return execute("INSERT INTO `user` (full_name, username, password, email, phone, role) VALUES ('" + escapeSql(fullName) + "', '" +
            escapeSql(username) + "', CONCAT('" + salt + "', SHA2(CONCAT('" + salt + "', '" + escapeSql(password) + "'), 256)), '" +
            escapeSql(email) + "', '" + escapeSql(phone) + "', '" + role + "')", true);
    }

    // ---------------------------------------------------------------------------
    // Connection settings and database setup
    // ---------------------------------------------------------------------------
    bool loadConfigFile() {
        std::ifstream file(CONFIG_FILE);
        if (!file) return false;
        string line;
        while (getline(file, line)) {
            line = trim(line);
            if (line.empty() || line[0] == '#') continue;
            const size_t equals = line.find('=');
            if (equals == string::npos) continue;
            const string key = trim(line.substr(0, equals));
            const string value = trim(line.substr(equals + 1));
            if (key == "host") config.host = value;
            else if (key == "user") config.user = value;
            else if (key == "password") config.password = value;
            else if (key == "port") {
                int port = 0;
                if (parseInt(value, 1, 65535, port)) config.port = static_cast<unsigned int>(port);
            }
        }
        return true;
    }

    void saveConfigFile() {
        std::ofstream file(CONFIG_FILE);
        file << "# Local database settings. Do NOT upload this file to GitHub.\n";
        file << "host=" << config.host << "\n";
        file << "port=" << config.port << "\n";
        file << "user=" << config.user << "\n";
        file << "password=" << config.password << "\n";
    }

    void askForPassword() {
        config.password = inputPassword("MySQL password for user '" + config.user + "' (leave blank if none): ", false);
    }

    bool initializeDatabase() {
        if (!execute("CREATE DATABASE IF NOT EXISTS " + DB_NAME + " CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci")) return false;
        if (mysql_select_db(database, DB_NAME.c_str()) != 0) {
            error("Could not select database: " + string(mysql_error(database)));
            return false;
        }

        const vector<string> schema = {
            "CREATE TABLE IF NOT EXISTS `user` ("
            "user_id INT AUTO_INCREMENT PRIMARY KEY, full_name VARCHAR(100) NOT NULL, username VARCHAR(30) NOT NULL UNIQUE, "
            "password VARCHAR(255) NOT NULL, email VARCHAR(100) NOT NULL, phone VARCHAR(15) NOT NULL, "
            "role ENUM('ADMIN','CUSTOMER') NOT NULL DEFAULT 'CUSTOMER') ENGINE = InnoDB",

            "CREATE TABLE IF NOT EXISTS movie ("
            "movie_id INT AUTO_INCREMENT PRIMARY KEY, title VARCHAR(100) NOT NULL, genre VARCHAR(30) NOT NULL, "
            "language VARCHAR(20) NOT NULL, duration_min INT NOT NULL, rating VARCHAR(5) NOT NULL, "
            "status ENUM('ACTIVE','ARCHIVED') NOT NULL DEFAULT 'ACTIVE') ENGINE = InnoDB",

            "CREATE TABLE IF NOT EXISTS hall ("
            "hall_id INT PRIMARY KEY, hall_name VARCHAR(20) NOT NULL UNIQUE, hall_type ENUM('BIG','SMALL') NOT NULL, "
            "total_seats INT NOT NULL) ENGINE = InnoDB",

            "CREATE TABLE IF NOT EXISTS seat ("
            "seat_id INT AUTO_INCREMENT PRIMARY KEY, hall_id INT NOT NULL, seat_row CHAR(1) NOT NULL, seat_number INT NOT NULL, "
            "UNIQUE KEY unique_seat (hall_id, seat_row, seat_number), "
            "FOREIGN KEY (hall_id) REFERENCES hall (hall_id)) ENGINE = InnoDB",

            "CREATE TABLE IF NOT EXISTS showtime ("
            "showtime_id INT AUTO_INCREMENT PRIMARY KEY, movie_id INT NOT NULL, hall_id INT NOT NULL, show_date DATE NOT NULL, "
            "start_time TIME NOT NULL, ticket_price DECIMAL(6,2) NOT NULL, "
            "status ENUM('SCHEDULED','CANCELLED') NOT NULL DEFAULT 'SCHEDULED', "
            "FOREIGN KEY (movie_id) REFERENCES movie (movie_id), FOREIGN KEY (hall_id) REFERENCES hall (hall_id)) ENGINE = InnoDB",

            "CREATE TABLE IF NOT EXISTS booking ("
            "booking_id INT AUTO_INCREMENT PRIMARY KEY, user_id INT NOT NULL, showtime_id INT NOT NULL, "
            "booking_date DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP, num_tickets INT NOT NULL, subtotal DECIMAL(8,2) NOT NULL, "
            "discount DECIMAL(8,2) NOT NULL DEFAULT 0, total_amount DECIMAL(8,2) NOT NULL, "
            "status ENUM('CONFIRMED','CANCELLED') NOT NULL DEFAULT 'CONFIRMED', "
            "FOREIGN KEY (user_id) REFERENCES `user` (user_id), FOREIGN KEY (showtime_id) REFERENCES showtime (showtime_id)) ENGINE = InnoDB",

            "CREATE TABLE IF NOT EXISTS booking_seat ("
            "booking_id INT NOT NULL, seat_id INT NOT NULL, PRIMARY KEY (booking_id, seat_id), "
            "FOREIGN KEY (booking_id) REFERENCES booking (booking_id), FOREIGN KEY (seat_id) REFERENCES seat (seat_id)) ENGINE = InnoDB" };

        for (const string& command : schema) {
            if (!execute(command)) return false;
        }

        // The 8 fixed halls (BR8): Halls 1-4 big-screen, Halls 5-8 small-screen, 40 seats each.
        if (intScalar("SELECT COUNT(*) FROM hall") == 0) {
            string halls = "INSERT INTO hall (hall_id, hall_name, hall_type, total_seats) VALUES ";
            for (int h = 1; h <= 8; ++h) {
                halls += string(h > 1 ? ", " : "") + "(" + to_string(h) + ", 'Hall " + to_string(h) + "', '" + (h <= 4 ? "BIG" : "SMALL") +
                    "', " + to_string(SEAT_ROWS * SEATS_PER_ROW) + ")";
            }
            if (!execute(halls)) return false;
        }
        if (intScalar("SELECT COUNT(*) FROM seat") == 0) {
            string seats = "INSERT INTO seat (hall_id, seat_row, seat_number) VALUES ";
            bool first = true;
            for (int h = 1; h <= 8; ++h) {
                for (int r = 0; r < SEAT_ROWS; ++r) {
                    for (int c = 1; c <= SEATS_PER_ROW; ++c) {
                        seats += string(first ? "" : ", ") + "(" + to_string(h) + ", '" + string(1, static_cast<char>('A' + r)) + "', " +
                            to_string(c) + ")";
                        first = false;
                    }
                }
            }
            if (!execute(seats)) return false;
        }
        if (intScalar("SELECT COUNT(*) FROM `user` WHERE role = 'ADMIN'") == 0) {
            if (!createUser("Cinema Administrator", "admin", "admin123", "admin@ctbs.local", "0123456789", "ADMIN")) return false;
        }

        // Sample movies of different genres and showtimes for the next 3 days (only added when there are no movies yet).
        if (intScalar("SELECT COUNT(*) FROM movie") == 0) {
            if (!execute("INSERT INTO movie (movie_id, title, genre, language, duration_min, rating) VALUES "
                "(1, 'Iron Monsoon', 'Action', 'English', 132, 'P13'), (2, 'Starfall Horizon', 'Sci-Fi', 'English', 148, 'P13'), "
                "(3, 'Kampung Legends', 'Comedy', 'Malay', 112, 'U'), (4, 'The Quiet Hall', 'Horror', 'English', 96, '18'), "
                "(5, 'Midnight Express Line', 'Thriller', 'English', 121, 'P13'), (6, 'Little Comet', 'Animation', 'English', 95, 'U'), "
                "(7, 'Hearts of Melaka', 'Romance', 'Malay', 118, 'P13'), (8, 'The Last Lantern', 'Drama', 'Tamil', 126, 'P13')"))
                return false;
            string showtimes = "INSERT INTO showtime (movie_id, hall_id, show_date, start_time, ticket_price) VALUES ";
            bool first = true;
            for (int day = 1; day <= 3; ++day) {
                for (int hall = 1; hall <= 8; ++hall) {
                    for (int slot = 0; slot < 2; ++slot) {
                        const int movieId = (hall + day + slot * 3) % 8 + 1;
                        showtimes += string(first ? "" : ", ") + "(" + to_string(movieId) + ", " + to_string(hall) + ", CURDATE() + INTERVAL " +
                            to_string(day) + " DAY, '" + (slot == 0 ? "14:00:00" : "19:30:00") + "', " + (hall <= 4 ? "15.00" : "12.00") + ")";
                        first = false;
                    }
                }
            }
            if (!execute(showtimes)) return false;
        }
        return true;
    }

    bool connectOnce() {
        database = mysql_init(nullptr);
        if (!database) {
            error("Could not initialise the MySQL client.");
            return false;
        }
        mysql_options(database, MYSQL_SET_CHARSET_NAME, "utf8mb4");
        if (!mysql_real_connect(database, config.host.c_str(), config.user.c_str(), config.password.c_str(), nullptr, config.port, nullptr, 0)) {
            error("Could not connect to MySQL: " + string(mysql_error(database)));
            mysql_close(database);
            database = nullptr;
            return false;
        }
        return true;
    }

    bool connectDatabase() {
        const bool hadConfig = loadConfigFile();
        if (!hadConfig) {
            notice("No " + string(CONFIG_FILE) + " found. Let's set up the database connection.");
            askForPassword();
        }
        while (!connectOnce()) {
            notice("Check that MySQL is running and that the password is correct.");
            if (!askYesNo("Enter the password again?")) return false;
            askForPassword();
        }
        if (!hadConfig && askYesNo("Save these settings to " + string(CONFIG_FILE) + " for next time?")) saveConfigFile();
        return initializeDatabase();
    }

    void closeDatabase() {
        if (database) {
            mysql_close(database);
            database = nullptr;
        }
    }

    // ===========================================================================
    // 1.0 USER AND LOGIN MANAGEMENT
    // ===========================================================================
    bool isCustomer(int userId) {
        return intScalar("SELECT COUNT(*) FROM `user` WHERE user_id = " + to_string(userId) + " AND role = 'CUSTOMER'") > 0;
    }

    void showCustomers(const string& search = "") {
        string where = " WHERE role = 'CUSTOMER'";
        if (!search.empty())
            where += " AND (username LIKE '%" + escapeSql(search) + "%' OR full_name LIKE '%" + escapeSql(search) + "%')";
        MYSQL_RES* result = query("SELECT user_id, username, full_name, email, phone FROM `user`" + where + " ORDER BY user_id");
        if (!result) return;
        if (mysql_num_rows(result) == 0) {
            notice("No customers found.");
            mysql_free_result(result);
            return;
        }
        cout << BOLD << std::left << std::setw(6) << "ID" << std::setw(18) << "Username" << std::setw(28) << "Full name"
            << std::setw(28) << "E-mail" << "Phone" << RESET << "\n";
        printTableLine(92);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(6) << cell(row, 0) << std::setw(18) << cell(row, 1) << std::setw(28) << cell(row, 2)
                << std::setw(28) << cell(row, 3) << cell(row, 4) << "\n";
        }
        cout << YELLOW << mysql_num_rows(result) << " customer(s) found." << RESET << "\n";
        mysql_free_result(result);
    }

    // Used by customer registration (1.1) and by the administrator (1.4 Add customer).
    FormResult enterNewCustomer() {
        notice("Enter 0 at any prompt to go back.");
        const auto fullName = inputTextOrBack("Full name : ", 100);
        if (!fullName) return FormResult::Cancelled;
        const auto email = inputValidatedOrBack("E-mail    : ", validEmail, "Invalid e-mail format (example: name@domain.com).");
        if (!email) return FormResult::Cancelled;
        const auto phone = inputValidatedOrBack("Phone     : ", validPhone, "Phone number must be 10 or 11 digits, for example 0172659374.");
        if (!phone) return FormResult::Cancelled;
        string username;
        while (true) {
            const auto value = inputOrBack("Username  : ");
            if (!value) return FormResult::Cancelled;
            username = *value;
            if (!validUsername(username)) {
                error("Use 3-30 letters, numbers or underscores only.");
            }
            else if (intScalar("SELECT COUNT(*) FROM `user` WHERE username = '" + escapeSql(username) + "'") > 0) {
                error("Username already taken. Please choose another.");  // BR3
            }
            else {
                break;
            }
        }
        string password;
        while (true) {
            const auto value = inputPasswordOrBack("Password  : ");
            if (!value) return FormResult::Cancelled;
            password = *value;
            if (password.size() >= 4) break;
            error("The password must be at least 4 characters.");
        }
        return createUser(*fullName, username, password, *email, *phone, "CUSTOMER") ? FormResult::Saved : FormResult::Failed;
    }

    void registerCustomer() {
        header("CUSTOMER REGISTRATION");
        const FormResult result = enterNewCustomer();
        if (result == FormResult::Cancelled) return;
        if (result == FormResult::Saved) success("Registration successful. You may now log in.");
        else error("The account could not be created. Please try again.");
        pauseScreen();
    }

    // 1.2 Login and 1.3 Verify role (BR1, BR2)
    bool login(User& user) {
        header("LOGIN");
        notice("Enter 0 at any prompt to go back.");
        const auto username = inputOrBack("Username : ");
        if (!username) return false;
        const auto password = inputPasswordOrBack("Password : ");
        if (!password) return false;
        MYSQL_RES* result = query("SELECT user_id, username, full_name, role FROM `user` WHERE username COLLATE utf8mb4_bin = '" + escapeSql(*username) +
            "' AND password = CONCAT(LEFT(password, 16), SHA2(CONCAT(LEFT(password, 16), '" + escapeSql(*password) + "'), 256))");
        if (!result) return false;
        MYSQL_ROW row = mysql_fetch_row(result);
        if (!row) {
            error("Invalid username or password. Please try again.");
            mysql_free_result(result);
            pauseScreen();
            return false;
        }
        user.id = std::stoi(cell(row, 0));
        user.username = cell(row, 1);
        user.fullName = cell(row, 2);
        user.role = cell(row, 3);
        mysql_free_result(result);
        success("Login successful. Welcome, " + user.fullName + "! (" + (user.role == "ADMIN" ? "Administrator" : "Customer") + ")");
        pauseScreen();
        return true;
    }

    void addCustomer() {
        header("USER MANAGEMENT / ADD CUSTOMER");
        const FormResult result = enterNewCustomer();
        if (result == FormResult::Cancelled) return;
        if (result == FormResult::Saved) success("Customer account created.");
        else error("The account could not be created.");
        pauseScreen();
    }

    void updateCustomer() {
        header("USER MANAGEMENT / UPDATE CUSTOMER");
        showCustomers();
        const auto idOpt = inputIntOrBack("\nCustomer ID (0 = back): ", 1);
        if (!idOpt) return;
        const int id = *idOpt;
        if (!isCustomer(id)) {
            error("Customer not found.");
            pauseScreen();
            return;
        }
        notice("Leave a field blank to keep its current value, or enter 0 to go back.");
        vector<string> changes;
        bool cancelled = false;
        const string name = optionalTextOrBack("New full name : ", 100, cancelled);
        if (cancelled) return;
        if (!name.empty()) changes.push_back("full_name = '" + escapeSql(name) + "'");
        while (true) {
            const string email = input("New e-mail    : ", false);
            if (email == "0") return;
            if (email.empty()) break;
            if (validEmail(email)) { changes.push_back("email = '" + escapeSql(email) + "'"); break; }
            error("Invalid e-mail format, leave blank, or enter 0 to go back.");
        }
        while (true) {
            const string phone = input("New phone     : ", false);
            if (phone == "0") return;
            if (phone.empty()) break;
            if (validPhone(phone)) { changes.push_back("phone = '" + escapeSql(phone) + "'"); break; }
            error("Phone number must be 10 or 11 digits, leave blank, or enter 0 to go back.");
        }
        if (changes.empty()) notice("No changes made.");
        else if (execute("UPDATE `user` SET " + joinChanges(changes) + " WHERE user_id = " + to_string(id))) success("Customer details updated.");
        pauseScreen();
    }

    void searchCustomer() {
        header("USER MANAGEMENT / SEARCH CUSTOMER");
        const auto term = inputOrBack("Search by name or username (0 = back): ");
        if (!term) return;
        cout << "\n";
        showCustomers(*term);
        pauseScreen();
    }

    void deleteCustomer() {
        header("USER MANAGEMENT / DELETE CUSTOMER");
        showCustomers();
        const auto idOpt = inputIntOrBack("\nCustomer ID (0 = back): ", 1);
        if (!idOpt) return;
        const int id = *idOpt;
        if (!isCustomer(id)) {
            error("Customer not found.");
        }
        else if (askYesNo("Delete this customer account?")) {
            if (execute("DELETE FROM `user` WHERE user_id = " + to_string(id) + " AND role = 'CUSTOMER'", true)) success("Customer account deleted.");
            else error("This customer has bookings, so the account is kept to protect the booking records.");
        }
        pauseScreen();
    }

    void userManagement() {
        while (true) {
            header("USER MANAGEMENT");
            cout << "[1] Add customer\n[2] View all customers\n[3] Update customer details\n[4] Search customer\n"
                "[5] Delete customer account\n[0] Back\n";
            const int choice = inputIntRange("\nEnter choice: ", 0, 99);
            if (choice == 0) return;
            if (choice == 1) addCustomer();
            else if (choice == 2) { header("USER MANAGEMENT / ALL CUSTOMERS"); showCustomers(); pauseScreen(); }
            else if (choice == 3) updateCustomer();
            else if (choice == 4) searchCustomer();
            else if (choice == 5) deleteCustomer();
            else { error("Invalid choice."); pauseScreen(); }
        }
    }

    // ===========================================================================
    // 2.0 MOVIE MANAGEMENT
    // ===========================================================================
    void showMovies(bool includeArchived, const string& search = "") {
        string where = includeArchived ? "" : " WHERE status = 'ACTIVE'";
        if (!search.empty()) where += string(where.empty() ? " WHERE " : " AND ") + "title LIKE '%" + escapeSql(search) + "%'";
        MYSQL_RES* result = query("SELECT movie_id, title, genre, language, duration_min, rating, status FROM movie" + where + " ORDER BY movie_id");
        if (!result) return;
        if (mysql_num_rows(result) == 0) {
            notice("No movies found.");
            mysql_free_result(result);
            return;
        }
        cout << BOLD << std::left << std::setw(5) << "ID" << std::setw(26) << "Title" << std::setw(14) << "Genre" << std::setw(12) << "Language"
            << std::setw(7) << "Mins" << std::setw(8) << "Rating" << "Status" << RESET << "\n";
        printTableLine(82);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(5) << cell(row, 0) << std::setw(26) << cell(row, 1) << std::setw(14) << cell(row, 2)
                << std::setw(12) << cell(row, 3) << std::setw(7) << cell(row, 4) << std::setw(8) << cell(row, 5)
                << (cell(row, 6) == "ACTIVE" ? GREEN : RED) << cell(row, 6) << RESET << "\n";
        }
        cout << YELLOW << mysql_num_rows(result) << " movie(s) found." << RESET << "\n";
        mysql_free_result(result);
    }

    // BR5: title, genre, language, duration and rating are required.
    void addMovie() {
        header("MOVIE MANAGEMENT / ADD MOVIE");
        notice("Enter 0 at any prompt to go back.");
        const auto title = inputTextOrBack("Title                     : ", 100);
        if (!title) return;
        const auto genre = inputTextOrBack("Genre                     : ", 30);
        if (!genre) return;
        const auto language = inputTextOrBack("Language                  : ", 20);
        if (!language) return;
        const auto duration = inputIntRangeOrBack("Duration in minutes (1-600): ", 1, 600);
        if (!duration) return;
        string rating;
        while (true) {
            const auto value = inputOrBack("Rating (e.g. U, P13, 18)  : ");
            if (!value) return;
            rating = toUpper(*value);
            if (rating.size() <= 5) break;
            error("The rating can be at most 5 characters.");
        }
        if (execute("INSERT INTO movie (title, genre, language, duration_min, rating) VALUES ('" + escapeSql(*title) + "', '" + escapeSql(*genre) +
            "', '" + escapeSql(*language) + "', " + to_string(*duration) + ", '" + escapeSql(rating) + "')"))
            success("Movie added.");
        pauseScreen();
    }

    void editMovie() {
        header("MOVIE MANAGEMENT / EDIT MOVIE");
        showMovies(true);
        const auto idOpt = inputIntOrBack("\nMovie ID to edit (0 = back): ", 1);
        if (!idOpt) return;
        const int id = *idOpt;
        if (intScalar("SELECT COUNT(*) FROM movie WHERE movie_id = " + to_string(id)) == 0) {
            error("Movie not found.");
            pauseScreen();
            return;
        }
        notice("Leave a field blank to keep its current value, or enter 0 to go back.");
        bool cancelled = false;
        const string title = optionalTextOrBack("New title    : ", 100, cancelled);
        if (cancelled) return;
        const string genre = optionalTextOrBack("New genre    : ", 30, cancelled);
        if (cancelled) return;
        const string language = optionalTextOrBack("New language : ", 20, cancelled);
        if (cancelled) return;
        const auto duration = optionalInt("New duration in minutes (1-600): ", 1, 600, cancelled);
        if (cancelled) return;
        const string rating = toUpper(optionalTextOrBack("New rating   : ", 5, cancelled));
        if (cancelled) return;
        vector<string> changes;
        if (!title.empty()) changes.push_back("title = '" + escapeSql(title) + "'");
        if (!genre.empty()) changes.push_back("genre = '" + escapeSql(genre) + "'");
        if (!language.empty()) changes.push_back("language = '" + escapeSql(language) + "'");
        if (duration) changes.push_back("duration_min = " + to_string(*duration));
        if (!rating.empty()) changes.push_back("rating = '" + escapeSql(rating) + "'");
        if (changes.empty()) notice("No changes made.");
        else if (execute("UPDATE movie SET " + joinChanges(changes) + " WHERE movie_id = " + to_string(id))) success("Movie updated.");
        pauseScreen();
    }

    void searchMovie() {
        header("MOVIE MANAGEMENT / SEARCH MOVIE");
        const auto term = inputOrBack("Search by title (0 = back): ");
        if (!term) return;
        cout << "\n";
        showMovies(true, *term);
        pauseScreen();
    }

    // BR6: a movie is archived instead of deleted, so old bookings and reports stay correct.
    void archiveMovie() {
        header("MOVIE MANAGEMENT / ARCHIVE MOVIE");
        showMovies(false);
        const auto idOpt = inputIntOrBack("\nMovie ID to archive (0 = back): ", 1);
        if (!idOpt) return;
        const int id = *idOpt;
        if (intScalar("SELECT COUNT(*) FROM movie WHERE movie_id = " + to_string(id) + " AND status = 'ACTIVE'") == 0) {
            error("Active movie not found.");
        }
        else if (askYesNo("Archive this movie? Customers will no longer see it")) {
            if (execute("UPDATE movie SET status = 'ARCHIVED' WHERE movie_id = " + to_string(id))) success("Movie archived.");
        }
        pauseScreen();
    }

    // BR7
    void restoreMovie() {
        header("MOVIE MANAGEMENT / RESTORE MOVIE");
        MYSQL_RES* result = query("SELECT movie_id, title FROM movie WHERE status = 'ARCHIVED' ORDER BY movie_id");
        if (!result) { pauseScreen(); return; }
        if (mysql_num_rows(result) == 0) {
            mysql_free_result(result);
            notice("There are no archived movies.");
            pauseScreen();
            return;
        }
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) cout << std::left << std::setw(5) << cell(row, 0) << cell(row, 1) << "\n";
        mysql_free_result(result);
        const auto idOpt = inputIntOrBack("\nMovie ID to restore (0 = back): ", 1);
        if (!idOpt) return;
        const int id = *idOpt;
        if (execute("UPDATE movie SET status = 'ACTIVE' WHERE movie_id = " + to_string(id) + " AND status = 'ARCHIVED'") && rowsChanged())
            success("Movie restored.");
        else
            error("Archived movie not found.");
        pauseScreen();
    }

    void movieManagement() {
        while (true) {
            header("MOVIE MANAGEMENT");
            cout << "[1] Add movie\n[2] View movies\n[3] Edit movie\n[4] Search movie\n[5] Archive movie\n[6] Restore archived movie\n[0] Back\n";
            const int choice = inputIntRange("\nEnter choice: ", 0, 99);
            if (choice == 0) return;
            if (choice == 1) addMovie();
            else if (choice == 2) { header("MOVIE MANAGEMENT / ALL MOVIES"); showMovies(true); pauseScreen(); }
            else if (choice == 3) editMovie();
            else if (choice == 4) searchMovie();
            else if (choice == 5) archiveMovie();
            else if (choice == 6) restoreMovie();
            else { error("Invalid choice."); pauseScreen(); }
        }
    }

    // ===========================================================================
    // 3.0 SHOWTIME MANAGEMENT
    // ===========================================================================
    void showHalls() {
        MYSQL_RES* result = query("SELECT hall_id, hall_name, hall_type, total_seats FROM hall ORDER BY hall_id");
        if (!result) return;
        cout << BOLD << std::left << std::setw(5) << "ID" << std::setw(12) << "Hall" << std::setw(16) << "Type" << "Seats" << RESET << "\n";
        printTableLine(45);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(5) << cell(row, 0) << std::setw(12) << cell(row, 1)
                << std::setw(16) << (cell(row, 2) == "BIG" ? "Big screen" : "Small screen") << cell(row, 3) << "\n";
        }
        mysql_free_result(result);
    }

    // Lists showtimes. "where" is an extra filter; bookable = only future, scheduled showtimes of active movies.
    void showShowtimes(bool bookable, const string& where = "") {
        string filter = bookable
            ? " WHERE s.status = 'SCHEDULED' AND m.status = 'ACTIVE' AND TIMESTAMP(s.show_date, s.start_time) > NOW()"
            : " WHERE 1 = 1";
        filter += where;
        MYSQL_RES* result = query(
            "SELECT s.showtime_id, m.title, m.genre, h.hall_name, DATE_FORMAT(s.show_date, '%d/%m/%Y'), TIME_FORMAT(s.start_time, '%H:%i'), "
            "s.ticket_price, h.total_seats - (SELECT COUNT(*) FROM booking b JOIN booking_seat bs ON bs.booking_id = b.booking_id "
            "WHERE b.showtime_id = s.showtime_id AND b.status = 'CONFIRMED'), "
            "CASE WHEN s.status = 'CANCELLED' THEN 'CANCELLED' WHEN TIMESTAMP(s.show_date, s.start_time) <= NOW() THEN 'PAST' ELSE 'OPEN' END "
            "FROM showtime s JOIN movie m ON m.movie_id = s.movie_id JOIN hall h ON h.hall_id = s.hall_id" + filter +
            " ORDER BY s.show_date, s.start_time, s.hall_id");
        if (!result) return;
        if (mysql_num_rows(result) == 0) {
            notice("No showtimes found.");
            mysql_free_result(result);
            return;
        }
        cout << BOLD << std::left << std::setw(5) << "ID" << std::setw(24) << "Movie" << std::setw(11) << "Genre" << std::setw(8) << "Hall"
            << std::setw(12) << "Date" << std::setw(7) << "Time" << std::setw(10) << "Price" << std::setw(11) << "Seats left" << "Status" << RESET << "\n";
        printTableLine(98);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            const string status = cell(row, 8);
            cout << std::left << std::setw(5) << cell(row, 0) << std::setw(24) << cell(row, 1) << std::setw(11) << cell(row, 2)
                << std::setw(8) << cell(row, 3) << std::setw(12) << cell(row, 4) << std::setw(7) << cell(row, 5)
                << std::setw(10) << (CURRENCY + cell(row, 6)) << std::setw(11) << cell(row, 7)
                << (status == "OPEN" ? GREEN : RED) << status << RESET << "\n";
        }
        mysql_free_result(result);
    }

    // BR9: two showtimes cannot overlap in the same hall (start time until the movie ends).
    bool hallIsFree(int hallId, const string& date, const string& time, int durationMinutes, int excludeShowtimeId) {
        const string start = "TIMESTAMP('" + date + "', '" + time + "')";
        return intScalar(
            "SELECT COUNT(*) FROM showtime s JOIN movie m ON m.movie_id = s.movie_id WHERE s.hall_id = " + to_string(hallId) +
            " AND s.status = 'SCHEDULED' AND s.showtime_id <> " + to_string(excludeShowtimeId) +
            " AND TIMESTAMP(s.show_date, s.start_time) < TIMESTAMPADD(MINUTE, " + to_string(durationMinutes) + ", " + start + ")" +
            " AND TIMESTAMPADD(MINUTE, m.duration_min, TIMESTAMP(s.show_date, s.start_time)) > " + start) == 0;
    }

    bool isFuture(const string& date, const string& time) {
        return intScalar("SELECT TIMESTAMP('" + date + "', '" + time + "') > NOW()") == 1;
    }

    void addShowtime() {
        header("SHOWTIME MANAGEMENT / ADD SHOWTIME");
        showMovies(false);
        notice("Enter 0 at any prompt to go back.");
        const auto movieIdOpt = inputIntOrBack("\nMovie ID (0 = back)      : ", 1);
        if (!movieIdOpt) return;
        const int movieId = *movieIdOpt;
        const int duration = intScalar("SELECT duration_min FROM movie WHERE movie_id = " + to_string(movieId) + " AND status = 'ACTIVE'");
        if (duration == 0) {
            error("Movie not found, or it is archived.");  // BR6
            pauseScreen();
            return;
        }
        cout << "\n";
        showHalls();
        const auto hallIdOpt = inputIntRangeOrBack("\nHall ID (1-8, 0 = back)  : ", 1, 8);
        if (!hallIdOpt) return;
        const int hallId = *hallIdOpt;
        const auto dateOpt = inputDateOrBack("Date (DD/MM/YYYY)        : ");
        if (!dateOpt) return;
        const string date = *dateOpt;
        string time;
        while (true) {
            const auto timeOpt = inputTimeOrBack("Start time (HH:MM)       : ");
            if (!timeOpt) return;
            time = *timeOpt;
            if (!isFuture(date, time)) error("The showtime must be in the future.");
            else if (!hallIsFree(hallId, date, time, duration, 0))
                error("Hall " + to_string(hallId) + " already has a showtime at this time. Please choose another time.");
            else break;
        }
        const auto priceOpt = inputMoneyOrBack("Ticket price (RM)        : ", 0.01, 1000);  // BR10
        if (!priceOpt) return;
        const double price = *priceOpt;
        if (execute("INSERT INTO showtime (movie_id, hall_id, show_date, start_time, ticket_price) VALUES (" + to_string(movieId) + ", " +
            to_string(hallId) + ", '" + date + "', '" + time + "', " + money(price) + ")"))
            success("Showtime added successfully.");
        pauseScreen();
    }

    void editShowtime() {
        header("SHOWTIME MANAGEMENT / EDIT SHOWTIME");
        showShowtimes(false, " AND s.status = 'SCHEDULED'");
        const auto idOpt = inputIntOrBack("\nShowtime ID to edit (0 = back): ", 1);
        if (!idOpt) return;
        const int id = *idOpt;
        MYSQL_RES* info = query("SELECT s.hall_id, m.duration_min, s.show_date, s.start_time FROM showtime s JOIN movie m ON m.movie_id = s.movie_id "
            "WHERE s.showtime_id = " + to_string(id) + " AND s.status = 'SCHEDULED'");
        if (!info) { pauseScreen(); return; }
        MYSQL_ROW row = mysql_fetch_row(info);
        if (!row) {
            mysql_free_result(info);
            error("Scheduled showtime not found.");
            pauseScreen();
            return;
        }
        const int hallId = std::stoi(cell(row, 0));
        const int duration = std::stoi(cell(row, 1));
        const string oldDate = cell(row, 2), oldTime = cell(row, 3);
        mysql_free_result(info);

        notice("Leave a field blank to keep its current value, or enter 0 to go back.");
        bool cancelled = false;
        const auto newDate = optionalDate("New date (DD/MM/YYYY) : ", cancelled);
        if (cancelled) return;
        const auto newTime = optionalTime("New start time (HH:MM): ", cancelled);
        if (cancelled) return;
        const auto newPrice = optionalMoney("New ticket price (RM) : ", 0.01, 1000, cancelled);
        if (cancelled) return;
        vector<string> changes;
        if (newDate || newTime) {
            const string date = newDate ? *newDate : oldDate;
            const string time = newTime ? *newTime : oldTime;
            if (!isFuture(date, time)) {
                error("The showtime must be in the future.");
                pauseScreen();
                return;
            }
            if (!hallIsFree(hallId, date, time, duration, id)) {
                error("That hall already has a showtime at this time.");  // BR9
                pauseScreen();
                return;
            }
            changes.push_back("show_date = '" + date + "'");
            changes.push_back("start_time = '" + time + "'");
        }
        if (newPrice) changes.push_back("ticket_price = " + money(*newPrice));
        if (changes.empty()) notice("No changes made.");
        else if (execute("UPDATE showtime SET " + joinChanges(changes) + " WHERE showtime_id = " + to_string(id)))
            success("Showtime updated. (Existing bookings keep the price they were booked at.)");
        pauseScreen();
    }

    void searchShowtime(bool customerView) {
        header(customerView ? "SEARCH SHOWTIMES" : "SHOWTIME MANAGEMENT / SEARCH SHOWTIME");
        const auto termOpt = inputOrBack("Search by movie title, genre or date (DD/MM/YYYY, 0 = back): ");
        if (!termOpt) return;
        const string term = *termOpt;
        string date;
        const string where = parseDate(term, date) ? " AND s.show_date = '" + date + "'"
            : " AND (m.title LIKE '%" + escapeSql(term) + "%' OR m.genre LIKE '%" + escapeSql(term) + "%')";
        cout << "\n";
        showShowtimes(customerView, where);
        pauseScreen();
    }

    // BR11: a cancelled showtime is hidden from customers and cannot be booked;
    // its confirmed bookings are cancelled too, so the seats are released.
    void cancelShowtime() {
        header("SHOWTIME MANAGEMENT / CANCEL SHOWTIME");
        showShowtimes(false, " AND s.status = 'SCHEDULED'");
        const auto idOpt = inputIntOrBack("\nShowtime ID to cancel (0 = back): ", 1);
        if (!idOpt) return;
        const int id = *idOpt;
        if (intScalar("SELECT COUNT(*) FROM showtime WHERE showtime_id = " + to_string(id) + " AND status = 'SCHEDULED'") == 0) {
            error("Scheduled showtime not found.");
            pauseScreen();
            return;
        }
        const int bookings = intScalar("SELECT COUNT(*) FROM booking WHERE showtime_id = " + to_string(id) + " AND status = 'CONFIRMED'");
        const string question = bookings > 0
            ? "Cancel this showtime and its " + to_string(bookings) + " confirmed booking(s)?"
            : "Cancel this showtime?";
        if (askYesNo(question)) {
            const bool ok = execute("START TRANSACTION") &&
                execute("UPDATE booking SET status = 'CANCELLED' WHERE showtime_id = " + to_string(id) + " AND status = 'CONFIRMED'") &&
                execute("UPDATE showtime SET status = 'CANCELLED' WHERE showtime_id = " + to_string(id));
            if (ok) {
                execute("COMMIT");
                success("Showtime cancelled." + (bookings > 0 ? " " + to_string(bookings) + " booking(s) were cancelled and the seats released." : string()));
            }
            else {
                execute("ROLLBACK", true);
                error("The showtime could not be cancelled.");
            }
        }
        pauseScreen();
    }

    void showtimeManagement() {
        while (true) {
            header("SHOWTIME MANAGEMENT");
            cout << "[1] View the 8 halls\n[2] Add showtime\n[3] View showtimes\n[4] Edit showtime\n[5] Search showtime\n[6] Cancel showtime\n[0] Back\n";
            const int choice = inputIntRange("\nEnter choice: ", 0, 99);
            if (choice == 0) return;
            if (choice == 1) { header("SHOWTIME MANAGEMENT / HALLS"); showHalls(); pauseScreen(); }
            else if (choice == 2) addShowtime();
            else if (choice == 3) { header("SHOWTIME MANAGEMENT / ALL SHOWTIMES"); showShowtimes(false); pauseScreen(); }
            else if (choice == 4) editShowtime();
            else if (choice == 5) searchShowtime(false);
            else if (choice == 6) cancelShowtime();
            else { error("Invalid choice."); pauseScreen(); }
        }
    }

    // ===========================================================================
    // 4.0 SEAT AND BOOKING MANAGEMENT
    // ===========================================================================
    // Fills booked[row][seat] for one showtime; returns the number of available seats.
    int loadSeatMap(int showtimeId, bool booked[SEAT_ROWS][SEATS_PER_ROW]) {
        for (int r = 0; r < SEAT_ROWS; ++r)
            for (int c = 0; c < SEATS_PER_ROW; ++c) booked[r][c] = false;
        int bookedCount = 0;
        MYSQL_RES* result = query("SELECT se.seat_row, se.seat_number FROM booking b JOIN booking_seat bs ON bs.booking_id = b.booking_id "
            "JOIN seat se ON se.seat_id = bs.seat_id WHERE b.showtime_id = " + to_string(showtimeId) + " AND b.status = 'CONFIRMED'");
        if (result) {
            MYSQL_ROW row;
            while ((row = mysql_fetch_row(result))) {
                const int r = cell(row, 0)[0] - 'A';
                const int c = std::stoi(cell(row, 1)) - 1;
                if (r >= 0 && r < SEAT_ROWS && c >= 0 && c < SEATS_PER_ROW && !booked[r][c]) {
                    booked[r][c] = true;
                    ++bookedCount;
                }
            }
            mysql_free_result(result);
        }
        return SEAT_ROWS * SEATS_PER_ROW - bookedCount;
    }

    // 4.1 Display seat map (BR12): [ ] available, [X] booked.
    void showSeatMap(int showtimeId) {
        const string title = scalar("SELECT CONCAT(m.title, '  |  ', h.hall_name, '  |  ', DATE_FORMAT(s.show_date, '%d/%m/%Y'), ' ', "
            "TIME_FORMAT(s.start_time, '%H:%i')) FROM showtime s JOIN movie m ON m.movie_id = s.movie_id JOIN hall h ON h.hall_id = s.hall_id "
            "WHERE s.showtime_id = " + to_string(showtimeId));
        bool booked[SEAT_ROWS][SEATS_PER_ROW];
        const int available = loadSeatMap(showtimeId, booked);

        cout << "\n" << BOLD << title << RESET << "\n\n";
        cout << "      " << CYAN << "+------------- SCREEN -------------+" << RESET << "\n";
        cout << "     ";
        for (int c = 1; c <= SEATS_PER_ROW; ++c) cout << std::right << std::setw(3) << c << " ";
        cout << "\n";
        for (int r = 0; r < SEAT_ROWS; ++r) {
            cout << "  " << static_cast<char>('A' + r) << "  ";
            for (int c = 0; c < SEATS_PER_ROW; ++c) {
                cout << (booked[r][c] ? RED + "[X]" : GREEN + "[ ]") << RESET << " ";
            }
            cout << "\n";
        }
        cout << "\n  " << GREEN << "[ ]" << RESET << " Available   " << RED << "[X]" << RESET << " Booked      Available: "
            << available << " / " << SEAT_ROWS * SEATS_PER_ROW << "\n\n";
    }

    // "C3" -> row 'C', number 3
    bool parseSeat(const string& text, char& row, int& number) {
        const string token = toUpper(trim(text));
        if (token.size() < 2 || token.size() > 3) return false;
        if (token[0] < 'A' || token[0] >= 'A' + SEAT_ROWS) return false;
        int n = 0;
        if (!parseInt(token.substr(1), 1, SEATS_PER_ROW, n)) return false;
        row = token[0];
        number = n;
        return true;
    }

    vector<string> splitSeats(const string& text) {
        vector<string> seats;
        std::set<string> seen;
        string current;
        auto flush = [&]() {
            if (!current.empty()) {
                const string seat = toUpper(current);
                if (seen.insert(seat).second) seats.push_back(seat);
                current.clear();
            }
            };
        for (char c : text) {
            if (c == ' ' || c == ',' || c == ';') flush();
            else current += c;
        }
        flush();
        return seats;
    }

    int findSeatId(int hallId, char row, int number) {
        return intScalar("SELECT seat_id FROM seat WHERE hall_id = " + to_string(hallId) + " AND seat_row = '" + string(1, row) +
            "' AND seat_number = " + to_string(number));
    }

    string idList(const vector<int>& ids) {
        string list;
        for (size_t i = 0; i < ids.size(); ++i) list += (i ? "," : "") + to_string(ids[i]);
        return list;
    }

    int countBookedSeats(int showtimeId, const vector<int>& seatIds) {
        return intScalar("SELECT COUNT(*) FROM booking b JOIN booking_seat bs ON bs.booking_id = b.booking_id WHERE b.showtime_id = " +
            to_string(showtimeId) + " AND b.status = 'CONFIRMED' AND bs.seat_id IN (" + idList(seatIds) + ")");
    }

    // 4.4 Calculate total and group discount (BR13, BR14)
    BookingTotal calculateBookingTotal(int tickets, double ticketPrice) {
        BookingTotal t;
        t.tickets = tickets;
        t.ticketPrice = ticketPrice;
        t.subtotal = roundMoney(tickets * ticketPrice);
        t.discount = (tickets >= GROUP_MIN_TICKETS) ? roundMoney(t.subtotal * GROUP_DISCOUNT_RATE) : 0.0;
        t.total = roundMoney(t.subtotal - t.discount);
        return t;
    }

    bool bookableShowtime(int showtimeId, int& hallId, double& price) {
        MYSQL_RES* result = query("SELECT s.hall_id, s.ticket_price FROM showtime s JOIN movie m ON m.movie_id = s.movie_id WHERE s.showtime_id = " +
            to_string(showtimeId) + " AND s.status = 'SCHEDULED' AND m.status = 'ACTIVE' AND TIMESTAMP(s.show_date, s.start_time) > NOW()");
        if (!result) return false;
        MYSQL_ROW row = mysql_fetch_row(result);
        if (!row) {
            mysql_free_result(result);
            return false;
        }
        hallId = std::stoi(cell(row, 0));
        price = std::stod(cell(row, 1));
        mysql_free_result(result);
        return true;
    }

    // 4.2 Select seats & create booking, 4.3 prevent double booking, 4.4 total and group discount
    bool bookTickets(int customerId) {
        showShowtimes(true);
        const auto showtimeIdOpt = inputIntOrBack("\nShowtime ID (0 = back): ", 1);
        if (!showtimeIdOpt) return false;
        const int showtimeId = *showtimeIdOpt;
        int hallId = 0;
        double price = 0;
        if (!bookableShowtime(showtimeId, hallId, price)) {
            error("That showtime is not available for booking.");  // BR11
            return true;
        }

        vector<string> labels;
        vector<int> seatIds;
        while (true) {
            showSeatMap(showtimeId);
            const string answer = input("Enter seats (e.g. C3,C4), or 0 / blank to go back: ", false);
            if (answer.empty() || answer == "0") {
                return false;
            }
            labels = splitSeats(answer);
            seatIds.clear();
            bool valid = !labels.empty();
            for (const string& label : labels) {
                char row = 0;
                int number = 0;
                if (!parseSeat(label, row, number)) {
                    error("\"" + label + "\" is not a valid seat. Use a row A-E and a seat 1-8, like C3.");
                    valid = false;
                    break;
                }
                const int seatId = findSeatId(hallId, row, number);
                if (seatId == 0) {
                    error("Seat " + label + " does not exist in this hall.");
                    valid = false;
                    break;
                }
                seatIds.push_back(seatId);
            }
            if (!valid) continue;
            if (countBookedSeats(showtimeId, seatIds) > 0) {
                error("Seat already booked. Please choose other seats.");  // BR12
                continue;
            }
            break;
        }

        const BookingTotal t = calculateBookingTotal(static_cast<int>(seatIds.size()), price);
        string seatText;
        for (size_t i = 0; i < labels.size(); ++i) seatText += (i ? ", " : "") + labels[i];
        cout << "\n" << YELLOW << "-- BOOKING SUMMARY ----------------------------" << RESET << "\n";
        cout << "Seats          : " << seatText << "\n";
        cout << "Tickets        : " << t.tickets << " x " << CURRENCY << money(t.ticketPrice) << "\n";
        cout << "Subtotal       : " << CURRENCY << money(t.subtotal) << "\n";
        if (t.discount > 0) cout << YELLOW << "Group discount : -" << CURRENCY << money(t.discount) << "  (4 or more tickets)" << RESET << "\n";
        cout << GREEN << BOLD << "Total payable  : " << CURRENCY << money(t.total) << RESET << "\n";
        cout << YELLOW << "-----------------------------------------------" << RESET << "\n";
        if (!askYesNo("Confirm booking?")) {
            notice("Booking cancelled.");
            return true;
        }

        // Save in one transaction. The showtime row is locked and the seats are checked again,
        // so two people can never book the same seat at the same time (BR12).
        if (!execute("START TRANSACTION")) return true;
        MYSQL_RES* lock = query("SELECT showtime_id FROM showtime WHERE showtime_id = " + to_string(showtimeId) + " FOR UPDATE");
        if (lock) mysql_free_result(lock);
        if (countBookedSeats(showtimeId, seatIds) > 0) {
            execute("ROLLBACK", true);
            error("Sorry, one of these seats was just booked by someone else. Nothing was booked.");
            return true;
        }
        bool ok = execute("INSERT INTO booking (user_id, showtime_id, num_tickets, subtotal, discount, total_amount) VALUES (" +
            to_string(customerId) + ", " + to_string(showtimeId) + ", " + to_string(t.tickets) + ", " + money(t.subtotal) + ", " +
            money(t.discount) + ", " + money(t.total) + ")");
        const string bookingId = to_string(mysql_insert_id(database));
        for (size_t i = 0; ok && i < seatIds.size(); ++i) {
            ok = execute("INSERT INTO booking_seat (booking_id, seat_id) VALUES (" + bookingId + ", " + to_string(seatIds[i]) + ")");
        }
        if (!ok) {
            execute("ROLLBACK", true);
            error("The booking could not be saved. Nothing was booked.");
            return true;
        }
        execute("COMMIT");
        success("Booking #" + bookingId + " confirmed. Total paid: " + CURRENCY + money(t.total));
        return true;
    }

    // 4.5 Display ticket history (BR17: customers see only their own bookings)
    void showBookings(const string& where) {
        MYSQL_RES* result = query(
            "SELECT b.booking_id, u.username, m.title, DATE_FORMAT(TIMESTAMP(s.show_date, s.start_time), '%d/%m/%Y %H:%i'), "
            "GROUP_CONCAT(CONCAT(se.seat_row, se.seat_number) ORDER BY se.seat_row, se.seat_number SEPARATOR ','), b.total_amount, b.status "
            "FROM booking b JOIN `user` u ON u.user_id = b.user_id JOIN showtime s ON s.showtime_id = b.showtime_id "
            "JOIN movie m ON m.movie_id = s.movie_id JOIN booking_seat bs ON bs.booking_id = b.booking_id "
            "JOIN seat se ON se.seat_id = bs.seat_id " + where +
            " GROUP BY b.booking_id, u.username, m.title, s.show_date, s.start_time, b.total_amount, b.status, b.booking_date"
            " ORDER BY b.booking_date DESC");
        if (!result) return;
        if (mysql_num_rows(result) == 0) {
            notice("No bookings found.");
            mysql_free_result(result);
            return;
        }
        cout << BOLD << std::left << std::setw(6) << "ID" << std::setw(14) << "Customer" << std::setw(24) << "Movie" << std::setw(18) << "Showtime"
            << std::setw(16) << "Seats" << std::setw(10) << "RM" << "Status" << RESET << "\n";
        printTableLine(98);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(6) << cell(row, 0) << std::setw(14) << cell(row, 1) << std::setw(24) << cell(row, 2)
                << std::setw(18) << cell(row, 3) << std::setw(16) << cell(row, 4) << std::setw(10) << cell(row, 5)
                << (cell(row, 6) == "CONFIRMED" ? GREEN : RED) << cell(row, 6) << RESET << "\n";
        }
        cout << YELLOW << mysql_num_rows(result) << " booking(s) found." << RESET << "\n";
        mysql_free_result(result);
    }

    // 4.7 Search bookings (administrator)
    void searchBookings() {
        header("SEAT & BOOKING / SEARCH BOOKINGS");
        const auto termOpt = inputOrBack("Search by booking ID, customer username or movie title (0 = back): ");
        if (!termOpt) return;
        const string term = *termOpt;
        const string safe = escapeSql(term);
        string where = "WHERE (u.username LIKE '%" + safe + "%' OR u.full_name LIKE '%" + safe + "%' OR m.title LIKE '%" + safe + "%'";
        int number = 0;
        if (parseInt(term, 1, INT_MAX, number)) where += " OR b.booking_id = " + to_string(number);
        where += ")";
        cout << "\n";
        showBookings(where);
        pauseScreen();
    }

    // 4.6 Change booked seat (administrator only, same showtime, BR15)
    void changeBookedSeat() {
        header("SEAT & BOOKING / CHANGE BOOKED SEAT");
        const string open = "b.status = 'CONFIRMED' AND TIMESTAMP(s.show_date, s.start_time) > NOW()";
        showBookings("WHERE " + open);
        const auto bookingIdOpt = inputIntOrBack("\nBooking ID (0 = back): ", 1);
        if (!bookingIdOpt) return;
        const int bookingId = *bookingIdOpt;
        MYSQL_RES* info = query("SELECT b.showtime_id, s.hall_id FROM booking b JOIN showtime s ON s.showtime_id = b.showtime_id WHERE b.booking_id = " +
            to_string(bookingId) + " AND " + open);
        if (!info) { pauseScreen(); return; }
        MYSQL_ROW row = mysql_fetch_row(info);
        if (!row) {
            mysql_free_result(info);
            error("Confirmed booking for an upcoming showtime not found.");
            pauseScreen();
            return;
        }
        const int showtimeId = std::stoi(cell(row, 0)), hallId = std::stoi(cell(row, 1));
        mysql_free_result(info);

        showSeatMap(showtimeId);
        char seatRow = 0;
        int number = 0;
        const auto oldTextOpt = inputOrBack("Seat to change (e.g. C3, 0 = back): ");
        if (!oldTextOpt) return;
        const string oldText = *oldTextOpt;
        const int oldSeatId = parseSeat(oldText, seatRow, number) ? findSeatId(hallId, seatRow, number) : 0;
        if (oldSeatId == 0 || intScalar("SELECT COUNT(*) FROM booking_seat WHERE booking_id = " + to_string(bookingId) +
            " AND seat_id = " + to_string(oldSeatId)) == 0) {
            error("That seat is not part of this booking.");
            pauseScreen();
            return;
        }
        const auto newTextOpt = inputOrBack("New seat (e.g. D5, 0 = back)      : ");
        if (!newTextOpt) return;
        const string newText = *newTextOpt;
        const int newSeatId = parseSeat(newText, seatRow, number) ? findSeatId(hallId, seatRow, number) : 0;
        if (newSeatId == 0) {
            error("That seat does not exist in this hall.");
            pauseScreen();
            return;
        }
        if (!execute("START TRANSACTION")) { pauseScreen(); return; }
        MYSQL_RES* lock = query("SELECT showtime_id FROM showtime WHERE showtime_id = " + to_string(showtimeId) + " FOR UPDATE");
        if (lock) mysql_free_result(lock);
        if (countBookedSeats(showtimeId, { newSeatId }) > 0) {
            execute("ROLLBACK", true);
            error("That seat is already booked.");
        }
        else if (execute("UPDATE booking_seat SET seat_id = " + to_string(newSeatId) + " WHERE booking_id = " + to_string(bookingId) +
            " AND seat_id = " + to_string(oldSeatId))) {
            execute("COMMIT");
            success("Seat changed from " + toUpper(oldText) + " to " + toUpper(newText) + ".");
        }
        else {
            execute("ROLLBACK", true);
        }
        pauseScreen();
    }

    // 4.8 Cancel eligible booking (BR16: only before the showtime starts; BR17: customers cancel only their own)
    bool cancelBooking(const User& user) {
        string own = "b.status = 'CONFIRMED' AND TIMESTAMP(s.show_date, s.start_time) > NOW()";
        if (user.role == "CUSTOMER") own += " AND b.user_id = " + to_string(user.id);
        showBookings("WHERE " + own);
        const int id = inputInt("\nEnter booking ID to cancel (0 = back): ", 0);
        if (id == 0) return false;
        if (!askYesNo("Cancel booking #" + to_string(id) + "?")) return true;
        if (execute("UPDATE booking b JOIN showtime s ON s.showtime_id = b.showtime_id SET b.status = 'CANCELLED' WHERE b.booking_id = " +
            to_string(id) + " AND " + own) && rowsChanged())
            success("Booking #" + to_string(id) + " cancelled. The seats are available again.");
        else
            error("This booking cannot be cancelled (not found, not yours, already cancelled, or the show has started).");
        return true;
    }

    void adminBookTickets() {
        header("SEAT & BOOKING / BOOK TICKETS");
        showCustomers();
        const auto customerIdOpt = inputIntOrBack("\nCustomer ID (0 = back): ", 1);
        if (!customerIdOpt) return;
        const int customerId = *customerIdOpt;
        if (!isCustomer(customerId)) {
            error("Customer not found.");
            pauseScreen();
            return;
        }
        if (bookTickets(customerId)) pauseScreen();
    }

    void bookingManagement(const User& admin) {
        while (true) {
            header("SEAT & BOOKING MANAGEMENT");
            cout << "[1] Book tickets\n[2] View ticket history\n[3] Search bookings\n[4] Change booked seat\n[5] Cancel eligible booking\n[0] Back\n";
            const int choice = inputIntRange("\nEnter choice: ", 0, 99);
            if (choice == 0) return;
            if (choice == 1) adminBookTickets();
            else if (choice == 2) { header("SEAT & BOOKING / ALL BOOKINGS"); showBookings(""); pauseScreen(); }
            else if (choice == 3) searchBookings();
            else if (choice == 4) changeBookedSeat();
            else if (choice == 5) { header("SEAT & BOOKING / CANCEL BOOKING"); if (cancelBooking(admin)) pauseScreen(); }
            else { error("Invalid choice."); pauseScreen(); }
        }
    }

    // ===========================================================================
    // 5.0 REPORTING (administrator only, BR18)
    // ===========================================================================
    bool inputPeriod(string& from, string& to) {
        notice("Enter 0 at any prompt to go back.");
        while (true) {
            const auto fromOpt = inputDateOrBack("From (DD/MM/YYYY, 0 = back): ");
            if (!fromOpt) return false;
            const auto toOpt = inputDateOrBack("To   (DD/MM/YYYY, 0 = back): ");
            if (!toOpt) return false;
            from = *fromOpt;
            to = *toOpt;
            if (from <= to) return true;
            error("The 'From' date cannot be after the 'To' date.");
        }
    }

    string displayDate(const string& sqlDate) {
        return sqlDate.substr(8, 2) + "/" + sqlDate.substr(5, 2) + "/" + sqlDate.substr(0, 4);
    }

    // 5.1 Booking history report (BR19)
    void bookingHistoryReport() {
        header("REPORTS / BOOKING HISTORY REPORT");
        string from, to;
        if (!inputPeriod(from, to)) return;
        const string period = " WHERE DATE(b.booking_date) BETWEEN '" + from + "' AND '" + to + "'";
        MYSQL_RES* summary = query("SELECT COUNT(*), SUM(b.status = 'CONFIRMED'), SUM(b.status = 'CANCELLED') FROM booking b" + period);
        if (!summary) { pauseScreen(); return; }
        MYSQL_ROW row = mysql_fetch_row(summary);
        const string total = cell(row, 0), confirmed = row[1] ? cell(row, 1) : "0", cancelled = row[2] ? cell(row, 2) : "0";
        mysql_free_result(summary);

        header("BOOKING HISTORY REPORT  " + displayDate(from) + " - " + displayDate(to));
        cout << "Total bookings: " << total << "    Confirmed: " << confirmed << "    Cancelled: " << cancelled << "\n\n";
        MYSQL_RES* result = query("SELECT b.booking_id, DATE_FORMAT(b.booking_date, '%d/%m %H:%i'), u.username, m.title, b.num_tickets, "
            "b.total_amount, b.status FROM booking b JOIN `user` u ON u.user_id = b.user_id JOIN showtime s ON s.showtime_id = b.showtime_id "
            "JOIN movie m ON m.movie_id = s.movie_id" + period + " ORDER BY b.booking_date DESC");
        if (!result) { pauseScreen(); return; }
        if (mysql_num_rows(result) == 0) {
            notice("No bookings in this period.");
        }
        else {
            cout << BOLD << std::left << std::setw(6) << "ID" << std::setw(13) << "Date" << std::setw(16) << "Customer" << std::setw(24) << "Movie"
                << std::setw(5) << "Tix" << std::setw(10) << "RM" << "Status" << RESET << "\n";
            printTableLine(84);
            while ((row = mysql_fetch_row(result))) {
                cout << std::left << std::setw(6) << cell(row, 0) << std::setw(13) << cell(row, 1) << std::setw(16) << cell(row, 2)
                    << std::setw(24) << cell(row, 3) << std::setw(5) << cell(row, 4) << std::setw(10) << cell(row, 5) << cell(row, 6) << "\n";
            }
        }
        mysql_free_result(result);
        pauseScreen();
    }

    // 5.2 Sales report: tickets sold, discounts given and revenue per movie (BR20)
    void salesReport() {
        header("REPORTS / SALES REPORT");
        string from, to;
        if (!inputPeriod(from, to)) return;
        header("SALES REPORT  " + displayDate(from) + " - " + displayDate(to));
        MYSQL_RES* result = query("SELECT m.title, SUM(b.num_tickets), SUM(b.discount), SUM(b.total_amount) FROM booking b "
            "JOIN showtime s ON s.showtime_id = b.showtime_id JOIN movie m ON m.movie_id = s.movie_id "
            "WHERE b.status = 'CONFIRMED' AND s.show_date BETWEEN '" + from + "' AND '" + to + "' "
            "GROUP BY m.movie_id, m.title ORDER BY SUM(b.total_amount) DESC");
        if (!result) { pauseScreen(); return; }
        if (mysql_num_rows(result) == 0) {
            notice("No sales in this period.");
            mysql_free_result(result);
            pauseScreen();
            return;
        }
        cout << BOLD << std::left << std::setw(28) << "Movie" << std::right << std::setw(14) << "Tickets sold" << std::setw(16) << "Discount (RM)"
            << std::setw(16) << "Revenue (RM)" << RESET << "\n";
        printTableLine(74);
        int tickets = 0;
        double discount = 0, revenue = 0;
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            tickets += std::stoi(cell(row, 1));
            discount += std::stod(cell(row, 2));
            revenue += std::stod(cell(row, 3));
            cout << std::left << std::setw(28) << cell(row, 0) << std::right << std::setw(14) << cell(row, 1) << std::setw(16) << cell(row, 2)
                << std::setw(16) << cell(row, 3) << "\n";
        }
        mysql_free_result(result);
        printTableLine(74);
        cout << BOLD << std::left << std::setw(28) << "TOTAL" << std::right << std::setw(14) << tickets << std::setw(16) << money(discount)
            << std::setw(16) << money(revenue) << RESET << "\n";
        pauseScreen();
    }

    // 5.3 Seat occupancy report: seats booked / total seats x 100% per hall (BR21)
    void seatOccupancyReport() {
        header("REPORTS / SEAT OCCUPANCY REPORT");
        string from, to;
        if (!inputPeriod(from, to)) return;
        header("SEAT OCCUPANCY REPORT  " + displayDate(from) + " - " + displayDate(to));
        MYSQL_RES* result = query("SELECT h.hall_name, h.hall_type, COUNT(DISTINCT s.showtime_id), COUNT(bs.seat_id), "
            "COUNT(DISTINCT s.showtime_id) * h.total_seats FROM hall h "
            "LEFT JOIN showtime s ON s.hall_id = h.hall_id AND s.status = 'SCHEDULED' AND s.show_date BETWEEN '" + from + "' AND '" + to + "' "
            "LEFT JOIN booking b ON b.showtime_id = s.showtime_id AND b.status = 'CONFIRMED' "
            "LEFT JOIN booking_seat bs ON bs.booking_id = b.booking_id "
            "GROUP BY h.hall_id, h.hall_name, h.hall_type, h.total_seats ORDER BY h.hall_id");
        if (!result) { pauseScreen(); return; }
        cout << BOLD << std::left << std::setw(9) << "Hall" << std::setw(8) << "Type" << std::right << std::setw(11) << "Showtimes"
            << std::setw(15) << "Seats booked" << std::setw(14) << "Total seats" << std::setw(12) << "Occupancy" << RESET << "\n";
        printTableLine(69);
        int showtimes = 0, bookedSeats = 0, totalSeats = 0;
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            const int hallShowtimes = std::stoi(cell(row, 2)), hallBooked = std::stoi(cell(row, 3)), hallSeats = std::stoi(cell(row, 4));
            showtimes += hallShowtimes;
            bookedSeats += hallBooked;
            totalSeats += hallSeats;
            std::ostringstream percent;
            if (hallSeats > 0) percent << std::fixed << std::setprecision(1) << hallBooked * 100.0 / hallSeats << "%";
            else percent << "-";
            cout << std::left << std::setw(9) << cell(row, 0) << std::setw(8) << (cell(row, 1) == "BIG" ? "Big" : "Small") << std::right
                << std::setw(11) << hallShowtimes << std::setw(15) << hallBooked << std::setw(14) << hallSeats << std::setw(12) << percent.str() << "\n";
        }
        mysql_free_result(result);
        printTableLine(69);
        std::ostringstream overall;
        if (totalSeats > 0) overall << std::fixed << std::setprecision(1) << bookedSeats * 100.0 / totalSeats << "%";
        else overall << "-";
        cout << BOLD << std::left << std::setw(17) << "TOTAL" << std::right << std::setw(11) << showtimes << std::setw(15) << bookedSeats
            << std::setw(14) << totalSeats << std::setw(12) << overall.str() << RESET << "\n";
        pauseScreen();
    }

    void reportMenu() {
        while (true) {
            header("REPORTS");
            cout << "[1] Booking history report\n[2] Sales report\n[3] Seat occupancy report\n[0] Back\n";
            const int choice = inputIntRange("\nEnter choice: ", 0, 99);
            if (choice == 0) return;
            if (choice == 1) bookingHistoryReport();
            else if (choice == 2) salesReport();
            else if (choice == 3) seatOccupancyReport();
            else { error("Invalid choice."); pauseScreen(); }
        }
    }

    // ===========================================================================
    // MENUS (BR2: the menu depends on the role)
    // ===========================================================================
    void adminMenu(const User& admin) {
        while (true) {
            header("ADMINISTRATOR MENU  -  Logged in as: " + admin.username);
            cout << "[1] User Management\n[2] Movie Management\n[3] Showtime Management\n[4] Seat & Booking Management\n[5] Reports\n[0] Logout\n";
            const int choice = inputIntRange("\nEnter choice: ", 0, 99);
            if (choice == 0) return;
            if (choice == 1) userManagement();
            else if (choice == 2) movieManagement();
            else if (choice == 3) showtimeManagement();
            else if (choice == 4) bookingManagement(admin);
            else if (choice == 5) reportMenu();
            else { error("Invalid choice."); pauseScreen(); }
        }
    }

    void customerMenu(const User& customer) {
        while (true) {
            header("CUSTOMER MENU  -  Logged in as: " + customer.fullName);
            cout << "[1] View Movies & Showtimes\n[2] Search Showtimes\n[3] Book Tickets\n[4] My Ticket History\n[5] Cancel a Booking\n[0] Logout\n";
            const int choice = inputIntRange("\nEnter choice: ", 0, 99);
            if (choice == 0) return;
            if (choice == 1) {
                header("MOVIES & SHOWTIMES");
                showMovies(false);
                cout << "\n";
                showShowtimes(true);
                pauseScreen();
            }
            else if (choice == 2) searchShowtime(true);
            else if (choice == 3) { header("BOOK TICKETS"); if (bookTickets(customer.id)) pauseScreen(); }
            else if (choice == 4) { header("MY TICKET HISTORY"); showBookings("WHERE b.user_id = " + to_string(customer.id)); pauseScreen(); }
            else if (choice == 5) { header("CANCEL A BOOKING"); if (cancelBooking(customer)) pauseScreen(); }
            else { error("Invalid choice."); pauseScreen(); }
        }
    }

    void mainMenu() {
        while (true) {
            header("MAIN MENU");
            cout << "[1] Login\n[2] Register as a new customer\n[0] Exit\n";
            const int choice = inputIntRange("\nEnter choice: ", 0, 99);
            if (choice == 0) return;
            if (choice == 1) {
                User user;
                if (login(user)) {
                    if (user.role == "ADMIN") adminMenu(user);
                    else customerMenu(user);
                }
            }
            else if (choice == 2) registerCustomer();
            else { error("Invalid choice."); pauseScreen(); }
        }
    }

} // namespace

int main() {
    enableAnsiColors();
    header("STARTING APPLICATION");
    cout << YELLOW << "Connecting to MySQL database ...\n" << RESET;
    if (!connectDatabase()) {
        error("The application cannot start without MySQL.");
        pauseScreen();
        return 1;
    }
    success("Connected. Database is ready.");
    pauseScreen();
    mainMenu();
    closeDatabase();
    clearScreen();
    cout << CYAN << BOLD << "Thank you for using the Cinema Ticket Booking System. Goodbye!\n" << RESET;
    return 0;
}