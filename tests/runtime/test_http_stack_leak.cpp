#include "test.h"

#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <spawn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/_endian.h>
#include <sys/_types/_socklen_t.h>
#include <sys/_types/_pid_t.h>
#include <sys/fcntl.h>
#include <sys/socket.h>
#include <sys/unistd.h>
#include <sys/syslimits.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

#define TEST_REQUEST_COUNT 1500
#define TEST_READY_RETRIES 600
#define TEST_READY_DELAY_US 100000

static int find_free_port(void) {
    int const sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        return -1;
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        close(sock);
        return -1;
    }
    socklen_t len = sizeof(addr);
    if (getsockname(sock, (struct sockaddr*)&addr, &len) < 0) {
        close(sock);
        return -1;
    }
    int const port = ntohs(addr.sin_port);
    close(sock);
    return port;
}

static bool write_test_server(const char* path, int port) {
    char source[2048];
    int const source_len =
        snprintf(source, sizeof(source),
                 "import * as net from \"std/net\";\n"
                 "import * as json from \"std/json\";\n"
                 "import { Option } from \"std/result\";\n"
                 "\n"
                 "func main() {\n"
                 "    let server = net.listen(\"http://0.0.0.0:%d\");\n"
                 "    if server < 0 {\n"
                 "        print(\"listen failed\");\n"
                 "        return;\n"
                 "    }\n"
                 "\n"
                 "    mut tick = 0;\n"
                 "    while tick >= 0 {\n"
                 "        let eventResult = net.serverPoll(server, 100);\n"
                 "        if match eventResult {\n"
                 "            Option::Some(_) => true,\n"
                 "            _ => false,\n"
                 "        } {\n"
                 "            let event = match eventResult {\n"
                 "                Option::Some(value) => value,\n"
                 "                _ => \"\",\n"
                 "            };\n"
                 "            let parsedEvent = json.parseObject(event);\n"
                 "            tick = tick + json.readObjectInt(parsedEvent, \"never\");\n"
                 "            if json.readObjectString(parsedEvent, \"type\") == \"http\" {\n"
                 "                let connId = json.readObjectInt(parsedEvent, \"conn\");\n"
                 "                net.serverReply(server, connId, 200, \"Content-Type: "
                 "application/json\\r\\n\", \"{\\\"status\\\":\\\"ok\\\"}\");\n"
                 "            }\n"
                 "        }\n"
                 "    }\n"
                 "}\n"
                 "\n"
                 "main();\n",
                 port);
    if (source_len <= 0 || (size_t)source_len >= sizeof(source)) {
        return false;
    }

    FILE* file = fopen(path, "w");
    if (!file) {
        return false;
    }

    size_t const written = fwrite(source, 1, (size_t)source_len, file);
    fclose(file);
    return written == (size_t)source_len;
}

static const char* find_curl_binary(void) {
    if (access("/usr/bin/curl", X_OK) == 0) {
        return "/usr/bin/curl";
    }
    if (access("/bin/curl", X_OK) == 0) {
        return "/bin/curl";
    }
    return nullptr;
}

static bool http_health_check(const char* curl_binary, int port, char* body, size_t body_size) {
    int output_pipe[2];
    if (pipe(output_pipe) != 0) {
        return false;
    }

    char url[64];
    snprintf(url, sizeof(url), "http://127.0.0.1:%d/health", port);
    char* const argv[] = {const_cast<char*>(curl_binary), const_cast<char*>("-s"),
                           const_cast<char*>("--max-time"), const_cast<char*>("0.5"),
                           url, nullptr};
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) {
        close(output_pipe[0]);
        close(output_pipe[1]);
        return false;
    }
    bool const actions_ready =
        posix_spawn_file_actions_adddup2(&actions, output_pipe[1], STDOUT_FILENO) == 0 &&
        posix_spawn_file_actions_addclose(&actions, output_pipe[0]) == 0 &&
        posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0) == 0;
    if (!actions_ready) {
        close(output_pipe[0]);
        close(output_pipe[1]);
        posix_spawn_file_actions_destroy(&actions);
        return false;
    }

    pid_t child = 0;
    int const spawn_result = posix_spawn(&child, curl_binary, &actions, nullptr, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    close(output_pipe[1]);
    if (spawn_result != 0) {
        close(output_pipe[0]);
        return false;
    }

    size_t total = 0;
    body[0] = '\0';
    while (total + 1 < body_size) {
        auto const chunk = read(output_pipe[0], body + total, body_size - total - 1);
        if (chunk <= 0) {
            break;
        }
        total += static_cast<size_t>(chunk);
    }
    close(output_pipe[0]);
    body[total] = '\0';

    int status = 0;
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return false;
    }

    return strcmp(body, "{\"status\":\"ok\"}") == 0;
}

