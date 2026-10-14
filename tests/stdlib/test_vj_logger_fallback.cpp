#include <cstdio>
#include <cstdlib>
#include "test.h"

#include "vj/vj_logger.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

namespace {

struct StderrCapture {
    int saved_fd = -1;
    FILE* temp = nullptr;
};

bool begin_stderr_capture(StderrCapture* capture) {
    if (!capture) {
        return false;
    }
    capture->saved_fd = dup(STDERR_FILENO);
    if (capture->saved_fd < 0) {
        return false;
    }

    capture->temp = tmpfile();
    if (!capture->temp) {
        close(capture->saved_fd);
        capture->saved_fd = -1;
        return false;
    }

    fflush(stderr);
    if (dup2(fileno(capture->temp), STDERR_FILENO) < 0) {
        fclose(capture->temp);
        capture->temp = nullptr;
        close(capture->saved_fd);
        capture->saved_fd = -1;
        return false;
    }
    return true;
}

bool end_stderr_capture(StderrCapture* capture, char* buffer, size_t buffer_size) {
    if (!capture || !buffer || buffer_size == 0) {
        return false;
    }

    fflush(stderr);
    buffer[0] = '\0';

    if (capture->saved_fd >= 0) {
        dup2(capture->saved_fd, STDERR_FILENO);
        close(capture->saved_fd);
        capture->saved_fd = -1;
    }

    if (!capture->temp) {
        return false;
    }

    if (fseek(capture->temp, 0, SEEK_SET) != 0) std::abort();
    const size_t bytes_read = fread(buffer, 1, buffer_size - 1, capture->temp);
    buffer[bytes_read] = '\0';
    fclose(capture->temp);
    capture->temp = nullptr;
    return true;
}

}  // namespace

TEST(test_vj_logger_fallback_emits_info_by_default) {
    unsetenv("VJ_LOG_LEVEL"); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
    vj_log_shutdown();

    StderrCapture capture;
    ASSERT(begin_stderr_capture(&capture), "stderr capture should start");

    vj_log_info("fallback-info-message");
    vj_log_shutdown();

    char output[512];
    ASSERT(end_stderr_capture(&capture, output, sizeof(output)), "stderr capture should stop");
    ASSERT(strstr(output, "[vj][INFO]") != nullptr, "fallback output should include INFO level");
    ASSERT(strstr(output, "fallback-info-message") != nullptr,
           "fallback output should include the message");

    TEST_PASS();
}

TEST(test_vj_logger_fallback_honors_env_level) {
    setenv("VJ_LOG_LEVEL", "error", 1); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
    vj_log_shutdown();

    StderrCapture capture;
    ASSERT(begin_stderr_capture(&capture), "stderr capture should start");

    vj_log_debug("hidden-debug-message");
    vj_log_error("shown-error-message");
    vj_log_shutdown();

    char output[512];
    ASSERT(end_stderr_capture(&capture, output, sizeof(output)), "stderr capture should stop");
    ASSERT(strstr(output, "hidden-debug-message") == nullptr,
           "debug output should be filtered at error level");
    ASSERT(strstr(output, "[vj][ERROR]") != nullptr, "fallback output should include ERROR level");
    ASSERT(strstr(output, "shown-error-message") != nullptr,
           "error output should pass through fallback logger");

    unsetenv("VJ_LOG_LEVEL"); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
    vj_log_shutdown();

    TEST_PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("VJ Logger Fallback");

    RUN_TEST(test_vj_logger_fallback_emits_info_by_default);
    RUN_TEST(test_vj_logger_fallback_honors_env_level);

    TEST_SUITE_END();
}
