#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <sstream>
#include <cstring>
#include <algorithm>
#include <map>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/select.h>
#include <errno.h>

#define RESET   "\033[0m"
#define BOLD    "\033[1m"
#define DIM     "\033[2m"
#define RED     "\033[31m"
#define GREEN   "\033[32m"
#define YELLOW  "\033[33m"
#define CYAN    "\033[36m"
#define MAGENTA "\033[35m"
#define WHITE   "\033[97m"
#define GREY    "\033[90m"

std::mutex print_mutex;
std::atomic<int> scanned(0);
std::atomic<int> open_count(0);

struct PortResult {
    int port;
    std::string banner;
    std::string service;
};

std::vector<PortResult> results;
std::mutex results_mutex;

std::string guess_service(int port) {
    static const std::map<int,std::string> svc = {
        {21,"FTP"},{22,"SSH"},{23,"Telnet"},{25,"SMTP"},{53,"DNS"},
        {80,"HTTP"},{110,"POP3"},{143,"IMAP"},{443,"HTTPS"},{445,"SMB"},
        {3306,"MySQL"},{3389,"RDP"},{5432,"PostgreSQL"},{6379,"Redis"},
        {8080,"HTTP-Alt"},{8443,"HTTPS-Alt"},{27017,"MongoDB"},
        {9200,"Elasticsearch"},{11211,"Memcached"},{2181,"Zookeeper"},
        {5900,"VNC"},{1433,"MSSQL"},{1521,"Oracle"},{6443,"K8s-API"},
    };
    auto it = svc.find(port);
    return it != svc.end() ? it->second : "unknown";
}

std::string grab_banner(const std::string& ip, int port, int timeout_ms = 1500) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return "";

    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);

    connect(sock, (sockaddr*)&addr, sizeof(addr));

    fd_set wset;
    FD_ZERO(&wset);
    FD_SET(sock, &wset);
    timeval tv{ timeout_ms / 1000, (timeout_ms % 1000) * 1000 };
    int r = select(sock + 1, nullptr, &wset, nullptr, &tv);

    std::string banner;
    if (r > 0) {
        int err = 0; socklen_t len = sizeof(err);
        getsockopt(sock, SOL_SOCKET, SO_ERROR, &err, &len);
        if (err == 0) {
            if (port == 80 || port == 8080 || port == 443 || port == 8443) {
                std::string req = "HEAD / HTTP/1.0\r\nHost: " + ip + "\r\n\r\n";
                send(sock, req.c_str(), req.size(), 0);
            }
            fd_set rset;
            FD_ZERO(&rset);
            FD_SET(sock, &rset);
            timeval tv2{ 1, 0 };
            if (select(sock + 1, &rset, nullptr, nullptr, &tv2) > 0) {
                char buf[512] = {};
                int n = recv(sock, buf, sizeof(buf) - 1, 0);
                if (n > 0) {
                    banner = std::string(buf, n);
                    banner.erase(std::remove(banner.begin(), banner.end(), '\r'), banner.end());
                    if (banner.size() > 80) banner = banner.substr(0, 80) + "...";
                    for (auto& c : banner) if (c == '\n') c = ' ';
                }
            }
        }
    }
    close(sock);
    return banner;
}

bool scan_port(const std::string& ip, int port, int timeout_ms = 800) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return false;

    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);

    connect(sock, (sockaddr*)&addr, sizeof(addr));

    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(sock, &fds);
    timeval tv{ timeout_ms / 1000, (timeout_ms % 1000) * 1000 };
    bool open = false;

    if (select(sock + 1, nullptr, &fds, nullptr, &tv) > 0) {
        int err = 0; socklen_t len = sizeof(err);
        getsockopt(sock, SOL_SOCKET, SO_ERROR, &err, &len);
        open = (err == 0);
    }
    close(sock);
    return open;
}

void worker(const std::string& ip, const std::vector<int>& ports,
            int start, int end, bool do_banner) {
    for (int i = start; i < end; i++) {
        int p = ports[i];
        bool open = scan_port(ip, p);
        scanned++;
        if (open) {
            open_count++;
            std::string banner;
            if (do_banner) banner = grab_banner(ip, p);
            std::string svc = guess_service(p);

            std::lock_guard<std::mutex> lk(print_mutex);
            std::cout << GREEN << "  [+] " << RESET
                      << WHITE << std::to_string(p) << RESET
                      << GREY << "/tcp" << RESET
                      << "\t" << CYAN << svc << RESET;
            if (!banner.empty())
                std::cout << GREY << "  │  " << DIM << banner << RESET;
            std::cout << "\n";

            std::lock_guard<std::mutex> lk2(results_mutex);
            results.push_back({p, banner, svc});
        }
    }
}

std::string resolve(const std::string& host) {
    addrinfo hints{}, *res;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0) return "";
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &((sockaddr_in*)res->ai_addr)->sin_addr, ip, sizeof(ip));
    freeaddrinfo(res);
    return std::string(ip);
}

