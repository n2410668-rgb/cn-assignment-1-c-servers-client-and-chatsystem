// Daytime Server using the portable socket layer (net.hpp).
#include "net.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

// Write the local date and time in text.
static void make_time_text(char* text, std::size_t size) {
  std::time_t now = std::time(nullptr);
  std::tm* local = std::localtime(&now);
  if (local == nullptr) {
    text[0] = '\0';
    return;
  }
  std::strftime(text, size, "%a %b %d %H:%M:%S %Y\r\n", local);
}

int main(int argc, char** argv) {
  unsigned short port = (argc > 1) ? static_cast<unsigned short>(std::atoi(argv[1])) : 1313;

  net::Init net_init;
  if (!net_init.ok()) {
    std::fprintf(stderr, "Network initialization failed\n");
    return 1;
  }

  net::sock_t listener = net::tcp_listen(port);
  if (listener == net::bad_socket) {
    std::fprintf(stderr, "Failed to listen on port %u (error %d)\n", port, net::last_error());
    return 1;
  }

  std::printf("Daytime server on port %u. Press Ctrl+C to stop.\n", port);

  for (;;) {
    char ip[64];
    unsigned short peer_port = 0;
    net::sock_t client = net::tcp_accept(listener, ip, sizeof ip, &peer_port);
    if (client == net::bad_socket) {
      std::fprintf(stderr, "accept failed (error %d)\n", net::last_error());
      continue;
    }
    std::printf("Client %s:%u\n", ip, static_cast<unsigned>(peer_port));

    char text[64];
    make_time_text(text, sizeof text);
    net::send_all(client, text, std::strlen(text));

    net::close(client);
  }
}
