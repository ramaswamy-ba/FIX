#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

class FixBase {
protected:
    int outSeqNum = 1;
    std::string senderCompID;
    std::string targetCompID;

    std::string SOH = "\x01"; // Ctrl-A delimiter

    std::string buildFIXMessage(const std::string& msgType, const std::string& body) {
    std::string header = "8=FIX.4.2" + SOH +
                         "34=" + std::to_string(outSeqNum++) + SOH +
                         "49=" + senderCompID + SOH +
                         "56=" + targetCompID + SOH;
        return header + "35=" + msgType + SOH + body + SOH + "10=000" + SOH;
    }

    std::string prettyPrint(const std::string& raw) {
        std::string s = raw;
        for (char& c : s) {
            if (c == '\x01') c = '|'; // replace SOH with pipe for display
        }
        return s;
    }
};

class FixServer : public FixBase {
public:
    FixServer() {
        senderCompID = "SERVER";
        targetCompID = "CLIENT";
    }

    void run(int port) {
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
        std::cout << "Received: " << prettyPrint(buffer) << "\n";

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
};

class FixClient : public FixBase {
public:
    FixClient() {
        senderCompID = "CLIENT";
        targetCompID = "SERVER";
    }

    void run(const std::string& host, int port) {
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
            std::cout << "Received: " << prettyPrint(msg) << "\n";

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
};

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " -s [port] | -c [host] [port]\n";
        return 1;
    }

    std::string mode = argv[1];
    if (mode == "-s") {
        int port = (argc >= 3) ? std::stoi(argv[2]) : 5000;
        FixServer server;
        server.run(port);
    } else if (mode == "-c") {
        if (argc < 4) {
            std::cerr << "Usage: " << argv[0] << " -c host port\n";
            return 1;
        }
        std::string host = argv[2];
        int port = std::stoi(argv[3]);
        FixClient client;
        client.run(host, port);
    } else {
        std::cerr << "Unknown option: " << mode << "\n";
        return 1;
    }

    return 0;
}
