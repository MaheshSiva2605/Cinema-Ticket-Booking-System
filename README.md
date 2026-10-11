<div align="center">

# 🎬 Cinema Ticket Booking System

**Pick a movie. Pick a seat. Skip the queue.**

A colourful, terminal-based cinema booking system built with **C++** and **MySQL**.

![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![MySQL](https://img.shields.io/badge/MySQL-8.0-4479A1?logo=mysql&logoColor=white)
![Visual Studio](https://img.shields.io/badge/Visual%20Studio-IDE-5C2D91?logo=visualstudio&logoColor=white)
![Status](https://img.shields.io/badge/status-in%20development-orange)

*UTeM Workshop 1 · BAXU 2913 · Faculty of Artificial Intelligence and Cyber Security*

</div>

---

## 🍿 The Story

Small cinemas often run on logbooks and spreadsheets. Two staff members sell the same seat, queues grow,
and nobody knows which movie actually earns the most. **This project fixes that** by keeping everything
(movies, seats, bookings, payments) in one database and checking every booking before it is confirmed.

> *One seat. One showtime. One happy customer.* 🎟️

---

## 🎞️ A Peek at the Screen

```
===============================================================
                 CINEMA TICKET BOOKING SYSTEM
===============================================================
  MAIN MENU
---------------------------------------------------------------
1. Admin login
2. Customer login
3. Create customer account
0. Exit

Choose an option:
```

---

## 🎭 Who Uses It

| Role | What they do |
|---|---|
| 🛠️ **Administrator** | Manages movies, showtimes, halls, users and reports |
| 💁 **Counter staff** *(planned)* | Checks seats, creates bookings, records payments, prints tickets |
| 🧑 **Customer** | Browses movies, picks a seat, books a ticket |

---

## ✅ What Works Today vs. What's Coming

| Module | Status |
|---|---|
| 👤 User & Login | 🟢 Login, registration, customer management done · 🟡 search and profile editing planned |
| 🎬 Movie Management | 🟢 Add, view, edit, delete · 🟡 search planned |
| 🏛️ Showtime & Hall | ⚪ Planned |
| 💺 Seat & Booking | 🟢 Booking with **double-booking prevention** · 🟡 seat map and cancellation planned |
| 💳 Payment & Ticket | ⚪ Planned (discounts, receipts) |
| 📊 Reporting | ⚪ Planned (sales, popularity, occupancy) |
| 🥤 Food & Drinks *(bonus)* | 🟢 Menu management and ordering |

🟢 done · 🟡 partly done · ⚪ not started

---

## 🛡️ The Clever Bit: No Double Booking

The database holds a unique rule on *(movie, seat)*. If two people try to grab seat **A1** for the same
movie, the second booking is rejected, and the customer is asked to choose another seat.

---

## 🧰 Built With

- **C++17**: the whole application
- **MySQL 8**: data storage
- **MariaDB Connector/C**: talks to MySQL from C++
- **Visual Studio**: development
- **MySQL Workbench**: viewing the database
- **Git & GitHub**: version control

---

## 🚀 Getting Started

1. **Install** MySQL Server and the **MariaDB Connector/C (64-bit)**.
2. **Open** the solution in Visual Studio. In *Project > Properties* (Debug, x64):
   - add the connector's `include` folder to *C/C++ > Additional Include Directories*
   - add its `lib` folder to *Linker > Additional Library Directories*
   - add `libmariadb.lib` to *Linker > Input > Additional Dependencies*
   - set the language standard to **ISO C++17**
3. **Copy** `libmariadb.dll` into `x64\Debug`, next to the `.exe`.
4. **Set** your MySQL root password in `main.cpp` (`DB_PASSWORD`).
5. **Run** it. The `cinema_booking` database and its tables are created automatically.

> 💡 If the connection fails with a `caching_sha2_password` error, switch the root user to
> `mysql_native_password` in MySQL Workbench.

**Default admin login** *(development only)*: `admin` / `admin123`

---

## 🗺️ Roadmap

- [x] Login and customer accounts
- [x] Movie management
- [x] Seat booking with double-booking prevention
- [ ] Halls and showtimes
- [ ] Seat map in the terminal
- [ ] Payments, discounts and printable receipts
- [ ] Reports (booking history, sales, movie popularity, seat occupancy)
- [ ] Password hashing and stronger input validation

---

## 📅 Project Timeline

28 September 2026 → 8 January 2027 (15 weeks), covering planning, analysis and design,
three progress checkpoints, and the final presentation.

---

## 👨‍💻 Author

**Mahesh a/l Paramasiva Thaver**
Universiti Teknikal Malaysia Melaka (UTeM)

---

<div align="center">

*Grab your popcorn. The show is about to begin.* 🍿

</div>
