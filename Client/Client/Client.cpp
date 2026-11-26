#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <Windows.h>
#include <thread>
#include <mutex>

#pragma comment(lib, "ws2_32.lib")

std::mutex coutMutex;

void ReceiveLoop(SOCKET connectSocket) {
    char recvBuffer[512];
    int bytesReceived;

    while (true) {
        bytesReceived = recv(connectSocket, recvBuffer, sizeof(recvBuffer) - 1, 0);
        if (bytesReceived > 0) {
            recvBuffer[bytesReceived] = '\0';
            std::lock_guard<std::mutex> lock(coutMutex);
            std::cout << "\n" << recvBuffer << std::endl;
            std::cout << "Введите сообщение (или 'exit' для выхода): ";
        }
        else if (bytesReceived == 0) {
            std::lock_guard<std::mutex> lock(coutMutex);
            std::cout << "\nСоединение закрыто сервером." << std::endl;
            break;
        }
        else {
            std::lock_guard<std::mutex> lock(coutMutex);
            std::cerr << "\nrecv failed: " << WSAGetLastError() << std::endl;
            break;
        }
    }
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

    SOCKET connectSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connectSocket == INVALID_SOCKET) {
        std::cerr << "socket failed: " << WSAGetLastError() << std::endl;
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(27015);
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

    result = connect(connectSocket, (sockaddr*)&serverAddr, sizeof(serverAddr));
    if (result == SOCKET_ERROR) {
        std::cerr << "connect failed: " << WSAGetLastError() << std::endl;
        closesocket(connectSocket);
        WSACleanup();
        return 1;
    }

    std::cout << "Подключено к серверу!" << std::endl;

    std::string username;
    std::cout << "Введите ваш логин: ";
    std::getline(std::cin, username);

    std::string password;
    std::string serverResponse;
    bool authenticated = false;

    while (!authenticated) {
        std::cout << "Введите ваш пароль: ";
        std::getline(std::cin, password);

        std::string userInfo = username + ":" + password;
        int sendResult = send(connectSocket, userInfo.c_str(), (int)userInfo.size(), 0);

        if (sendResult == SOCKET_ERROR) {
            std::cerr << "send failed: " << WSAGetLastError() << std::endl;
            break;
        }

        char recvBuffer[512];
        int bytesReceived = recv(connectSocket, recvBuffer, sizeof(recvBuffer) - 1, 0);

        if (bytesReceived > 0) {
            recvBuffer[bytesReceived] = '\0';
            serverResponse = recvBuffer;
            std::cout << "Ответ от сервера: " << serverResponse << std::endl;

            if (serverResponse == "WRONG_PASSWORD") {
                std::cout << "ОШИБКА: Неверный пароль! Попробуйте снова.\n";
            }
            else {
                authenticated = true;
            }
        }
        else {
            std::cerr << "Сервер не ответил. Выход." << std::endl;
            break;
        }
    }

    if (!authenticated) {
        closesocket(connectSocket);
        WSACleanup();
        return 1;
    }

    std::thread receiveThread(ReceiveLoop, connectSocket);
    receiveThread.detach();

    std::cout << "Введите сообщение (или 'exit' для выхода): ";
    std::string message;

    while (true) {
        std::getline(std::cin, message);

        if (message == "exit") {
            break;
        }

        int sendResult = send(connectSocket, message.c_str(), (int)message.size(), 0);
        if (sendResult == SOCKET_ERROR) {
            std::cerr << "send failed: " << WSAGetLastError() << std::endl;
            break;
        }
    }

    closesocket(connectSocket);
    WSACleanup();

    return 0;
}