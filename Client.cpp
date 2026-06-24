#include <iostream>
#include <string>
#include <thread>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int outSeqNum = 1; // client’s outgoing sequence number
std::string senderCompID = "CLIENT";
std::string targetCompID = "SERVER";

std::string buildFIXMessage(const std::string& msgType, const std::string& body) {
    std::string header = "8=FIX.4.2|34=" + std::to_string(outSeqNum++) +
                         "|49=" + senderCompID + "|56=" + targetCompID + "|";
    return header + "35=" + msgType + "|" + body + "|10=000|";
}

void runClient(const std::string& host, int port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in serv_addr{};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    inet_pton(AF_INET, host.c_str(), &serv_addr.sin_addr);

    connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr));

    // Send Logon
    std::string logon = buildFIXMessage("A", "98=0|108=30|");
    send(sock, logon.c_str(), logon.size(), 0);
    std::cout << "Sent Logon\n";

    char buffer[1024];
    while (true) {
        int valread = read(sock, buffer, sizeof(buffer));
        if (valread <= 0) break;
        buffer[valread] = '\0';
        std::string msg(buffer);
        std::cout << "Received: " << msg << "\n";

        if (msg.find("35=1") != std::string::npos) {
            // Test Request → respond with Heartbeat containing TestReqID
            std::string hb = buildFIXMessage("0", "112=TESTREQ1|");
            send(sock, hb.c_str(), hb.size(), 0);
            std::cout << "Responded with Heartbeat to Test Request\n";
        }
        if (msg.find("35=5") != std::string::npos) {
            std::cout << "Logout received. Closing session.\n";
            break;
        }
    }

    close(sock);
}

int main() {
    runClient("127.0.0.1", 5000);
    return 0;
}