void print_banner() {
    std::cout << "\n"
        << MAGENTA << "  ░██████╗░██╗  ██╗  ░█████╗░░██████╗████████╗\n"
        << "  ██╔════╝░██║  ██║  ██╔══██╗██╔════╝╚══██╔══╝\n"
        << "  ██║░░██╗░███████║  ██║░░██║╚█████╗░░░░██║░░░\n"
        << "  ██║░░╚██╗██╔══██║  ██║░░██║░╚═══██╗░░░██║░░░\n"
        << "  ╚██████╔╝██║░░██║  ╚█████╔╝██████╔╝░░░██║░░░\n"
        << "  ░╚═════╝░╚═╝░░╚═╝  ░╚════╝░╚═════╝░░░░╚═╝░░░\n" << RESET
        << GREY   << "       ── ghost scanner v1.0 ── white hat only ──\n\n" << RESET;
}

void print_usage(const char* prog) {
    std::cout << YELLOW << "  Usage:\n" << RESET
        << "    " << prog << " <host> [options]\n\n"
        << "  Options:\n"
        << "    -p <ports>   Port range or list  (default: top100)\n"
        << "                 Examples: -p 1-1000  -p 22,80,443  -p 8080\n"
        << "    -t <n>       Threads             (default: 100)\n"
        << "    -b           Banner grabbing     (default: off)\n"
        << "    -h           Show this help\n\n"
        << "  Examples:\n"
        << "    " << prog << " scanme.nmap.org\n"
        << "    " << prog << " 192.168.1.1 -p 1-65535 -t 200 -b\n"
        << "    " << prog << " example.com -p 22,80,443,8080,3306 -b\n\n";
}

std::vector<int> top100() {
    return {21,22,23,25,53,80,110,111,135,139,143,443,445,993,995,
            1723,3306,3389,5900,8080,8443,8888,9090,9200,9300,
            27017,6379,5432,1521,1433,2181,11211,6443,10250,2375,2376,
            4848,7001,7002,8161,61616,5672,15672,4369,25672,
            2049,111,512,513,514,873,3128,8118,1080,1194,
            20,69,161,162,179,389,636,88,464,749,88,
            102,119,194,220,563,587,631,873,990,992,
            1234,1337,1433,1521,1723,2000,2082,2083,2086,2087,
            2095,2096,3000,3001,3128,4000,4040,4848,5000,5001,
            5601,6000,6001,6380,7000,7070,7474,8000,8001,8008,
            8009,8010,8020,8021,8022,8025,8080,8081,8082,8088};
}

std::vector<int> parse_ports(const std::string& spec) {
    std::vector<int> ports;
    auto dash = spec.find('-');
    if (dash != std::string::npos) {
        int lo = std::stoi(spec.substr(0, dash));
        int hi = std::stoi(spec.substr(dash + 1));
        for (int i = lo; i <= hi; i++) ports.push_back(i);
        return ports;
    }
    std::stringstream ss(spec);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        if (!tok.empty()) ports.push_back(std::stoi(tok));
    }
    return ports;
}

int main(int argc, char* argv[]) {
    print_banner();

    if (argc < 2) { print_usage(argv[0]); return 0; }

    std::string host;
    std::string port_spec;
    int num_threads = 100;
    bool do_banner  = false;

    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "-h") { print_usage(argv[0]); return 0; }
        else if (a == "-b") do_banner = true;
        else if (a == "-t" && i+1 < argc) { num_threads = std::stoi(argv[++i]); }
        else if (a == "-p" && i+1 < argc) { port_spec = argv[++i]; }
        else if (host.empty()) host = a;
    }

    if (host.empty()) { print_usage(argv[0]); return 1; }

    std::string ip = resolve(host);
    if (ip.empty()) {
        std::cerr << RED << "  [!] Cannot resolve: " << host << RESET << "\n";
        return 1;
    }

    std::vector<int> ports = port_spec.empty() ? top100() : parse_ports(port_spec);
    if (ports.empty()) { std::cerr << RED << "  [!] No ports to scan\n" << RESET; return 1; }

    auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    char tbuf[32]; std::strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));

    std::cout << CYAN << "  ┌─[ Target  ]" << RESET << " " << WHITE << host << RESET
              << (ip != host ? GREY + std::string(" (") + ip + ")" + RESET : "") << "\n"
              << CYAN << "  ├─[ Ports   ]" << RESET << " " << ports.size() << " ports\n"
              << CYAN << "  ├─[ Threads ]" << RESET << " " << num_threads << "\n"
              << CYAN << "  ├─[ Banner  ]" << RESET << " " << (do_banner ? "yes" : "no") << "\n"
              << CYAN << "  └─[ Time    ]" << RESET << " " << tbuf << "\n\n";

    std::cout << GREY << "  Scanning..." << RESET << "\n\n";

    auto t0 = std::chrono::steady_clock::now();

    int total = ports.size();
    int chunk = std::max(1, total / num_threads);
    std::vector<std::thread> threads;

    for (int i = 0; i < num_threads; i++) {
        int start = i * chunk;
        int end   = (i == num_threads - 1) ? total : start + chunk;
        if (start >= total) break;
        threads.emplace_back(worker, ip, std::cref(ports), start, end, do_banner);
    }
    for (auto& t : threads) t.join();

    auto t1 = std::chrono::steady_clock::now();
    double elapsed = std::chrono::duration<double>(t1 - t0).count();

    std::cout << "\n" << GREY << "  ─────────────────────────────────────────\n" << RESET;
    std::cout << WHITE << "  Scanned " << RESET << scanned.load() << " ports in "
              << YELLOW << std::to_string((int)elapsed) << "s" << RESET
              << "  │  " << GREEN << open_count.load() << " open" << RESET << "\n\n";

    return 0;
}
