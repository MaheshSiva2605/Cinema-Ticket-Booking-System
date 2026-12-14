<div align="center">

# 🎬 Cinema Ticket Booking System (CTBS)

**Pick a movie. Pick a seat. Skip the queue.**

A colourful, terminal-based cinema ticket booking system built with **C++17** and **MySQL**.

![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![MySQL](https://img.shields.io/badge/MySQL-8.0-4479A1?logo=mysql&logoColor=white)
![Visual Studio](https://img.shields.io/badge/Visual%20Studio-IDE-5C2D91?logo=visualstudio&logoColor=white)
![Status](https://img.shields.io/badge/status-completed-brightgreen)

*UTeM Workshop 1 · BAXU 2913 · Faculty of Artificial Intelligence and Cyber Security*

</div>

---

## 🍿 The Story

Small cinemas often run on logbooks and spreadsheets. Two staff members sell the same seat, queues grow,
and nobody knows which movie actually earns the most. **This project fixes that** by keeping everything
(users, movies, halls, seats, showtimes, bookings) in a normalized MySQL database with transactional
double-booking protection and real-time reporting.

> *One seat. One showtime. One happy customer.* 🎟️

---

## 🎞️ A Peek at the Screen

```text
===============================================================
            CINEMA TICKET BOOKING SYSTEM  (CTBS)
===============================================================
  MAIN MENU
---------------------------------------------------------------
[1] Login
[2] Register as a new customer
[0] Exit

Enter choice:
```

**Interactive Seat Map (`[ ]` Available · `[X]` Booked):**

```text
Iron Monsoon  |  Hall 1  |  15/12/2026 19:30

      +------------- SCREEN -------------+
       1   2   3   4   5   6   7   8
  A  [ ] [ ] [X] [X] [ ] [ ] [ ] [ ]
  B  [ ] [ ] [ ] [ ] [ ] [ ] [ ] [ ]
  C  [ ] [ ] [X] [ ] [ ] [ ] [ ] [ ]
  D  [ ] [ ] [ ] [ ] [ ] [ ] [ ] [ ]
  E  [ ] [ ] [ ] [ ] [ ] [ ] [ ] [ ]

  [ ] Available   [X] Booked      Available: 37 / 40
```

---

## 🎭 Roles & Capabilities

| Role | What they can do |
|---|---|
| 🛠️ **Administrator** | Manage customers, movies (add/edit/search/archive/restore), 8 halls & showtimes (with clash prevention), bookings & seat swaps, and generate reports |
| 🧑 **Customer** | Register & log in, browse and search upcoming showtimes, view live seat maps, book seats (with automatic 10% group discount for 4+ tickets), view ticket history, and cancel upcoming bookings |

---

## ✅ Completed Modules

| Module | Features |
|---|---|
| 👤 **1.0 User & Login** | Role-based login (case-sensitive username, masked password input, per-user salted SHA-256 hashing), customer registration, view/search/update/delete customer accounts |
| 🎬 **2.0 Movie Management** | Add, view, edit, search, archive (soft-delete to preserve history), and restore movies |
| 🏛️ **3.0 Showtime & Hall** | 8 fixed halls (4 Big Screen + 4 Small Screen, 40 seats each), schedule/edit/search/cancel showtimes with automatic hall-overlap prevention and cascading booking release |
| 💺 **4.0 Seat & Booking** | Visual 5×8 seat map, multi-seat booking with `START TRANSACTION` + `FOR UPDATE` double-booking prevention, automatic 10% group discount (4+ tickets), seat change (admin), and booking cancellation before showtime |
| 📊 **5.0 Reporting** | Date-range **Booking History Report**, **Sales & Revenue Report** (per movie), and **Seat Occupancy Report** (per hall) |

---

## 🛡️ Security & Data Integrity Highlights

- **No Double Booking**: Bookings lock the showtime row (`SELECT ... FOR UPDATE`) inside a MySQL transaction and re-verify seat availability before committing.
- **Salted SHA-256 Passwords**: Passwords are never stored in plain text — each user gets a random 16-character hex salt combined with `SHA2(salt + password, 256)`.
- **Masked Password Input**: Password entry is masked with `*` in the Windows console.
- **No Hardcoded Credentials**: Local database settings are stored in `db_config.txt` (ignored by Git) and configured automatically on first launch.
- **SQL Escaping & Input Validation**: All inputs are validated (length, format, ranges, dates/times) and escaped via `mysql_real_escape_string`.

---

## 🗄️ Database Schema

Normalized across 7 InnoDB tables (`cinema_ticket_booking`):

`user` · `movie` · `hall` · `seat` · `showtime` · `booking` · `booking_seat`

Tables, 8 halls, 320 seats, the default administrator account, and sample movies/showtimes are initialized automatically on first run.

---

## 🧰 Built With

- **C++17** — application logic and ANSI terminal UI
- **MySQL 8.0** — relational database with InnoDB transactions
- **MariaDB Connector/C (64-bit)** — MySQL C API client library
- **Visual Studio** — build and debugging (x64)
- **MySQL Workbench** — schema inspection and queries
- **Git & GitHub** — version control

---

## 🚀 Getting Started

1. **Install** MySQL Server and **MariaDB Connector/C (64-bit)**.
2. **Open** `Cinema Ticket Booking System.slnx` in Visual Studio (*Debug | x64*).
   - Ensure `Additional Include Directories` points to MariaDB Connector/C's `include` folder.
   - Ensure `Additional Library Directories` points to its `lib` folder and links `libmariadb.lib`.
   - Language standard: **ISO C++17**.
3. **Ensure** `libmariadb.dll` is next to the compiled `.exe` in `x64\Debug`.
4. **Run** the application. On first launch, it will prompt for your MySQL password, optionally save it locally to `db_config.txt`, and automatically create the `cinema_ticket_booking` database, tables, and sample data.

**Default administrator login** *(development/demo)*: `admin` / `admin123`

---

## 👨‍💻 Author

**Mahesh a/l Paramasiva Thaver**
Universiti Teknikal Malaysia Melaka (UTeM)

---

<div align="center">

*Grab your popcorn. The show is about to begin.* 🍿

</div>
