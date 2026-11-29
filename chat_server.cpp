// chat_server.cpp - multi-user chat server
// One thread + select(). Up to 60 clients. Uses net.hpp only (no #ifdef).
#include <algorithm>
#include <cctype>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include "net.hpp"

constexpr size_t MAX_CLIENTS = 60;   // R1
constexpr size_t MAX_LINE    = 1024; // maximum line length
constexpr size_t MAX_NAME    = 16;

struct Client {
    net::Socket sock;     // closed automatically when the Client is erased
    std::string name;
    std::string inbuf;    // bytes received but not yet a complete line (R9)
};

static std::map<socket_t, Client> g_clients;  // ordered by socket number
static std::vector<socket_t> g_dead;          // clients to remove after this round

static bool is_dead(socket_t fd) {
    return std::find(g_dead.begin(), g_dead.end(), fd) != g_dead.end();
}
static void mark_dead(socket_t fd) {
    if (!is_dead(fd)) g_dead.push_back(fd);
}

static bool send_line(socket_t fd, const std::string& text) {
    std::string line = text + "\n";
    if (!net::send_all(fd, line.data(), line.size())) { mark_dead(fd); return false; }
    return true;
}

static void broadcast(const std::string& text, socket_t except = INVALID_SOCK) {
    for (auto& kv : g_clients) {
        if (kv.first == except || is_dead(kv.first)) continue;
        send_line(kv.first, text);
    }
}

static bool valid_name(const std::string& n) {
    if (n.empty() || n.size() > MAX_NAME) return false;
    for (char ch : n) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (!(std::isalnum(c) || c == '_')) return false;
    }
    return true;
}

static bool name_in_use(const std::string& n, socket_t except = INVALID_SOCK) {
    for (auto& kv : g_clients)
        if (kv.first != except && kv.second.name == n) return true;
    return false;
}

static std::string default_name() {
    static int counter = 1;
    for (;;) {
        std::string n = "user" + std::to_string(counter++);
        if (!name_in_use(n)) return n;
    }
}

static std::string trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t");
    if (b == std::string::npos) return "";
    size_t e = s.find_last_not_of(" \t");
    return s.substr(b, e - b + 1);
}

// Handle one complete line from client fd (chat text or command).
static void handle_line(socket_t fd, const std::string& line) {
    Client& c = g_clients.at(fd);
    if (line.empty()) return;

    if (line[0] == '/') {
        size_t sp = line.find(' ');
        std::string cmd = line.substr(0, sp);
        std::string arg = (sp == std::string::npos) ? "" : trim(line.substr(sp + 1));

        if (cmd == "/nick") {                                   // R5
            if (!valid_name(arg)) {
                send_line(fd, "Error: name must be 1-16 letters, digits or _");
            } else if (name_in_use(arg, fd)) {
                send_line(fd, "Error: that name is in use");
            } else {
                std::string old = c.name;
                c.name = arg;
                broadcast(old + " is now " + c.name);           // all, incl. sender
            }
        } else if (cmd == "/who") {                             // R6
            std::string list = "Users:";
            for (auto& kv : g_clients) list += " " + kv.second.name;
            send_line(fd, list);
        } else if (cmd == "/quit") {                            // R7
            send_line(fd, "Goodbye");
            mark_dead(fd);
        } else {
            send_line(fd, "Error: unknown command " + cmd);
        }
    } else {                                                    // R4
        broadcast(c.name + ": " + line, fd);
    }
}

// Read data from a client, then handle every complete line in its buffer.
static void on_readable(socket_t fd) {
    Client& c = g_clients.at(fd);
    char buf[2048];
    long long n = net::recv_some(fd, buf, sizeof buf);
    if (n <= 0) { mark_dead(fd); return; }
    c.inbuf.append(buf, static_cast<size_t>(n));

    size_t pos;
    while (!is_dead(fd) && (pos = c.inbuf.find('\n')) != std::string::npos) {
        std::string line = c.inbuf.substr(0, pos);
        c.inbuf.erase(0, pos + 1);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() > MAX_LINE) { send_line(fd, "Error: line too long"); continue; }
        handle_line(fd, line);
    }
    // No newline yet, but the buffer is already too big: protect the server.
    if (!is_dead(fd) && c.inbuf.size() > MAX_LINE) {
        send_line(fd, "Error: line too long");
        mark_dead(fd);
    }
}

static void remove_dead_clients() {                             // R8
    while (!g_dead.empty()) {
        socket_t fd = g_dead.back();
        g_dead.pop_back();
        auto it = g_clients.find(fd);
        if (it == g_clients.end()) continue;
        std::string name = it->second.name;
        g_clients.erase(it);                // Socket destructor closes it
        std::cout << name << " left (" << g_clients.size() << " clients)" << std::endl;
        broadcast(name + " left");          // may mark more clients as dead
    }
}

static void accept_client(net::Socket& listener) {
    sockaddr_storage peer{};
    sock_len peer_len = sizeof peer;
    net::Socket s(accept(listener.get(), reinterpret_cast<sockaddr*>(&peer), &peer_len));
    if (!s.valid()) return;

    if (g_clients.size() >= MAX_CLIENTS) {
        const std::string msg = "Error: server is full\n";
        net::send_all(s.get(), msg.data(), msg.size());
        return;                             // s is closed by its destructor
    }
    socket_t fd = s.get();
    Client c;
    c.name = default_name();                                    // R3
    c.sock = std::move(s);
    std::string who = net::peer_name(reinterpret_cast<sockaddr*>(&peer), peer_len);
    std::string name = c.name;
    g_clients.emplace(fd, std::move(c));
    std::cout << name << " joined from " << who
              << " (" << g_clients.size() << " clients)" << std::endl;

    send_line(fd, "Welcome! You are " + name +
                  ". Commands: /nick NAME, /who, /quit");
    broadcast(name + " joined", fd);                            // R8
}

int main(int argc, char** argv) {
    const char* port = (argc > 1) ? argv[1] : "6000";
    try {
        net::Runtime runtime;
        net::Socket listener = net::tcp_listen(port);
        std::cout << "Chat server on port " << port
                  << " (max " << MAX_CLIENTS << " clients)" << std::endl;

        for (;;) {
            fd_set readable;
            FD_ZERO(&readable);
            FD_SET(listener.get(), &readable);
            socket_t maxfd = listener.get();
            for (auto& kv : g_clients) {
                FD_SET(kv.first, &readable);
                if (kv.first > maxfd) maxfd = kv.first;
            }

            int r = select(static_cast<int>(maxfd) + 1, &readable, nullptr, nullptr, nullptr);
            if (r < 0) net::fail("select");

            if (FD_ISSET(listener.get(), &readable)) accept_client(listener);

            std::vector<socket_t> ready;
            for (auto& kv : g_clients)
                if (FD_ISSET(kv.first, &readable)) ready.push_back(kv.first);
            for (socket_t fd : ready)
                if (!is_dead(fd) && g_clients.count(fd)) on_readable(fd);

            remove_dead_clients();
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
