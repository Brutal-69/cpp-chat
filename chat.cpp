#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <algorithm>
#include <atomic>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

class Winsock {
public:
    Winsock() { WSADATA data{}; if (WSAStartup(MAKEWORD(2,2), &data) != 0) throw std::runtime_error("WSAStartup failed"); }
    ~Winsock() { WSACleanup(); }
};

bool send_all(SOCKET socket, const std::string& text) {
    std::size_t sent = 0;
    while (sent < text.size()) {
        int result = send(socket, text.data()+sent, static_cast<int>(text.size()-sent), 0);
        if (result == SOCKET_ERROR || result == 0) return false;
        sent += static_cast<std::size_t>(result);
    }
    return true;
}

struct Peer { SOCKET socket; std::string name; std::mutex write_mutex; std::atomic<bool> alive{true}; };
std::vector<std::shared_ptr<Peer>> peers;
std::mutex peers_mutex;
std::atomic<unsigned> next_id{1};

void broadcast(const std::string& message, const Peer* except = nullptr) {
    std::vector<std::shared_ptr<Peer>> snapshot;
    { std::lock_guard<std::mutex> lock(peers_mutex); snapshot = peers; }
    for (auto& peer : snapshot) if (peer.get() != except && peer->alive) {
        std::lock_guard<std::mutex> lock(peer->write_mutex);
        if (!send_all(peer->socket, message)) peer->alive = false;
    }
}

void handle_client(SOCKET socket) {
    auto peer = std::make_shared<Peer>(); peer->socket = socket;
    peer->name = "Guest" + std::to_string(next_id++);
    { std::lock_guard<std::mutex> lock(peers_mutex); peers.push_back(peer); }
    send_all(socket, "Welcome to C++ Chat. Enter /name NAME to rename; /quit to leave.\r\n");
    broadcast("[server] " + peer->name + " joined\r\n", peer.get());
    char buffer[1024]; std::string pending;
    while (peer->alive) {
        int count = recv(socket, buffer, sizeof(buffer), 0);
        if (count <= 0) break;
        pending.append(buffer, static_cast<std::size_t>(count));
        if (pending.size() > 8192) { send_all(socket, "Message too long; disconnecting.\r\n"); break; }
        std::size_t newline;
        while ((newline = pending.find('\n')) != std::string::npos) {
            std::string line = pending.substr(0, newline); pending.erase(0, newline+1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line == "/quit") { peer->alive = false; break; }
            if (line.rfind("/name ", 0) == 0 && line.size() > 6) {
                std::string old = peer->name; peer->name = line.substr(6, 24);
                send_all(socket, "[server] name changed to " + peer->name + "\r\n");
                broadcast("[server] " + old + " is now " + peer->name + "\r\n", peer.get());
            } else if (!line.empty()) broadcast("[" + peer->name + "] " + line + "\r\n");
        }
    }
    peer->alive = false; shutdown(socket, SD_BOTH); closesocket(socket);
    { std::lock_guard<std::mutex> lock(peers_mutex); peers.erase(std::remove(peers.begin(), peers.end(), peer), peers.end()); }
    broadcast("[server] " + peer->name + " left\r\n");
}

int run_server(unsigned short port) {
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) { std::cerr << "socket failed\n"; return 1; }
    sockaddr_in addr{}; addr.sin_family = AF_INET; addr.sin_addr.s_addr = htonl(INADDR_ANY); addr.sin_port = htons(port);
    if (bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR || listen(listener, SOMAXCONN) == SOCKET_ERROR) { std::cerr << "bind/listen failed: " << WSAGetLastError() << '\n'; closesocket(listener); return 1; }
    std::cout << "[server] listening on port " << port << '\n';
    while (true) { SOCKET client = accept(listener, nullptr, nullptr); if (client == INVALID_SOCKET) { std::cerr << "accept failed\n"; continue; } std::thread(handle_client, client).detach(); }
}

int run_client(const char* host, unsigned short port) {
    SOCKET socket_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_fd == INVALID_SOCKET) { std::cerr << "socket failed\n"; return 1; }
    sockaddr_in addr{}; addr.sin_family = AF_INET; addr.sin_port = htons(port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1 || connect(socket_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) { std::cerr << "Could not connect to " << host << ':' << port << '\n'; closesocket(socket_fd); return 1; }
    std::atomic<bool> done{false};
    std::thread reader([&] { char buffer[1024]; while (!done) { int n = recv(socket_fd, buffer, sizeof(buffer), 0); if (n <= 0) break; std::cout.write(buffer, n); std::cout.flush(); } done = true; });
    std::string line;
    while (!done && std::getline(std::cin, line)) { if (!send_all(socket_fd, line + "\r\n") || line == "/quit") break; }
    done = true; shutdown(socket_fd, SD_BOTH); closesocket(socket_fd); if (reader.joinable()) reader.join(); return 0;
}

int main(int argc, char** argv) {
    try {
        Winsock winsock;
        if (argc >= 3 && std::string(argv[1]) == "server") return run_server(static_cast<unsigned short>(std::stoi(argv[2])));
        if (argc >= 4 && std::string(argv[1]) == "client") return run_client(argv[2], static_cast<unsigned short>(std::stoi(argv[3])));
        std::cerr << "Usage: chat.exe server PORT | chat.exe client HOST PORT\n"; return 2;
    } catch (const std::exception& e) { std::cerr << "Error: " << e.what() << '\n'; return 1; }
}
