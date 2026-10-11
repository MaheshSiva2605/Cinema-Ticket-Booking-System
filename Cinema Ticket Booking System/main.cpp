// Cinema Ticket Booking System - terminal application using MySQL C API.
// Build instructions are in README.md.
#include <mysql.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

using std::cin;
using std::cout;
using std::endl;
using std::getline;
using std::string;
using std::vector;

namespace {
    const char* DB_HOST = "127.0.0.1";
    const char* DB_USER = "root";
    const char* DB_PASSWORD = "MaheshSavage13?"; // Set this if your XAMPP MySQL root account has a password.
    const char* DB_NAME = "cinema_booking";

    const string RESET = "\033[0m";
    const string BOLD = "\033[1m";
    const string RED = "\033[31m";
    const string GREEN = "\033[32m";
    const string YELLOW = "\033[33m";
    const string BLUE = "\033[34m";
    const string MAGENTA = "\033[35m";
    const string CYAN = "\033[36m";
    const string WHITE = "\033[97m";

    MYSQL* database = nullptr;

    struct User {
        int id = 0;
        string username;
        string fullName;
        string role;
    };

    bool movieDetails(int movieId, double& price, int& seats);
    void showTakenSeats(int movieId);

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

    string currentDateTime() {
        const auto now = std::chrono::system_clock::now();
        const std::time_t time = std::chrono::system_clock::to_time_t(now);
        std::tm localTime{};
#ifdef _WIN32
        localtime_s(&localTime, &time);
#else
        localtime_r(&time, &localTime);
#endif
        std::ostringstream result;
        result << std::put_time(&localTime, "%A, %d %B %Y  %I:%M:%S %p");
        return result.str();
    }

