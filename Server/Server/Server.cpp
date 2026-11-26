#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <thread>
#include <mutex>
#include <Windows.h>
#include <list>
#include <algorithm>
#include "DateBase.h"
#include <sqlite3.h>
#include "fmt/core.h"
#include "fmt/format.h"

#pragma comment(lib, "ws2_32.lib")

std::mutex coutMutex;
std::list<SOCKET> clients;

void HandleClient(SOCKET clientSocket) {
    char recvBuffer[512];
    int bytesReceived;

    // Получаем данные авторизации
    bytesReceived = recv(clientSocket, recvBuffer, sizeof(recvBuffer) - 1, 0);
    std::string username = "Неизвестный";
    std::string password;

    if (bytesReceived > 0) {
        recvBuffer[bytesReceived] = '\0';
        std::string userInfo = recvBuffer;

        size_t pos = userInfo.find(':');
        if (pos != std::string::npos) {
            username = userInfo.substr(0, pos);
            password = userInfo.substr(pos + 1);
        }
        else {
            username = userInfo;
        }

        std::string response;
        checkAuth(username, password, response);

        // Отправляем реальный размер строки
        send(clientSocket, response.c_str(), (int)response.size(), 0);

        std::lock_guard<std::mutex> lock(coutMutex);
        std::cout << "Пользователь \"" << username << "\" подключился. Ответ: " << response << std::endl;
    }

    // Цикл общения
    do {
        bytesReceived = recv(clientSocket, recvBuffer, sizeof(recvBuffer) - 1, 0);
        if (bytesReceived > 0) {
            recvBuffer[bytesReceived] = '\0';

            {
                std::lock_guard<std::mutex> lock(coutMutex);
                std::cout << "[" << username << "]: " << recvBuffer << std::endl;
            }

            // Отправляем сообщение обратно клиенту (эхо)
            std::string response = "[" + username + "]: " + recvBuffer;
            send(clientSocket, response.c_str(), (int)response.size(), 0);
        }
        else if (bytesReceived == 0) {
            {
                std::lock_guard<std::mutex> lock(coutMutex);
                std::cout << "Пользователь \"" << username << "\" отключился." << std::endl;
            }
            clients.remove(clientSocket);
        }
        else {
            {
                std::lock_guard<std::mutex> lock(coutMutex);
                std::cerr << "recv failed: " << WSAGetLastError() << std::endl;
            }
            clients.remove(clientSocket);
        }
    } while (bytesReceived > 0);

    closesocket(clientSocket);
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        std::cerr << "WSAStartup failed: " << result << std::endl;
        return 1;
    }

    if (OpenDB() != SQLITE_OK) {
        std::cerr << "Не удалось открыть базу данных!" << std::endl;
        return 1;
    }
    createTable();

    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == INVALID_SOCKET) {
        std::cerr << "socket failed: " << WSAGetLastError() << std::endl;
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(27015);

    result = bind(listenSocket, (sockaddr*)&serverAddr, sizeof(serverAddr));
    if (result == SOCKET_ERROR) {
        std::cerr << "bind failed: " << WSAGetLastError() << std::endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    result = listen(listenSocket, SOMAXCONN);
    if (result == SOCKET_ERROR) {
        std::cerr << "listen failed: " << WSAGetLastError() << std::endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    std::cout << "Сервер запущен, ожидание подключений на порту 27015..." << std::endl;

    while (true) {
        SOCKET clientSocket = accept(listenSocket, NULL, NULL);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "accept failed: " << WSAGetLastError() << std::endl;
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(coutMutex);
            clients.push_back(clientSocket);
        }
        std::thread clientThread(HandleClient, clientSocket);
        clientThread.detach();
    }

    closesocket(listenSocket);
    WSACleanup();
    CloseDB();

    return 0;
}