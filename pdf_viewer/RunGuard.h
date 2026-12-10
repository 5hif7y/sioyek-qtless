#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>

class IpcSocket {
public:
    int fd = -1;
    explicit IpcSocket(int f = -1);
    ~IpcSocket();

    bool isOpen() const { return fd >= 0; }
    void write(const std::string& data);
    void write(const char* data, size_t len);
    std::string read_all();
    void close();
};

class RunGuard {
public:
    std::function<void(IpcSocket*)> on_delete;
    std::function<void(const std::string& message, IpcSocket* socket)> messageReceived;

    explicit RunGuard(const std::string& key);
    ~RunGuard();

    bool isPrimary() const { return is_primary; }
    bool isSecondary() const { return !is_primary; }
    std::string sendMessage(const std::string& message, bool wait = false);

    void poll_events();
    int get_server_fd() const { return server_fd; }

private:
    std::string key;
    std::string socket_path;
    bool is_primary = false;
    int server_fd = -1;
    std::vector<std::shared_ptr<IpcSocket>> client_sockets;

    void determine_socket_path();
    void handle_new_connection();
};

