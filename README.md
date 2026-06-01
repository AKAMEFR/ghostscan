<div align="center">

```
  ░██████╗░██╗  ██╗  ░█████╗░░██████╗████████╗
  ██╔════╝░██║  ██║  ██╔══██╗██╔════╝╚══██╔══╝
  ██║░░██╗░███████║  ██║░░██║╚█████╗░░░░██║░░░
  ██║░░╚██╗██╔══██║  ██║░░██║░╚═══██╗░░░██║░░░
  ╚██████╔╝██║░░██║  ╚█████╔╝██████╔╝░░░██║░░░
  ░╚═════╝░╚═╝░░╚═╝  ░╚════╝░╚═════╝░░░░╚═╝░░░
```

**ghostscan** — fast multithreaded port scanner & banner grabber

![C++17](https://img.shields.io/badge/C++-17-00599C?style=flat-square&logo=cplusplus)
![License](https://img.shields.io/badge/license-MIT-green?style=flat-square)
![Platform](https://img.shields.io/badge/platform-Linux%20%7C%20macOS-lightgrey?style=flat-square)
![White Hat](https://img.shields.io/badge/white%20hat-only-blueviolet?style=flat-square)

</div>

---

## Features

- **TCP port scan** — fast non-blocking connect with configurable timeout
- **Banner grabbing** — grab service banners (HTTP, SSH, FTP, Redis, etc.)
- **Service detection** — fingerprints 30+ well-known services by port
- **Multithreaded** — up to 500+ threads, scans 65k ports in seconds
- **Top 100 defaults** — sensible default port list, no config needed
- **Zero dependencies** — pure POSIX, no external libs

---

## Build

```bash
git clone https://github.com/yourname/ghostscan
cd ghostscan
make
```

Or manually:

```bash
g++ -std=c++17 -O2 -pthread -o ghostscan ghostscan.cpp
```

---

## Usage

```
ghostscan <host> [options]

Options:
  -p <ports>   Port range or list  (default: top100)
               Examples: -p 1-1000  -p 22,80,443  -p 8080
  -t <n>       Threads             (default: 100)
  -b           Banner grabbing     (default: off)
  -h           Show help
```

### Examples

```bash
# Quick scan top 100 ports
./ghostscan scanme.nmap.org

# Full range with banner grabbing
./ghostscan 192.168.1.1 -p 1-65535 -t 300 -b

# Specific ports only
./ghostscan example.com -p 22,80,443,8080,3306,6379 -b
```

### Output

```
  ┌─[ Target  ] scanme.nmap.org (45.33.32.156)
  ├─[ Ports   ] 100 ports
  ├─[ Threads ] 100
  ├─[ Banner  ] yes
  └─[ Time    ] 2024-01-15 14:32:01

  [+] 22/tcp    SSH     │  SSH-2.0-OpenSSH_6.6.1p1 Ubuntu...
  [+] 80/tcp    HTTP    │  HTTP/1.1 200 OK Server: Apache...

  Scanned 100 ports in 2s  │  2 open
```

---

## Disclaimer

> **For authorized testing only.** Only scan systems you own or have explicit written permission to test. Unauthorized port scanning may be illegal in your country.

---

<div align="center">
<sub>built with ♥ for the white hat community</sub>
</div>
