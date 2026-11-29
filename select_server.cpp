// select_server.cpp - Tutorial 8: one thread, many clients, using select()
#include <iostream>
#include <vector>
#include <algorithm>
#include "net.hpp"

int main(int argc, char** argv) {
    const char* port = (argc > 1) ? argv[1] : "5000";
    try {
        net::Runtime runtime;
        net::Socket listener = net::tcp_listen(port);
        std::cout << "Select server on port " << port << std::endl;

        std::vector<net::Socket> clients;

        for (;;) {
            fd_set readset;
            FD_ZERO(&readset);
            FD_SET(listener.get(), &readset);
            socket_t maxfd = listener.get();
            for (auto& c : clients) {
                FD_SET(c.get(), &readset);
                if (c.get() > maxfd) maxfd = c.get();
            }

            int ready = select(static_cast<int>(maxfd) + 1, &readset,
                               nullptr, nullptr, nullptr);
            if (ready < 0) continue;

            if (FD_ISSET(listener.get(), &readset)) {
                sockaddr_storage peer{};
                sock_len peer_len = sizeof peer;
                net::Socket c(accept(listener.get(),
                              reinterpret_cast<sockaddr*>(&peer), &peer_len));
                if (c.valid()) {
                    std::cout << "Client "
                              << net::peer_name(reinterpret_cast<sockaddr*>(&peer), peer_len)
                              << " connected. Total: " << clients.size() + 1 << std::endl;
                    clients.push_back(std::move(c));
                }
            }

            for (size_t i = 0; i < clients.size();) {
                socket_t s = clients[i].get();
                bool remove = false;
                if (FD_ISSET(s, &readset)) {
                    char buf[1024];
                    long long n = net::recv_some(s, buf, sizeof buf);
                    if (n <= 0 || !net::send_all(s, buf, static_cast<size_t>(n)))
                        remove = true;
                }
                if (remove) {
                    clients.erase(clients.begin() + static_cast<long>(i));
                    std::cout << "Client left. Total: " << clients.size() << std::endl;
                } else {
                    ++i;
                }
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