    void header(const string& title) {
        clearScreen();
        cout << CYAN << BOLD << "===============================================================\n";
        cout << "                 CINEMA TICKET BOOKING SYSTEM\n";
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

    string input(const string& prompt, bool required = true) {
        while (true) {
            cout << WHITE << prompt << RESET;
            string value;
            getline(cin, value);
            value = trim(value);
            if (!required || !value.empty()) return value;
            cout << RED << "This value is required. Please try again.\n" << RESET;
        }
    }

    int inputInt(const string& prompt, int minimum = 0) {
        while (true) {
            const string value = input(prompt);
            try {
                size_t position = 0;
                int number = std::stoi(value, &position);
                if (position == value.size() && number >= minimum) return number;
            }
            catch (...) {
            }
            cout << RED << "Enter a whole number of at least " << minimum << ".\n" << RESET;
        }
    }

    double inputDouble(const string& prompt, double minimum = 0.0) {
        while (true) {
            const string value = input(prompt);
            try {
                size_t position = 0;
                double number = std::stod(value, &position);
                if (position == value.size() && number >= minimum) return number;
            }
            catch (...) {
            }
            cout << RED << "Enter a valid amount of at least " << minimum << ".\n" << RESET;
        }
    }

    bool askYesNo(const string& prompt) {
        while (true) {
            string answer = input(prompt + " (y/n): ");
            std::transform(answer.begin(), answer.end(), answer.begin(), [](unsigned char character) {
                return static_cast<char>(std::tolower(character));
                });
            if (answer == "y" || answer == "yes") return true;
            if (answer == "n" || answer == "no") return false;
            cout << RED << "Please answer y or n.\n" << RESET;
        }
    }

    string escapeSql(const string& value) {
        vector<char> escaped(value.size() * 2 + 1);
        const unsigned long length = mysql_real_escape_string(database, escaped.data(), value.c_str(),
            static_cast<unsigned long>(value.size()));
        return string(escaped.data(), length);
    }

    bool execute(const string& sql, bool quiet = false) {
        if (mysql_query(database, sql.c_str()) == 0) return true;
        if (!quiet) cout << RED << "Database error: " << mysql_error(database) << RESET << "\n";
        return false;
    }

    MYSQL_RES* query(const string& sql) {
        if (!execute(sql)) return nullptr;
        MYSQL_RES* result = mysql_store_result(database);
        if (!result && mysql_field_count(database) != 0) {
            cout << RED << "Could not read database result: " << mysql_error(database) << RESET << "\n";
        }
        return result;
    }

    void printTableLine(int width = 63) {
        cout << CYAN << string(width, '-') << RESET << "\n";
    }

    bool initializeDatabase() {
        if (!execute("CREATE DATABASE IF NOT EXISTS cinema_booking CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci")) return false;
        if (mysql_select_db(database, DB_NAME) != 0) {
            cout << RED << "Could not select database: " << mysql_error(database) << RESET << "\n";
            return false;
        }

        const vector<string> schema = {
            "CREATE TABLE IF NOT EXISTS users ("
            "id INT AUTO_INCREMENT PRIMARY KEY, username VARCHAR(50) NOT NULL UNIQUE, "
            "password VARCHAR(255) NOT NULL, full_name VARCHAR(100) NOT NULL, "
            "role ENUM('admin','customer') NOT NULL DEFAULT 'customer', created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP)",

            "CREATE TABLE IF NOT EXISTS movies ("
            "id INT AUTO_INCREMENT PRIMARY KEY, title VARCHAR(150) NOT NULL, genre VARCHAR(80) NOT NULL, "
            "duration_minutes INT NOT NULL, rating VARCHAR(20) NOT NULL, show_time DATETIME NOT NULL, "
            "ticket_price DECIMAL(10,2) NOT NULL, available_seats INT NOT NULL DEFAULT 100, created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP)",

            "CREATE TABLE IF NOT EXISTS foods ("
            "id INT AUTO_INCREMENT PRIMARY KEY, name VARCHAR(100) NOT NULL, category VARCHAR(50) NOT NULL, "
            "price DECIMAL(10,2) NOT NULL, stock INT NOT NULL DEFAULT 0, active TINYINT(1) NOT NULL DEFAULT 1)",

            "CREATE TABLE IF NOT EXISTS bookings ("
            "id INT AUTO_INCREMENT PRIMARY KEY, customer_id INT NOT NULL, movie_id INT NOT NULL, "
            "seat_number VARCHAR(12) NOT NULL, booking_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP, "
            "ticket_price DECIMAL(10,2) NOT NULL, status ENUM('booked','cancelled') NOT NULL DEFAULT 'booked', "
            "UNIQUE KEY unique_movie_seat (movie_id, seat_number), "
            "FOREIGN KEY (customer_id) REFERENCES users(id) ON DELETE CASCADE, "
            "FOREIGN KEY (movie_id) REFERENCES movies(id) ON DELETE CASCADE)",

            "CREATE TABLE IF NOT EXISTS food_orders ("
            "id INT AUTO_INCREMENT PRIMARY KEY, customer_id INT NOT NULL, booking_id INT NULL, "
            "food_id INT NOT NULL, quantity INT NOT NULL, unit_price DECIMAL(10,2) NOT NULL, "
            "ordered_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP, status VARCHAR(30) NOT NULL DEFAULT 'ordered', "
            "FOREIGN KEY (customer_id) REFERENCES users(id) ON DELETE CASCADE, "
            "FOREIGN KEY (booking_id) REFERENCES bookings(id) ON DELETE SET NULL, "
            "FOREIGN KEY (food_id) REFERENCES foods(id) ON DELETE RESTRICT)",

            "INSERT IGNORE INTO users (username, password, full_name, role) VALUES "
            "('admin', 'admin123', 'Cinema Owner', 'admin')",

            "INSERT IGNORE INTO movies (id, title, genre, duration_minutes, rating, show_time, ticket_price, available_seats) VALUES "
            "(1, 'Midnight Galaxy', 'Science Fiction', 125, 'PG-13', '2030-01-01 19:30:00', 12.50, 100)",

            "INSERT IGNORE INTO foods (id, name, category, price, stock, active) VALUES "
            "(1, 'Classic Popcorn', 'Snack', 4.50, 80, 1), "
            "(2, 'Cola', 'Drink', 3.00, 100, 1), "
            "(3, 'Nachos with Cheese', 'Snack', 6.00, 50, 1)"
        };

        for (const string& command : schema) {
            if (!execute(command)) return false;
        }
        return true;
    }

    bool connectDatabase() {
        database = mysql_init(nullptr);
        if (!database) {
            cout << RED << "Could not initialise the MySQL client.\n" << RESET;
            return false;
        }
        if (!mysql_real_connect(database, DB_HOST, DB_USER, DB_PASSWORD, nullptr, 0, nullptr, 0)) {
            cout << RED << "Could not connect to MySQL: " << mysql_error(database) << RESET << "\n";
            cout << YELLOW << "Start MySQL in XAMPP and verify DB_USER / DB_PASSWORD near the top of main.cpp.\n" << RESET;
            mysql_close(database);
            database = nullptr;
            return false;
        }
        return initializeDatabase();
    }

    void closeDatabase() {
        if (database) {
            mysql_close(database);
            database = nullptr;
        }
    }

    void showMovies(bool includePast = true) {
        const string filter = includePast ? "" : " WHERE show_time >= NOW()";
        MYSQL_RES* result = query("SELECT m.id, m.title, m.genre, m.duration_minutes, m.rating, DATE_FORMAT(m.show_time, '%d %b %Y %h:%i %p'), m.ticket_price, "
            "m.available_seats - (SELECT COUNT(*) FROM bookings b WHERE b.movie_id = m.id AND b.status = 'booked') AS seats_remaining "
            "FROM movies m" + filter + " ORDER BY m.show_time");
        if (!result) return;
        if (mysql_num_rows(result) == 0) {
            cout << YELLOW << "No movies found.\n" << RESET;
            mysql_free_result(result);
            return;
        }
        cout << BOLD << std::left << std::setw(4) << "ID" << std::setw(24) << "Title" << std::setw(16) << "Genre"
            << std::setw(7) << "Mins" << std::setw(10) << "Rating" << std::setw(22) << "Show time"
            << std::setw(10) << "Price" << "Seats" << RESET << "\n";
        printTableLine(110);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(4) << row[0] << std::setw(24) << row[1] << std::setw(16) << row[2]
                << std::setw(7) << row[3] << std::setw(10) << row[4] << std::setw(22) << row[5]
                << "$" << std::setw(9) << row[6] << row[7] << "\n";
        }
        mysql_free_result(result);
    }