static bool file_contains(const char* path, const char* needle) {
    if (!path || !needle) {
        return false;
    }

    FILE* f = fopen(path, "r");
    if (!f) {
        return false;
    }

    char buf[4096];
    size_t const n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';

    return strstr(buf, needle) != nullptr;
}

static bool wait_for_server_ready(pid_t server_pid, const char* curl_binary, int port,
                                  const char* log_path, char* failure_reason,
                                  size_t failure_reason_size) {
    char body[128];

    for (int attempt = 0; attempt < TEST_READY_RETRIES; ++attempt) {
        int status = 0;
        pid_t const waited = waitpid(server_pid, &status, WNOHANG);
        if (waited == server_pid) {
            if (WIFEXITED(status) && WEXITSTATUS(status) == 0 &&
                file_contains(log_path, "listen failed")) {
                snprintf(failure_reason, failure_reason_size,
                         "NET_BACKEND_DISABLED");
            } else if (WIFEXITED(status)) {
                snprintf(failure_reason, failure_reason_size,
                         "server exited during startup with code %d", WEXITSTATUS(status));
            } else if (WIFSIGNALED(status)) {
                snprintf(failure_reason, failure_reason_size,
                         "server exited during startup from signal %d", WTERMSIG(status));
            } else {
                snprintf(failure_reason, failure_reason_size,
                         "server exited during startup with unknown status");
            }
            return false;
        }

        if (http_health_check(curl_binary, port, body, sizeof(body))) {
            return true;
        }

        usleep(TEST_READY_DELAY_US);
    }

    return false;
}

static void stop_server(pid_t server_pid) {
    if (server_pid <= 0) {
        return;
    }

    kill(server_pid, SIGTERM);
    waitpid(server_pid, nullptr, 0);
}

static void cleanup_test_artifacts(pid_t server_pid, const char* script_path, const char* log_path) {
    if (server_pid > 0) {
        stop_server(server_pid);
    }
    if (script_path && script_path[0] != '\0') {
        unlink(script_path);
    }
    if (log_path && log_path[0] != '\0') {
        unlink(log_path);
    }
}

struct HttpTestProcess {
    char script_path[256]{};
    char log_path[256]{};
    char vj_path[PATH_MAX]{};
    const char* curl_binary = nullptr;
    int port = 0;
    pid_t server_pid = 0;
};

