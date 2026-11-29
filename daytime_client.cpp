// Daytime Client using the portable socket layer (net.hpp).
#include "net.hpp"

#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
  const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
  unsigned short port = (argc > 2) ? static_cast<unsigned short>(std::atoi(argv[2])) : 1313;

  net::Init net_init;
  if (!net_init.ok()) {
    std::fprintf(stderr, "Network initialization failed\n");
    return 1;
  }

  net::sock_t sock = net::tcp_connect(host, port);
  if (sock == net::bad_socket) {
    std::fprintf(stderr, "Failed to connect to %s:%u (error %d)\n", host, port, net::last_error());
    return 1;
  }

  char buf[256];
  for (;;) {
    int n = net::recv_some(sock, buf, sizeof buf);
    if (n > 0) {
      std::fwrite(buf, 1, static_cast<std::size_t>(n), stdout);
    } else if (n == 0) {
      break;
    } else {
      std::fprintf(stderr, "recv failed (error %d)\n", net::last_error());
      net::close(sock);
      return 1;
    }
  }

  net::close(sock);
  return 0;
}
