// Prints the Qt version and the file the loader mapped QtCore from.
#include <QtCore/qglobal.h>
#include <dlfcn.h>
#include <cstdio>

int main() {
    Dl_info info{};
    if (!dladdr(reinterpret_cast<void *>(&qVersion), &info) || !info.dli_fname) {
        std::printf("dladdr failed\n");
        return 2;
    }
    std::printf("qVersion=%s\nQtCore=%s\n", qVersion(), info.dli_fname);
    return 0;
}
