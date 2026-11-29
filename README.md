# Computer Networks – Assignment 1 (Institute of Space Technology)

Due: 23 November, groups of <5

## Group members

| # | Name | Roll No | Assigned part |
|---|------|---------|----------------|
| 1 | Noor Fatima | 250901020 | Tutorial 1–3: Daytime server/client, portable socket layer (`net.hpp`) |
| 2 | Umama Khan | 250901013 | Tutorial 4–6: Echo server/client, web server, message framing |
| 3 | Naba Rana | 250901017 | Tutorial 7–8: Thread-per-client server, `select()` server, multi-client web server |
| 4 | Izza Ul Islam | 250901068 | Multi-user chat system (`chat_server.cpp`, `chat_client.cpp`), GitHub repo and final submission |
| 5 | Kasaf Azmat | 250901009 | Bonus: script that crashes the provided server code |

> If any name/roll number or assigned part above is wrong, edit this table directly on GitHub (pencil icon) or fix it locally and push again.

## Repository structure

```
netlab/
├── net.hpp                      portable socket layer (Windows + Linux)
├── daytime_server.cpp / daytime_client.cpp      (Member 1)
├── echo_server.cpp / echo_client.cpp            (Member 2)
├── web_server.cpp + www/                        (Member 2, threaded version by Member 3)
├── frame_server.cpp / frame_client.cpp          (Member 2)
├── thread_server.cpp / select_server.cpp        (Member 3)
├── chat_server.cpp / chat_client.cpp            (Member 4 - multi-user chat system)
├── crash_webserver.ps1                          (Member 5 - bonus crash script)
├── CMakeLists.txt
├── README.md
├── report/              each member's report (screenshots + explanation)
└── screenshots/         each member's output screenshots, in per-member folders
```

## Build

Linux:
```bash
g++ -std=c++17 -Wall -Wextra -pthread -o chat_server chat_server.cpp
g++ -std=c++17 -Wall -Wextra -pthread -o chat_client chat_client.cpp
```
Windows (MinGW): add `-lws2_32`. Windows (MSVC): `cl /std:c++17 /EHsc chat_server.cpp`.
Or with CMake: `cmake -S . -B build && cmake --build build`.

Each other program (`daytime_server.cpp`, `echo_server.cpp`, `web_server.cpp`, `frame_server.cpp`,
`thread_server.cpp`, `select_server.cpp`) builds the same way, one file at a time.

## Run the chat system

```bash
./chat_server 6000                 # terminal 1
./chat_client 127.0.0.1 6000       # terminal 2, 3, ...
```

### Chat commands

| Command | Meaning |
|---------|---------|
| `text` | sent to all other users as `name: text` |
| `/nick NAME` | change name (1–16 letters, digits, `_`; must be unique) |
| `/who` | list connected users |
| `/quit` | disconnect |

## How the chat system meets the requirements

| Req | Implementation |
|-----|----------------|
| R1 | `MAX_CLIENTS = 60`; the 61st client gets `Error: server is full` |
| R2 | one thread, one `select()` loop in `main()` |
| R3 | `default_name()` gives user1, user2, ... |
| R4 | `broadcast(name + ": " + line, sender)` |
| R5 | `/nick` with `valid_name()` and `name_in_use()` |
| R6 | `/who` loops over `g_clients` |
| R7 | `/quit` -> `Goodbye`, client removed |
| R8 | `joined` in `accept_client()`, `left` in `remove_dead_clients()` |
| R9 | per-client `inbuf`; only complete lines (`\n` or `\r\n`) are handled |
| R10 | client has a receiver thread, so incoming text shows while typing |
| R11 | only `net.hpp` is used; no `#ifdef` in the chat files |

## Bonus: crashing the web server

`crash_webserver.ps1` floods the threaded `web_server.exe` with raw TCP connections
(no HTTP request sent), forcing it to spawn an unbounded number of `std::thread` objects
until the process either crashes with an unhandled error or the machine runs out of
resources. See `report/` for the screenshots and explanation.

## Known limits

Blocking `send_all()` (a client that never reads can block the server), IPv4 only,
no encryption/login, incoming text and half-typed input mix in the chat client console.
