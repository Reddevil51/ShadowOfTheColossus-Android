// bbport: GPU-side assertion failures stop the port with exit code 23.
#include "common/assert.h"
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include "common/assert_scope.h"
#include "common/logging/log.h"

#ifdef __ANDROID__
#include <pthread.h>
#endif

// rp6 beta 8: waits until the log is on disk (main.cpp).
extern "C" void sotc_log_drain(void) __attribute__((weak));

thread_local bool Common::g_assert_throws = false;

void assert_fail_impl() {
    if (Common::g_assert_throws) {
        throw Common::AssertFailure{};
    }
    std::fflush(stdout);
    std::fputs("STOP: GPU library assertion failed (see GPU log above)\n", stderr);
#ifdef __ANDROID__
    char thread[32] = "?";
    pthread_getname_np(pthread_self(), thread, sizeof(thread));
    std::fprintf(stderr, "STOP: thread '%s', exit code 23\n", thread);
#endif
    if (sotc_log_drain) {
        sotc_log_drain();
    }
    std::_Exit(23);
}

[[noreturn]] void unreachable_impl() {
    assert_fail_impl();
    throw std::runtime_error("Unreachable code");
}

void assert_fail_debug_msg(const char* msg) {
    LOG_CRITICAL(Debug, "Assertion Failed!\n{}", msg);
    assert_fail_impl();
}
