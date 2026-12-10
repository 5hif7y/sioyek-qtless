#include "RunGuard.h"

#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <vector>
#include <algorithm>

IpcSocket::IpcSocket(int f) : fd(f) {}

IpcSocket::~IpcSocket() {
    close();
}

void IpcSocket::write(const std::string& data) {
    write(data.c_str(), data.size());
}

void IpcSocket::write(const char* data, size_t len) {
    if (fd < 0 || !data || len == 0) return;
    size_t total_sent = 0;
    while (total_sent < len) {
        ssize_t sent = ::send(fd, data + total_sent, len - total_sent, 0);
        if (sent <= 0) {
            if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
                continue;
            }
            break;
        }
        total_sent += sent;
    }
}

std::string IpcSocket::read_all() {
    if (fd < 0) return "";
    std::string res;
    char buffer[4096];
    while (true) {
        ssize_t bytes_read = ::recv(fd, buffer, sizeof(buffer), 0);
        if (bytes_read > 0) {
            res.append(buffer, bytes_read);
        } else if (bytes_read == 0) {
            break;
        } else {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            break;
        }
    }
    return res;
}

void IpcSocket::close() {
    if (fd >= 0) {
        ::close(fd);
        fd = -1;
    }
}

void RunGuard::determine_socket_path() {
    std::string safe_key = key;
    if (safe_key.empty()) safe_key = "default";
    for (char& c : safe_key) {
        if (!isalnum((unsigned char)c) && c != '_' && c != '-') {
            c = '_';
        }
    }

    const char* runtime_dir = getenv("XDG_RUNTIME_DIR");
    if (runtime_dir && runtime_dir[0] != '\0') {
        socket_path = std::string(runtime_dir) + "/sioyek_" + safe_key + ".sock";
    } else {
        socket_path = "/tmp/sioyek_" + std::to_string(getuid()) + "_" + safe_key + ".sock";
    }
}

RunGuard::RunGuard(const std::string& k) : key(k) {
    determine_socket_path();

    int test_fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (test_fd >= 0) {
        struct sockaddr_un addr;
        memset(&addr, 0, sizeof(addr));
        addr.sun_family = AF_UNIX;
        strncpy(addr.sun_path, socket_path.c_str(), sizeof(addr.sun_path) - 1);

        if (::connect(test_fd, (struct sockaddr*)&addr, sizeof(addr)) == 0) {
            // Existing instance connected successfully
            ::close(test_fd);
            is_primary = false;
            return;
        }
        ::close(test_fd);
    }

    // Stale socket or not running - unlink first
    ::unlink(socket_path.c_str());

    server_fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd >= 0) {
        int flags = fcntl(server_fd, F_GETFL, 0);
        if (flags != -1) {
            fcntl(server_fd, F_SETFL, flags | O_NONBLOCK);
        }

        struct sockaddr_un addr;
        memset(&addr, 0, sizeof(addr));
        addr.sun_family = AF_UNIX;
        strncpy(addr.sun_path, socket_path.c_str(), sizeof(addr.sun_path) - 1);

        if (::bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) == 0) {
            if (::listen(server_fd, 16) == 0) {
                is_primary = true;
                return;
            }
        }
        ::close(server_fd);
        server_fd = -1;
    }

    is_primary = false;
}

RunGuard::~RunGuard() {
    for (auto& sock : client_sockets) {
        if (sock && sock->isOpen()) {
            if (on_delete) on_delete(sock.get());
            sock->close();
        }
    }
    client_sockets.clear();

    if (server_fd >= 0) {
        ::close(server_fd);
        server_fd = -1;
    }

    if (is_primary && !socket_path.empty()) {
        ::unlink(socket_path.c_str());
    }
}

std::string RunGuard::sendMessage(const std::string& message, bool wait) {
    int client_fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (client_fd < 0) return "";

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path.c_str(), sizeof(addr.sun_path) - 1);

    if (::connect(client_fd, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        ::close(client_fd);
        return "";
    }

    IpcSocket sock(client_fd);
    sock.write(message);

    std::string response;
    if (wait) {
        struct pollfd pfd;
        pfd.fd = client_fd;
        pfd.events = POLLIN;
        int ret = ::poll(&pfd, 1, 5000); // 5 sec timeout
        if (ret > 0 && (pfd.revents & POLLIN)) {
            char buffer[4096];
            ssize_t n = ::recv(client_fd, buffer, sizeof(buffer) - 1, 0);
            if (n > 0) {
                buffer[n] = '\0';
                response = std::string(buffer, n);
            }
        }
    }

    sock.close();
    return response;
}

void RunGuard::poll_events() {
    if (!is_primary || server_fd < 0) return;

    while (true) {
        int client_fd = ::accept(server_fd, nullptr, nullptr);
        if (client_fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                break;
            }
            break;
        }

        // Set client socket to non-blocking
        int flags = fcntl(client_fd, F_GETFL, 0);
        if (flags != -1) {
            fcntl(client_fd, F_SETFL, flags | O_NONBLOCK);
        }

        auto client_sock = std::make_shared<IpcSocket>(client_fd);
        client_sockets.push_back(client_sock);

        // Read available message
        std::string message;
        char buf[4096];
        while (true) {
            ssize_t n = ::recv(client_fd, buf, sizeof(buf), 0);
            if (n > 0) {
                message.append(buf, n);
            } else {
                break;
            }
        }

        if (messageReceived) {
            messageReceived(message, client_sock.get());
        }
    }

    // Clean up closed sockets
    client_sockets.erase(
        std::remove_if(client_sockets.begin(), client_sockets.end(),
            [this](const std::shared_ptr<IpcSocket>& s) {
                if (!s || !s->isOpen()) {
                    if (s && on_delete) on_delete(s.get());
                    return true;
                }
                return false;
            }),
        client_sockets.end()
    );
}
