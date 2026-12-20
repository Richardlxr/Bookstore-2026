#include "bookstore/account_manager.h"
#include "bookstore/book_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/session_context.h"
#include "http_server.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <thread>

namespace {

std::atomic<bool> g_stop_requested{false};

void handle_termination_signal(int /*signal_number*/) noexcept {
    g_stop_requested.store(true, std::memory_order_relaxed);
}

struct ServerConfig {
    std::string host{"127.0.0.1"};
    int port{18080};
    std::filesystem::path data_dir{"data"};
    bool show_help{false};
};

void print_usage(std::ostream& out, const char* program_name) {
    out << "Usage: " << program_name << " [options]\n"
        << "Options:\n"
        << "  --host <address>    Bind address (default: 127.0.0.1)\n"
        << "  --port <port>       Listening port, 0 for OS-assigned ephemeral port (default: "
           "18080)\n"
        << "  --data-dir <path>   Directory for persistent bookstore database files (default: "
           "data)\n"
        << "  -h, --help          Show this help message\n";
}

bool parse_args(int argc, char* argv[], ServerConfig& config, std::string& error_message) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "-h" || arg == "--help") {
            config.show_help = true;
            return true;
        }
        if (arg == "--host") {
            if (i + 1 >= argc) {
                error_message = "Missing value for --host";
                return false;
            }
            config.host = argv[++i];
            continue;
        }
        if (arg == "--port") {
            if (i + 1 >= argc) {
                error_message = "Missing value for --port";
                return false;
            }
            try {
                const std::string port_str(argv[++i]);
                std::size_t pos = 0;
                const int parsed = std::stoi(port_str, &pos);
                if (pos != port_str.size() || parsed < 0 || parsed > 65535) {
                    error_message = "Invalid port number: " + port_str;
                    return false;
                }
                config.port = parsed;
            } catch (const std::exception&) {
                error_message = "Invalid port number";
                return false;
            }
            continue;
        }
        if (arg == "--data-dir") {
            if (i + 1 >= argc) {
                error_message = "Missing value for --data-dir";
                return false;
            }
            config.data_dir = std::filesystem::path(argv[++i]);
            continue;
        }

        error_message = "Unknown option: " + std::string(arg);
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char* argv[]) {
    ServerConfig config;
    std::string parse_error;
    if (!parse_args(argc, argv, config, parse_error)) {
        std::cerr << "Error: " << parse_error << '\n';
        print_usage(std::cerr, argc > 0 ? argv[0] : "bookstore_server");
        return 1;
    }

    if (config.show_help) {
        print_usage(std::cout, argc > 0 ? argv[0] : "bookstore_server");
        return 0;
    }

    const std::string account_path = (config.data_dir / "account").string();
    const std::string book_path = (config.data_dir / "book").string();
    const std::string log_path = (config.data_dir / "log").string();

    // Assemble core domain objects in deterministic stack order (mirrors backend/cli/main.cpp).
    bookstore::SessionContext session_context;
    bookstore::LogManager log_manager(log_path, session_context);
    bookstore::AccountManager account_manager(account_path, session_context, log_manager);
    bookstore::BookManager book_manager(book_path, session_context, log_manager);

    bookstore::server::BookstoreHttpServer server(
        session_context, account_manager, book_manager, log_manager);

    const int bound_port = server.bind(config.host, config.port);
    if (bound_port <= 0) {
        std::cerr << "Error: Failed to bind bookstore_server on " << config.host << ':'
                  << config.port << '\n';
        return 1;
    }

    g_stop_requested.store(false, std::memory_order_relaxed);
    std::signal(SIGINT, handle_termination_signal);
    std::signal(SIGTERM, handle_termination_signal);

    // Watch for OS termination signals outside the signal handler for async-signal safety.
    std::atomic<bool> listen_finished{false};
    std::thread signal_watcher([&]() {
        while (!listen_finished.load(std::memory_order_relaxed)) {
            if (g_stop_requested.load(std::memory_order_relaxed)) {
                server.stop();
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    });

    // Machine-readable readiness line parsed by the Electron Main process.
    std::cout << "BOOKSTORE_SERVER_READY port=" << bound_port << " host=" << config.host
              << std::endl;

    server.listen_after_bind();

    listen_finished.store(true, std::memory_order_relaxed);
    if (signal_watcher.joinable()) {
        signal_watcher.join();
    }

    return 0;
}
