#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <netinet/in.h>
#include <unistd.h>

int outSeqNum = 1; // server's outgoing sequence number
std::string senderCompID = "SERVER";
std::string targetCompID = "CLIENT";

std::string buildFIXMessage(const std::string& msgType, const std::string& body) {
    std::string header = "8=FIX.4.2|34=" + std::to_string(outSeqNum++) +
                         "|49=" + senderCompID + "|56=" + targetCompID + "|";
    return header + "35=" + msgType + "|" + body + "|10=000|";
}

void runServer(int port) {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    bind(server_fd, (struct sockaddr*)&address, sizeof(address));
    listen(server_fd, 1);

    std::cout << "FIX Server listening on port " << port << "\n";
    int client_fd = accept(server_fd, nullptr, nullptr);

    char buffer[1024];
    read(client_fd, buffer, sizeof(buffer));
    std::cout << "Received: " << buffer << "\n";

    // Respond to Logon
    std::string logonAck = buildFIXMessage("A", "98=0|108=30|");
    send(client_fd, logonAck.c_str(), logonAck.size(), 0);

    int counter = 0;
    while (true) {
        std::string heartbeat = buildFIXMessage("0", "");
        send(client_fd, heartbeat.c_str(), heartbeat.size(), 0);
        std::cout << "Sent Heartbeat\n";
        std::this_thread::sleep_for(std::chrono::seconds(5));

        counter++;
        if (counter == 3) {
            std::string testReq = buildFIXMessage("1", "112=TESTREQ1|");
            send(client_fd, testReq.c_str(), testReq.size(), 0);
            std::cout << "Sent Test Request\n";
        }
        if (counter == 6) {
            std::string logout = buildFIXMessage("5", "58=Session closing|");
            send(client_fd, logout.c_str(), logout.size(), 0);
            std::cout << "Sent Logout\n";
            break;
        }
    }

    close(client_fd);
    close(server_fd);
}

int main() {
    runServer(5000);
    return 0;
}
