#include "nexus/ai/local_http.hpp"
#include <sstream>

#if defined(_WIN32)
namespace nexus {
LocalHttpResponse localHttpPostJson(const std::string&, int, const std::string&, const std::string&, int) {
    return {false, 0, "", "Local POSIX HTTP client is not built on Windows yet (enable WinSock2 in 0.5)."};
}
} // namespace nexus
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <cstring>

namespace nexus {

LocalHttpResponse localHttpPostJson(const std::string& host, int port,
                                    const std::string& path, const std::string& jsonBody,
                                    int timeoutSeconds) {
    LocalHttpResponse resp{};

    const int sock = ::socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        resp.error = "Failed to create TCP socket.";
        return resp;
    }

    struct timeval tv{};
    tv.tv_sec = timeoutSeconds > 0 ? timeoutSeconds : 2;
    tv.tv_usec = 0;
    ::setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    ::setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    struct sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) <= 0) {
        struct hostent* he = ::gethostbyname(host.c_str());
        if (!he || !he->h_addr_list || !he->h_addr_list[0]) {
            ::close(sock);
            resp.error = "Could not resolve host: " + host;
            return resp;
        }
        std::memcpy(&addr.sin_addr, he->h_addr_list[0], static_cast<std::size_t>(he->h_length));
    }

    if (::connect(sock, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(sock);
        resp.error = "Local server unreachable at " + host + ":" + std::to_string(port) + " (falling back to LocalRuleEngine).";
        return resp;
    }

    std::ostringstream req;
    req << "POST " << path << " HTTP/1.1\r\n"
        << "Host: " << host << ":" << port << "\r\n"
        << "Content-Type: application/json\r\n"
        << "Content-Length: " << jsonBody.size() << "\r\n"
        << "Connection: close\r\n\r\n"
        << jsonBody;

    const std::string reqStr = req.str();
    std::size_t sent = 0;
    while (sent < reqStr.size()) {
        const ssize_t n = ::send(sock, reqStr.data() + sent, reqStr.size() - sent, 0);
        if (n <= 0) {
            ::close(sock);
            resp.error = "Failed to send HTTP request.";
            return resp;
        }
        sent += static_cast<std::size_t>(n);
    }

    std::string raw;
    char buf[4096];
    while (true) {
        const ssize_t n = ::recv(sock, buf, sizeof(buf), 0);
        if (n <= 0) break;
        raw.append(buf, static_cast<std::size_t>(n));
    }
    ::close(sock);

    const auto hdrEnd = raw.find("\r\n\r\n");
    if (hdrEnd == std::string::npos) {
        resp.error = "Malformed HTTP response.";
        return resp;
    }
    const auto lineEnd = raw.find("\r\n");
    std::istringstream statusLine(raw.substr(0, lineEnd));
    std::string httpVer;
    statusLine >> httpVer >> resp.statusCode;
    resp.body = raw.substr(hdrEnd + 4);
    resp.ok = (resp.statusCode >= 200 && resp.statusCode < 300);
    if (!resp.ok) {
        resp.error = "HTTP status " + std::to_string(resp.statusCode);
    }
    return resp;
}

} // namespace nexus
#endif
