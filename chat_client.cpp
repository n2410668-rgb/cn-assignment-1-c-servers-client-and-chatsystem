// chat_client.cpp - chat client. Two threads:
//   main thread     : reads the keyboard and sends each line
//   receiver thread : receives text from the server and prints it   (R10)
// Uses net.hpp only (no #ifdef).
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include "net.hpp"

static std::mutex g_out_mutex;

static void receiver(socket_t s) {
    char buf[2048];
    for (;;) {
        long long n = net::recv_some(s, buf, sizeof buf);
        if (n <= 0) break;
        std::lock_guard<std::mutex> lock(g_out_mutex);
        std::cout.write(buf, static_cast<std::streamsize>(n));
        std::cout.flush();
    }
    {
        std::lock_guard<std::mutex> lock(g_out_mutex);
        std::cout << "[Disconnected from server]" << std::endl;
    }
    std::_Exit(0);   // main thread may be blocked in getline(); end the program
}

int main(int argc, char** argv) {
    const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
    const char* port = (argc > 2) ? argv[2] : "6000";
    try {
        net::Runtime runtime;
        net::Socket s = net::tcp_connect(host, port);
        std::cout << "Connected to " << host << ":" << port
                  << ". Type messages. /quit to leave." << std::endl;

        std::thread rx(receiver, s.get());

        std::string line;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            line += "\n";
            if (!net::send_all(s.get(), line.data(), line.size())) break;
        }
        // Keyboard closed (Ctrl+D / Ctrl+Z): tell the server, wait for it to close.
        net::shutdown_send(s.get());
        rx.join();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
