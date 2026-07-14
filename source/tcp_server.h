// Apollo Bridge — TCP Server
#pragma once

#include <thread>
#include <atomic>
#include <functional>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

namespace ApolloBridge {

class TCPServer
{
public:
    using CommandCallback = std::function<void(const std::string& command)>;

    TCPServer();
    ~TCPServer();

    bool start(int port);
    void stop();
    bool isRunning() const { return m_running.load(); }
    void setCallback(CommandCallback cb) { m_callback = cb; }

private:
    void runLoop();
    void handleClient(SOCKET clientSocket);

    std::thread m_thread;
    std::atomic<bool> m_running{false};
    SOCKET m_listenSocket{INVALID_SOCKET};
    CommandCallback m_callback;
    int m_port{0};
};

} // namespace ApolloBridge