static bool start_http_test_server(HttpTestProcess* process, char* failure_reason,
                                   size_t failure_reason_size, bool* backend_disabled) {
    process->port = find_free_port();
    if (process->port <= 0) {
        snprintf(failure_reason, failure_reason_size, "should find a free port for HTTP server");
        return false;
    }
    process->curl_binary = find_curl_binary();
    if (process->curl_binary == nullptr || getcwd(process->vj_path, sizeof(process->vj_path)) == nullptr) {
        snprintf(failure_reason, failure_reason_size, "curl and repository root should be available");
        return false;
    }
    const char* artifact_root = std::getenv("VJ_ARTIFACT_ROOT");
    if (artifact_root == nullptr ||
        snprintf(process->vj_path, sizeof(process->vj_path), "%s/bin/vj", artifact_root) >=
        static_cast<int>(sizeof(process->vj_path))) {
        snprintf(failure_reason, failure_reason_size,
                 "VJ_ARTIFACT_ROOT should name the isolated vj artifact namespace");
        return false;
    }

    snprintf(process->script_path, sizeof(process->script_path), "/tmp/vj_http_stack_leak_%d.vj",
             static_cast<int>(getpid()));
    snprintf(process->log_path, sizeof(process->log_path), "/tmp/vj_http_stack_leak_%d.log",
             static_cast<int>(getpid()));
    if (!write_test_server(process->script_path, process->port)) {
        snprintf(failure_reason, failure_reason_size, "should write temporary VJ HTTP server");
        return false;
    }

    posix_spawn_file_actions_t file_actions;
    if (posix_spawn_file_actions_init(&file_actions) != 0 ||
        posix_spawn_file_actions_addopen(&file_actions, STDOUT_FILENO, process->log_path,
                                         O_WRONLY | O_CREAT | O_TRUNC, 0644) != 0 ||
        posix_spawn_file_actions_addopen(&file_actions, STDERR_FILENO, process->log_path,
                                         O_WRONLY | O_CREAT | O_APPEND, 0644) != 0) {
        snprintf(failure_reason, failure_reason_size, "should initialize server output redirection");
        posix_spawn_file_actions_destroy(&file_actions);
        return false;
    }
    char run_arg[] = "run";
    char* const argv[] = {process->vj_path, run_arg, process->script_path, nullptr};
    int const spawn_result = posix_spawn(&process->server_pid, process->vj_path, &file_actions,
                                         nullptr, argv, environ);
    posix_spawn_file_actions_destroy(&file_actions);
    if (spawn_result != 0) {
        snprintf(failure_reason, failure_reason_size, "should spawn VJ HTTP server");
        return false;
    }
    if (wait_for_server_ready(process->server_pid, process->curl_binary, process->port,
                              process->log_path, failure_reason, failure_reason_size)) {
        return true;
    }
    if (strcmp(failure_reason, "NET_BACKEND_DISABLED") == 0) {
        *backend_disabled = true;
    }
    return false;
}

static bool run_health_stress(pid_t server_pid, const char* curl_binary, int port,
                              char* body, size_t body_size, char* failure_reason,
                              size_t failure_reason_size) {
    for (int i = 0; i < TEST_REQUEST_COUNT; ++i) {
        if (!http_health_check(curl_binary, port, body, body_size)) {
            snprintf(failure_reason, failure_reason_size,
                     "health endpoint should keep returning JSON ok during stress (request %d)",
                     i + 1);
            return false;
        }

        int status = 0;
        pid_t const waited = waitpid(server_pid, &status, WNOHANG);
        if (waited == 0) {
            continue;
        }
        if (waited == server_pid && WIFEXITED(status)) {
            snprintf(failure_reason, failure_reason_size,
                     "server exited during stress with code %d", WEXITSTATUS(status));
        } else if (waited == server_pid && WIFSIGNALED(status)) {
            snprintf(failure_reason, failure_reason_size,
                     "server exited during stress from signal %d", WTERMSIG(status));
        } else {
            snprintf(failure_reason, failure_reason_size,
                     "server process should remain alive during HTTP stress");
        }
        return false;
    }
    if (!http_health_check(curl_binary, port, body, body_size)) {
        snprintf(failure_reason, failure_reason_size,
                 "health endpoint should still respond after stress loop");
        return false;
    }
    return true;
}

TEST(http_server_survives_repeated_health_requests) {
#ifdef _WIN32
    ASSERT(true, "HTTP regression test skipped on Windows");
#else
    HttpTestProcess process;
    char body[128] = {};
    char failure_reason[256] = {};
    bool ok = false;
    bool backend_disabled = false;
    if (!start_http_test_server(&process, failure_reason, sizeof(failure_reason), &backend_disabled)) {
        cleanup_test_artifacts(process.server_pid, process.script_path, process.log_path);
        if (backend_disabled) {
            ASSERT(true, "HTTP regression test skipped: network backend disabled");
        } else {
            ASSERT(false, failure_reason[0] != '\0' ? failure_reason : "server should become ready");
        }
        return;
    }

    ok = run_health_stress(process.server_pid, process.curl_binary, process.port, body, sizeof(body),
                           failure_reason, sizeof(failure_reason));

    cleanup_test_artifacts(process.server_pid, process.script_path, process.log_path);
    ASSERT(ok, failure_reason[0] != '\0' ? failure_reason : "HTTP regression test should complete successfully");
#endif
}

int main(void) {
    TEST_BEGIN();
    TEST_RUN(http_server_survives_repeated_health_requests);
    TEST_END();
}
