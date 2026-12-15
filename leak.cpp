#include <fcntl.h>

#include <cerrno>
#include <cstring>
#include <iostream>

int main() {
    for (int i = 0;; ++i) {
        int fd = ::open("/etc/hostname", O_RDONLY);  // never closed: a leak
        if (fd < 0) {
            std::cout << "failed after " << i << " opens: " << std::strerror(errno) << '\n';
            return 1;
        }
    }
}
