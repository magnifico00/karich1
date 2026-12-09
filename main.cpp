#include "src/server.hpp"
#include <charconv>
#include <string>

int main(int argc, char** argv) {
    bool lan = false;
    int port = 8080;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--lan") lan = true;
        else if (arg == "--port" && i + 1 < argc) {
            std::string value = argv[++i];
            auto r = std::from_chars(value.data(), value.data()+value.size(), port);
            if (r.ec != std::errc{} || r.ptr != value.data()+value.size() || port < 1 || port > 65535) {
                std::cerr << "Invalid port\n"; return 2;
            }
        } else { std::cerr << "Usage: rest_server [--lan] [--port N]\n"; return 2; }
    }
    if (!load_sqlite_dll() || !init_database()) return 1;
    if (!db_run("DELETE FROM sessions;")) { sqlite3_close(db); return 1; }
    httplib::Server svr;
    if (!configure_server(svr)) { sqlite3_close(db); return 1; }
    if (!svr.bind_to_port(lan ? "0.0.0.0" : "127.0.0.1", port)) {
        std::cerr << "Cannot bind port " << port << '\n'; sqlite3_close(db); return 1;
    }
    std::cout << "Server running on http://localhost:" << port << std::endl;
    if (lan) std::cout << "LAN mode: use your computer's local IP address.\n";
    bool listening = svr.listen_after_bind();
    sqlite3_close(db);
    return listening ? 0 : 1;
}
