// Apollo Bridge — TCP Server Implementation
#include "tcp_server.h"
#include <iostream>
#include <cstring>

namespace ApolloBridge {

TCPServer::TCPServer()
{
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
}

TCPServer::~TCPServer()
{
    stop();
    WSACleanup();
}

bool TCPServer::start(int port)
{
    if (m_running.load())
        return true;

    m_port = port;
    m_listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_listenSocket == INVALID_SOCKET)
        return false;

    int opt = 1;
    setsockopt(m_listenSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<u_short>(port));

    if (bind(m_listenSocket, (sockaddr*)&addr, sizeof(addr)) != 0)
    {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
        return false;
    }

    if (listen(m_listenSocket, 1) != 0)
    {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
        return false;
    }

    m_running.store(true);
    m_thread = std::thread(&TCPServer::runLoop, this);
    return true;
}

void TCPServer::stop()
{
    m_running.store(false);
    if (m_listenSocket != INVALID_SOCKET)
    {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
    }
    if (m_thread.joinable())
        m_thread.join();
}

void TCPServer::runLoop()
{
    // Set timeout on accept so we can check m_running periodically
    fd_set readSet;
    timeval tv{1, 0}; // 1 second timeout

    while (m_running.load())
    {
        FD_ZERO(&readSet);
        FD_SET(m_listenSocket, &readSet);

        int result = select(0, &readSet, nullptr, nullptr, &tv);
        if (result > 0 && FD_ISSET(m_listenSocket, &readSet))
        {
            sockaddr_in clientAddr{};
            int addrLen = sizeof(clientAddr);
            SOCKET client = accept(m_listenSocket, (sockaddr*)&clientAddr, &addrLen);
            if (client != INVALID_SOCKET)
            {
                char clientIP[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &clientAddr.sin_addr, clientIP, INET_ADDRSTRLEN);
                std::cout << "[ApolloBridge] Connection from " << clientIP << std::endl;
                handleClient(client);
                closesocket(client);
            }
        }
    }
}

void TCPServer::handleClient(SOCKET clientSocket)
{
    char buffer[4096];
    int total = 0;

    // Receive until newline or buffer full
    while (m_running.load())
    {
        char c;
        int result = recv(clientSocket, &c, 1, 0);
        if (result <= 0)
            break;

        if (c == '\n')
            break;

        if (total < static_cast<int>(sizeof(buffer)) - 1)
            buffer[total++] = c;
    }

    buffer[total] = '\0';

    if (total > 0 && m_callback)
    {
        std::string cmd(buffer);
        m_callback(cmd);
    }
}

} // namespace ApolloBridge