    void showFoods(bool activeOnly = true) {
        const string filter = activeOnly ? " WHERE active = 1" : "";
        MYSQL_RES* result = query("SELECT id, name, category, price, stock, active FROM foods" + filter + " ORDER BY category, name");
        if (!result) return;
        if (mysql_num_rows(result) == 0) {
            cout << YELLOW << "No food or drink items found.\n" << RESET;
            mysql_free_result(result);
            return;
        }
        cout << BOLD << std::left << std::setw(5) << "ID" << std::setw(28) << "Item" << std::setw(15) << "Category"
            << std::setw(12) << "Price" << std::setw(8) << "Stock" << "Status" << RESET << "\n";
        printTableLine(78);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(5) << row[0] << std::setw(28) << row[1] << std::setw(15) << row[2]
                << "$" << std::setw(11) << row[3] << std::setw(8) << row[4]
                << (std::string(row[5]) == "1" ? GREEN + "Active" : RED + "Inactive") << RESET << "\n";
        }
        mysql_free_result(result);
    }

    void showCustomers() {
        MYSQL_RES* result = query("SELECT id, username, full_name, DATE_FORMAT(created_at, '%d %b %Y %h:%i %p') "
            "FROM users WHERE role = 'customer' ORDER BY id");
        if (!result) return;
        cout << BOLD << std::left << std::setw(6) << "ID" << std::setw(22) << "Username" << std::setw(30) << "Full name" << "Joined" << RESET << "\n";
        printTableLine(82);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(6) << row[0] << std::setw(22) << row[1] << std::setw(30) << row[2] << row[3] << "\n";
        }
        if (mysql_num_rows(result) == 0) cout << YELLOW << "No customer accounts yet.\n" << RESET;
        mysql_free_result(result);
    }

    bool recordExists(const string& table, int id) {
        MYSQL_RES* result = query("SELECT id FROM " + table + " WHERE id = " + std::to_string(id));
        if (!result) return false;
        const bool exists = mysql_num_rows(result) > 0;
        mysql_free_result(result);
        return exists;
    }

    void addMovie() {
        header("ADMIN / ADD MOVIE");
        const string title = input("Title: ");
        const string genre = input("Genre: ");
        const int duration = inputInt("Duration in minutes: ", 1);
        const string rating = input("Rating (e.g. PG-13): ");
        const string showTime = input("Show time (YYYY-MM-DD HH:MM:SS): ");
        const double price = inputDouble("Ticket price: ", 0.01);
        const int seats = inputInt("Available seats: ", 1);
        const string sql = "INSERT INTO movies (title, genre, duration_minutes, rating, show_time, ticket_price, available_seats) VALUES ('" +
            escapeSql(title) + "', '" + escapeSql(genre) + "', " + std::to_string(duration) + ", '" + escapeSql(rating) + "', '" +
            escapeSql(showTime) + "', " + std::to_string(price) + ", " + std::to_string(seats) + ")";
        if (execute(sql)) cout << GREEN << "Movie added successfully.\n" << RESET;
        pauseScreen();
    }

    void editMovie() {
        header("ADMIN / EDIT MOVIE");
        showMovies();
        const int id = inputInt("\nMovie ID to edit: ", 1);
        if (!recordExists("movies", id)) {
            cout << RED << "Movie not found.\n" << RESET;
            pauseScreen();
            return;
        }
        cout << YELLOW << "Leave a field blank to keep its current value.\n" << RESET;
        const string title = input("New title: ", false);
        const string genre = input("New genre: ", false);
        const string duration = input("New duration in minutes: ", false);
        const string rating = input("New rating: ", false);
        const string showTime = input("New show time (YYYY-MM-DD HH:MM:SS): ", false);
        const string price = input("New ticket price: ", false);
        const string seats = input("New available seats: ", false);
        vector<string> changes;
        if (!title.empty()) changes.push_back("title = '" + escapeSql(title) + "'");
        if (!genre.empty()) changes.push_back("genre = '" + escapeSql(genre) + "'");
        if (!duration.empty()) changes.push_back("duration_minutes = " + duration);
        if (!rating.empty()) changes.push_back("rating = '" + escapeSql(rating) + "'");
        if (!showTime.empty()) changes.push_back("show_time = '" + escapeSql(showTime) + "'");
        if (!price.empty()) changes.push_back("ticket_price = " + price);
        if (!seats.empty()) changes.push_back("available_seats = " + seats);
        if (changes.empty()) {
            cout << YELLOW << "No changes made.\n" << RESET;
        }
        else {
            string sql = "UPDATE movies SET ";
            for (size_t index = 0; index < changes.size(); ++index) sql += (index ? ", " : "") + changes[index];
            if (execute(sql + " WHERE id = " + std::to_string(id))) cout << GREEN << "Movie updated.\n" << RESET;
        }
        pauseScreen();
    }

    void deleteMovie() {
        header("ADMIN / DELETE MOVIE");
        showMovies();
        const int id = inputInt("\nMovie ID to delete: ", 1);
        if (!recordExists("movies", id)) {
            cout << RED << "Movie not found.\n" << RESET;
        }
        else if (askYesNo("Delete this movie and its ticket bookings?")) {
            if (execute("DELETE FROM movies WHERE id = " + std::to_string(id))) cout << GREEN << "Movie deleted.\n" << RESET;
        }
        pauseScreen();
    }

    void movieManagement() {
        while (true) {
            header("ADMIN / MOVIE MANAGEMENT");
            cout << "1. View movies\n2. Add movie\n3. Edit movie\n4. Delete movie\n0. Back\n";
            const int choice = inputInt("\nChoose an option: ", 0);
            if (choice == 0) return;
            if (choice == 1) { header("ADMIN / ALL MOVIES"); showMovies(); pauseScreen(); }
            else if (choice == 2) addMovie();
            else if (choice == 3) editMovie();
            else if (choice == 4) deleteMovie();
            else { cout << RED << "Invalid choice.\n" << RESET; pauseScreen(); }
        }
    }

    void addFood() {
        header("ADMIN / ADD FOOD OR DRINK");
        const string name = input("Item name: ");
        const string category = input("Category (Snack / Drink / Combo): ");
        const double price = inputDouble("Price: ", 0.01);
        const int stock = inputInt("Stock quantity: ", 0);
        if (execute("INSERT INTO foods (name, category, price, stock) VALUES ('" + escapeSql(name) + "', '" + escapeSql(category) + "', " +
            std::to_string(price) + ", " + std::to_string(stock) + ")")) {
            cout << GREEN << "Food/drink added successfully.\n" << RESET;
        }
        pauseScreen();
    }

    void editFood() {
        header("ADMIN / EDIT FOOD OR DRINK");
        showFoods(false);
        const int id = inputInt("\nItem ID to edit: ", 1);
        if (!recordExists("foods", id)) {
            cout << RED << "Item not found.\n" << RESET;
            pauseScreen();
            return;
        }
        cout << YELLOW << "Leave a field blank to keep its current value.\n" << RESET;
        const string name = input("New item name: ", false);
        const string category = input("New category: ", false);
        const string price = input("New price: ", false);
        const string stock = input("New stock: ", false);
        const string active = input("Set active (1) or inactive (0): ", false);
        vector<string> changes;
        if (!name.empty()) changes.push_back("name = '" + escapeSql(name) + "'");
        if (!category.empty()) changes.push_back("category = '" + escapeSql(category) + "'");
        if (!price.empty()) changes.push_back("price = " + price);
        if (!stock.empty()) changes.push_back("stock = " + stock);
        if (!active.empty() && (active == "0" || active == "1")) changes.push_back("active = " + active);
        if (changes.empty()) cout << YELLOW << "No changes made.\n" << RESET;
        else {
            string sql = "UPDATE foods SET ";
            for (size_t index = 0; index < changes.size(); ++index) sql += (index ? ", " : "") + changes[index];
            if (execute(sql + " WHERE id = " + std::to_string(id))) cout << GREEN << "Item updated.\n" << RESET;
        }
        pauseScreen();
    }

    void deleteFood() {
        header("ADMIN / DELETE FOOD OR DRINK");
        showFoods(false);
        const int id = inputInt("\nItem ID to delete: ", 1);
        if (!recordExists("foods", id)) cout << RED << "Item not found.\n" << RESET;
        else if (askYesNo("Permanently delete this item?")) {
            if (execute("DELETE FROM foods WHERE id = " + std::to_string(id))) cout << GREEN << "Item deleted.\n" << RESET;
        }
        pauseScreen();
    }

    void foodManagement() {
        while (true) {
            header("ADMIN / FOOD & DRINK MANAGEMENT");
            cout << "1. View menu\n2. Add item\n3. Edit item\n4. Delete item\n0. Back\n";
            const int choice = inputInt("\nChoose an option: ", 0);
            if (choice == 0) return;
            if (choice == 1) { header("ADMIN / FOOD & DRINK MENU"); showFoods(false); pauseScreen(); }
            else if (choice == 2) addFood();
            else if (choice == 3) editFood();
            else if (choice == 4) deleteFood();
            else { cout << RED << "Invalid choice.\n" << RESET; pauseScreen(); }
        }
    }

    void showAllBookings() {
        MYSQL_RES* result = query(
            "SELECT b.id, u.username, m.title, b.seat_number, DATE_FORMAT(m.show_time, '%d %b %Y %h:%i %p'), b.ticket_price, b.status "
            "FROM bookings b JOIN users u ON b.customer_id = u.id JOIN movies m ON b.movie_id = m.id ORDER BY b.booking_time DESC");
        if (!result) return;
        cout << BOLD << std::left << std::setw(6) << "ID" << std::setw(18) << "Customer" << std::setw(24) << "Movie"
            << std::setw(8) << "Seat" << std::setw(22) << "Show time" << std::setw(10) << "Price" << "Status" << RESET << "\n";
        printTableLine(100);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(6) << row[0] << std::setw(18) << row[1] << std::setw(24) << row[2]
                << std::setw(8) << row[3] << std::setw(22) << row[4] << "$" << std::setw(9) << row[5]
                << (std::string(row[6]) == "booked" ? GREEN : RED) << row[6] << RESET << "\n";
        }
        if (mysql_num_rows(result) == 0) cout << YELLOW << "No ticket bookings yet.\n" << RESET;
        mysql_free_result(result);
    }

    void addBookingForCustomer() {
        header("ADMIN / ADD TICKET");
        showCustomers();
        const int customerId = inputInt("\nCustomer ID: ", 1);
        MYSQL_RES* customer = query("SELECT id FROM users WHERE id = " + std::to_string(customerId) + " AND role = 'customer'");
        if (!customer || mysql_num_rows(customer) == 0) {
            cout << RED << "Customer not found.\n" << RESET;
            if (customer) mysql_free_result(customer);
            pauseScreen();
            return;
        }
        mysql_free_result(customer);
        cout << "\n";
        showMovies(false);
        const int movieId = inputInt("\nMovie ID: ", 1);
        double ticketPrice = 0;
        int availableSeats = 0;
        if (!movieDetails(movieId, ticketPrice, availableSeats) || availableSeats <= 0) {
            cout << RED << "Movie not found or its showtime has passed.\n" << RESET;
            pauseScreen();
            return;
        }
        showTakenSeats(movieId);
        const string seat = input("Seat number: ");
        if (execute("INSERT INTO bookings (customer_id, movie_id, seat_number, ticket_price) VALUES (" + std::to_string(customerId) + ", " +
            std::to_string(movieId) + ", '" + escapeSql(seat) + "', " + std::to_string(ticketPrice) + ")", true)) {
            cout << GREEN << "Ticket created for the customer.\n" << RESET;
        }
        else {
            cout << RED << "That seat is already booked for this movie.\n" << RESET;
        }
        pauseScreen();
    }

    void updateBooking() {
        header("ADMIN / MODIFY TICKET");
        showAllBookings();
        const int id = inputInt("\nBooking ID to modify: ", 1);
        if (!recordExists("bookings", id)) {
            cout << RED << "Booking not found.\n" << RESET;
            pauseScreen();
            return;
        }
        const string seat = input("New seat number (blank to keep): ", false);
        const string status = input("New status (booked/cancelled, blank to keep): ", false);
        vector<string> changes;
        if (status == "booked" && seat.empty()) {
            cout << RED << "Provide a seat number when setting a ticket to booked.\n" << RESET;
            pauseScreen();
            return;
        }
        if (status == "cancelled") {
            changes.push_back("seat_number = CONCAT('cancelled-', id)");
            changes.push_back("status = 'cancelled'");
        }
        else {
            if (!seat.empty()) changes.push_back("seat_number = '" + escapeSql(seat) + "'");
            if (status == "booked") changes.push_back("status = 'booked'");
        }
        if (changes.empty()) cout << YELLOW << "No changes made.\n" << RESET;
        else {
            string sql = "UPDATE bookings SET ";
            for (size_t index = 0; index < changes.size(); ++index) sql += (index ? ", " : "") + changes[index];
            if (execute(sql + " WHERE id = " + std::to_string(id))) cout << GREEN << "Ticket updated.\n" << RESET;
        }
        pauseScreen();
    }

    void deleteBooking() {
        header("ADMIN / DELETE TICKET");
        showAllBookings();
        const int id = inputInt("\nBooking ID to delete: ", 1);
        if (!recordExists("bookings", id)) cout << RED << "Booking not found.\n" << RESET;
        else if (askYesNo("Delete this ticket record?")) {
            if (execute("DELETE FROM bookings WHERE id = " + std::to_string(id))) cout << GREEN << "Ticket deleted. Seat released.\n" << RESET;
        }
        pauseScreen();
    }

    void ticketManagement() {
        while (true) {
            header("ADMIN / TICKET MANAGEMENT");
            cout << "1. View all tickets\n2. Add ticket\n3. Modify ticket\n4. Delete ticket\n0. Back\n";
            const int choice = inputInt("\nChoose an option: ", 0);
            if (choice == 0) return;
            if (choice == 1) { header("ADMIN / ALL TICKETS"); showAllBookings(); pauseScreen(); }
            else if (choice == 2) addBookingForCustomer();
            else if (choice == 3) updateBooking();
            else if (choice == 4) deleteBooking();
            else { cout << RED << "Invalid choice.\n" << RESET; pauseScreen(); }
        }
    }

    void addCustomer() {
        header("ADMIN / ADD CUSTOMER");
        const string fullName = input("Full name: ");
        const string username = input("Username: ");
        const string password = input("Temporary password: ");
        if (execute("INSERT INTO users (username, password, full_name, role) VALUES ('" + escapeSql(username) + "', '" + escapeSql(password) + "', '" +
            escapeSql(fullName) + "', 'customer')", true)) {
            cout << GREEN << "Customer account created.\n" << RESET;
        }
        else {
            cout << RED << "Could not create the account. The username may already be used.\n" << RESET;
        }
        pauseScreen();
    }

    void customerManagement() {
        while (true) {
            header("ADMIN / CUSTOMER MANAGEMENT");
            cout << "1. View customers\n2. Add customer\n3. Modify customer name\n4. Delete customer\n0. Back\n";
            const int choice = inputInt("\nChoose an option: ", 0);
            if (choice == 0) return;
            if (choice == 1) { header("ADMIN / CUSTOMERS"); showCustomers(); pauseScreen(); }
            else if (choice == 2) addCustomer();
            else if (choice == 3) {
                header("ADMIN / MODIFY CUSTOMER"); showCustomers();
                const int id = inputInt("\nCustomer ID: ", 1);
                const string name = input("New full name: ");
                if (execute("UPDATE users SET full_name = '" + escapeSql(name) + "' WHERE id = " + std::to_string(id) + " AND role = 'customer'")) {
                    cout << (mysql_affected_rows(database) ? GREEN + "Customer updated.\n" : RED + "Customer not found.\n") << RESET;
                }
                pauseScreen();
            }
            else if (choice == 4) {
                header("ADMIN / DELETE CUSTOMER"); showCustomers();
                const int id = inputInt("\nCustomer ID: ", 1);
                if (askYesNo("Delete this customer and all related bookings/orders?")) {
                    if (execute("DELETE FROM users WHERE id = " + std::to_string(id) + " AND role = 'customer'")) {
                        cout << (mysql_affected_rows(database) ? GREEN + "Customer deleted.\n" : RED + "Customer not found.\n") << RESET;
                    }
                }
                pauseScreen();
            }
            else { cout << RED << "Invalid choice.\n" << RESET; pauseScreen(); }
        }
    }

    void showFoodOrders() {
        MYSQL_RES* result = query(
            "SELECT o.id, u.username, f.name, o.quantity, o.unit_price, DATE_FORMAT(o.ordered_at, '%d %b %Y %h:%i %p'), o.status "
            "FROM food_orders o JOIN users u ON o.customer_id = u.id JOIN foods f ON o.food_id = f.id ORDER BY o.ordered_at DESC");
        if (!result) return;
        cout << BOLD << std::left << std::setw(6) << "ID" << std::setw(18) << "Customer" << std::setw(28) << "Item"
            << std::setw(8) << "Qty" << std::setw(12) << "Unit price" << std::setw(22) << "Ordered at" << "Status" << RESET << "\n";
        printTableLine(104);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(6) << row[0] << std::setw(18) << row[1] << std::setw(28) << row[2]
                << std::setw(8) << row[3] << "$" << std::setw(11) << row[4] << std::setw(22) << row[5] << row[6] << "\n";
        }
        if (mysql_num_rows(result) == 0) cout << YELLOW << "No food/drink orders yet.\n" << RESET;
        mysql_free_result(result);
    }

    void adminDashboard(const User& admin) {
        while (true) {
            header("ADMIN DASHBOARD / Welcome, " + admin.fullName);
            cout << "1. Manage movies\n2. Manage tickets and seats\n3. Manage food and drinks\n4. Manage customers\n5. View food/drink orders\n0. Log out\n";
            const int choice = inputInt("\nChoose an option: ", 0);
            if (choice == 0) return;
            if (choice == 1) movieManagement();
            else if (choice == 2) ticketManagement();
            else if (choice == 3) foodManagement();
            else if (choice == 4) customerManagement();
            else if (choice == 5) { header("ADMIN / FOOD & DRINK ORDERS"); showFoodOrders(); pauseScreen(); }
            else { cout << RED << "Invalid choice.\n" << RESET; pauseScreen(); }
        }
    }

    bool movieDetails(int movieId, double& price, int& seats) {
        MYSQL_RES* result = query("SELECT m.ticket_price, m.available_seats - (SELECT COUNT(*) FROM bookings b WHERE b.movie_id = m.id AND b.status = 'booked') "
            "FROM movies m WHERE m.id = " + std::to_string(movieId) + " AND m.show_time >= NOW()");
        if (!result) return false;
        MYSQL_ROW row = mysql_fetch_row(result);
        if (!row) {
            mysql_free_result(result);
            return false;
        }
        price = std::stod(row[0]);
        seats = std::stoi(row[1]);
        mysql_free_result(result);
        return true;
    }

    void showTakenSeats(int movieId) {
        MYSQL_RES* result = query("SELECT seat_number FROM bookings WHERE movie_id = " + std::to_string(movieId) + " AND status = 'booked' ORDER BY seat_number");
        if (!result) return;
        cout << YELLOW << "Taken seats: " << RESET;
        if (mysql_num_rows(result) == 0) cout << GREEN << "None" << RESET;
        MYSQL_ROW row;
        bool first = true;
        while ((row = mysql_fetch_row(result))) {
            cout << (first ? "" : ", ") << RED << row[0] << RESET;
            first = false;
        }
        cout << "\n";
        mysql_free_result(result);
    }

    void bookTicket(const User& customer) {
        header("CUSTOMER / BOOK A TICKET");
        showMovies(false);
        const int movieId = inputInt("\nMovie ID: ", 1);
        double ticketPrice = 0;
        int availableSeats = 0;
        if (!movieDetails(movieId, ticketPrice, availableSeats) || availableSeats <= 0) {
            cout << RED << "That movie is unavailable or its showtime has passed.\n" << RESET;
            pauseScreen();
            return;
        }
        showTakenSeats(movieId);
        const string seat = input("Choose a seat number (e.g. A1): ");
        if (execute("INSERT INTO bookings (customer_id, movie_id, seat_number, ticket_price) VALUES (" + std::to_string(customer.id) + ", " +
            std::to_string(movieId) + ", '" + escapeSql(seat) + "', " + std::to_string(ticketPrice) + ")", true)) {
            cout << GREEN << "Ticket booked successfully. Your seat is " << seat << " and your ticket costs $" << std::fixed << std::setprecision(2) << ticketPrice << ".\n" << RESET;
        }
        else {
            cout << RED << "That seat is already booked for this movie. Please choose another seat.\n" << RESET;
        }
        pauseScreen();
    }

    void showCustomerBookings(const User& customer) {
        MYSQL_RES* result = query(
            "SELECT b.id, m.title, m.genre, b.seat_number, DATE_FORMAT(m.show_time, '%d %b %Y %h:%i %p'), b.ticket_price, b.status "
            "FROM bookings b JOIN movies m ON b.movie_id = m.id WHERE b.customer_id = " + std::to_string(customer.id) + " ORDER BY m.show_time DESC");
        if (!result) return;
        cout << BOLD << std::left << std::setw(6) << "ID" << std::setw(27) << "Movie" << std::setw(16) << "Genre"
            << std::setw(8) << "Seat" << std::setw(22) << "Show time" << std::setw(10) << "Price" << "Status" << RESET << "\n";
        printTableLine(100);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(6) << row[0] << std::setw(27) << row[1] << std::setw(16) << row[2]
                << std::setw(8) << row[3] << std::setw(22) << row[4] << "$" << std::setw(9) << row[5]
                << (std::string(row[6]) == "booked" ? GREEN : RED) << row[6] << RESET << "\n";
        }
        if (mysql_num_rows(result) == 0) cout << YELLOW << "You have no ticket bookings yet.\n" << RESET;
        mysql_free_result(result);
    }

    void orderFood(const User& customer) {
        header("CUSTOMER / ORDER FOOD & DRINKS");
        showFoods(true);
        const int foodId = inputInt("\nItem ID: ", 1);
        MYSQL_RES* item = query("SELECT price, stock FROM foods WHERE id = " + std::to_string(foodId) + " AND active = 1");
        if (!item) return;
        MYSQL_ROW row = mysql_fetch_row(item);
        if (!row) {
            cout << RED << "This item is unavailable.\n" << RESET;
            mysql_free_result(item);
            pauseScreen();
            return;
        }
        const double price = std::stod(row[0]);
        const int stock = std::stoi(row[1]);
        mysql_free_result(item);
        const int quantity = inputInt("Quantity: ", 1);
        if (quantity > stock) {
            cout << RED << "Only " << stock << " items are in stock.\n" << RESET;
            pauseScreen();
            return;
        }
        const string bookingId = input("Booking ID to attach (optional): ", false);
        string bookingValue = "NULL";
        if (!bookingId.empty()) {
            const bool validId = std::all_of(bookingId.begin(), bookingId.end(), [](unsigned char character) {
                return std::isdigit(character) != 0;
                });
            if (!validId) {
                cout << RED << "Booking ID must be a whole number.\n" << RESET;
                pauseScreen();
                return;
            }
            MYSQL_RES* booking = query("SELECT id FROM bookings WHERE id = " + bookingId + " AND customer_id = " + std::to_string(customer.id));
            const bool ownsBooking = booking && mysql_num_rows(booking) > 0;
            if (booking) mysql_free_result(booking);
            if (!ownsBooking) {
                cout << RED << "That ticket does not belong to your account.\n" << RESET;
                pauseScreen();
                return;
            }
            bookingValue = bookingId;
        }
        if (execute("START TRANSACTION") &&
            execute("INSERT INTO food_orders (customer_id, booking_id, food_id, quantity, unit_price) VALUES (" + std::to_string(customer.id) + ", " +
                bookingValue + ", " + std::to_string(foodId) + ", " + std::to_string(quantity) + ", " + std::to_string(price) + ")") &&
            execute("UPDATE foods SET stock = stock - " + std::to_string(quantity) + " WHERE id = " + std::to_string(foodId) + " AND stock >= " + std::to_string(quantity))) {
            execute("COMMIT");
            cout << GREEN << "Order placed. Total: $" << std::fixed << std::setprecision(2) << price * quantity << ".\n" << RESET;
        }
        else {
            execute("ROLLBACK", true);
            cout << RED << "Could not place the order.\n" << RESET;
        }
        pauseScreen();
    }

    void showCustomerOrders(const User& customer) {
        MYSQL_RES* result = query(
            "SELECT o.id, f.name, o.quantity, o.unit_price, DATE_FORMAT(o.ordered_at, '%d %b %Y %h:%i %p'), o.status "
            "FROM food_orders o JOIN foods f ON o.food_id = f.id WHERE o.customer_id = " + std::to_string(customer.id) + " ORDER BY o.ordered_at DESC");
        if (!result) return;
        cout << BOLD << std::left << std::setw(6) << "ID" << std::setw(30) << "Item" << std::setw(8) << "Qty"
            << std::setw(12) << "Unit price" << std::setw(22) << "Ordered at" << "Status" << RESET << "\n";
        printTableLine(86);
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result))) {
            cout << std::left << std::setw(6) << row[0] << std::setw(30) << row[1] << std::setw(8) << row[2]
                << "$" << std::setw(11) << row[3] << std::setw(22) << row[4] << row[5] << "\n";
        }
        if (mysql_num_rows(result) == 0) cout << YELLOW << "You have no food or drink orders yet.\n" << RESET;
        mysql_free_result(result);
    }

    void customerDashboard(const User& customer) {
        while (true) {
            header("CUSTOMER DASHBOARD / Welcome, " + customer.fullName);
            cout << "1. Browse movies\n2. Book a ticket and choose a seat\n3. View my tickets\n4. Order food and drinks\n5. View my food/drink orders\n0. Log out\n";
            const int choice = inputInt("\nChoose an option: ", 0);
            if (choice == 0) return;
            if (choice == 1) { header("NOW SHOWING"); showMovies(false); pauseScreen(); }
            else if (choice == 2) bookTicket(customer);
            else if (choice == 3) { header("MY TICKETS"); showCustomerBookings(customer); pauseScreen(); }
            else if (choice == 4) orderFood(customer);
            else if (choice == 5) { header("MY FOOD & DRINK ORDERS"); showCustomerOrders(customer); pauseScreen(); }
            else { cout << RED << "Invalid choice.\n" << RESET; pauseScreen(); }
        }
    }

    bool registerCustomer() {
        header("CUSTOMER REGISTRATION");
        const string fullName = input("Full name: ");
        const string username = input("Choose a username: ");
        const string password = input("Choose a password: ");
        if (execute("INSERT INTO users (username, password, full_name, role) VALUES ('" + escapeSql(username) + "', '" + escapeSql(password) + "', '" +
            escapeSql(fullName) + "', 'customer')", true)) {
            cout << GREEN << "Account created. You can now log in.\n" << RESET;
            pauseScreen();
            return true;
        }
        cout << RED << "That username is already in use or the account could not be created.\n" << RESET;
        pauseScreen();
        return false;
    }

    bool login(const string& role, User& user) {
        header(role == "admin" ? "ADMIN LOGIN" : "CUSTOMER LOGIN");
        const string username = input("Username: ");
        const string password = input("Password: ");
        MYSQL_RES* result = query("SELECT id, username, full_name, role FROM users WHERE username = '" + escapeSql(username) + "' AND password = '" +
            escapeSql(password) + "' AND role = '" + role + "'");
        if (!result) return false;
        MYSQL_ROW row = mysql_fetch_row(result);
        if (!row) {
            cout << RED << "Incorrect username or password.\n" << RESET;
            mysql_free_result(result);
            pauseScreen();
            return false;
        }
        user.id = std::stoi(row[0]);
        user.username = row[1];
        user.fullName = row[2];
        user.role = row[3];
        mysql_free_result(result);
        return true;
    }

    void mainMenu() {
        while (true) {
            header("MAIN MENU");
            cout << "1. Admin login\n2. Customer login\n3. Create customer account\n0. Exit\n";
            const int choice = inputInt("\nChoose an option: ", 0);
            User user;
            if (choice == 0) return;
            if (choice == 1 && login("admin", user)) adminDashboard(user);
            else if (choice == 2 && login("customer", user)) customerDashboard(user);
            else if (choice == 3) registerCustomer();
            else if (choice < 0 || choice > 3) { cout << RED << "Invalid choice.\n" << RESET; pauseScreen(); }
        }
    }
} // namespace

int main() {
    enableAnsiColors();
    header("STARTING APPLICATION");
    cout << YELLOW << "Connecting to XAMPP MySQL...\n" << RESET;
    if (!connectDatabase()) {
        cout << RED << "Application cannot start without MySQL. See README.md for XAMPP setup.\n" << RESET;
        pauseScreen();
        return 1;
    }
    cout << GREEN << "Connected. Database is ready.\n" << RESET;
    pauseScreen();
    mainMenu();
    closeDatabase();
    clearScreen();
    cout << CYAN << BOLD << "Thank you for using Cinema Ticket Booking System. Goodbye!\n" << RESET;
    return 0;
}