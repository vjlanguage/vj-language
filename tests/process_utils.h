#ifndef VJ_TEST_PROCESS_UTILS_H
#define VJ_TEST_PROCESS_UTILS_H

#include <cstdlib>
#include <string>
#include <vector>

#ifdef _WIN32
#include <process.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern "C" char** environ;
#endif

inline bool vj_test_run_process(const char* executable, char* const argv[]) {
#ifdef _WIN32
    return _spawnvp(_P_WAIT, executable, argv) == 0;
#else
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) {
        return false;
    }
    if (posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0) !=
        0) {
        posix_spawn_file_actions_destroy(&actions);
        return false;
    }

    pid_t pid = 0;
    int const spawn_result = posix_spawnp(&pid, executable, &actions, nullptr, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    if (spawn_result != 0) {
        return false;
    }

    int status = 0;
    return waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

inline bool vj_test_run_process_in_directory(const char* executable, char* const argv[],
                                             const char* directory, const char* stdout_path,
                                             const char* registry_url, bool minimal_environment) {
#ifdef _WIN32
    (void)directory;
    (void)stdout_path;
    (void)registry_url;
    (void)minimal_environment;
    return _spawnvp(_P_WAIT, executable, argv) == 0;
#else
    std::vector<std::string> environment_storage;
    if (minimal_environment) {
        const char* path = std::getenv("PATH");
        environment_storage.emplace_back(std::string("PATH=") + (path ? path : ""));
    } else {
        for (char** entry = environ; entry != nullptr && *entry != nullptr; ++entry) {
            environment_storage.emplace_back(*entry);
        }
    }
    if (registry_url != nullptr) {
        std::string const value = std::string("VJPM_REGISTRY=") + registry_url;
        bool replaced = false;
        for (std::string& entry : environment_storage) {
            if (entry.rfind("VJPM_REGISTRY=", 0) == 0) {
                entry = value;
                replaced = true;
                break;
            }
        }
        if (!replaced) environment_storage.push_back(value);
    }
    std::vector<char*> environment;
    environment.reserve(environment_storage.size() + 1);
    for (std::string& entry : environment_storage) {
        environment.push_back(entry.data());
    }
    environment.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) return false;
    bool actions_ready = true;
#if defined(__APPLE__) || defined(__linux__)
    actions_ready = posix_spawn_file_actions_addchdir_np(&actions, directory) == 0;
#endif
    if (actions_ready && stdout_path != nullptr) {
        actions_ready = posix_spawn_file_actions_addopen(
                            &actions, STDOUT_FILENO, stdout_path, O_WRONLY | O_CREAT | O_TRUNC,
                            0644) == 0;
    }
    if (actions_ready) {
        actions_ready = posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null",
                                                         O_WRONLY, 0) == 0;
    }
    if (!actions_ready) {
        posix_spawn_file_actions_destroy(&actions);
        return false;
    }

    pid_t pid = 0;
    int const spawn_result = posix_spawnp(&pid, executable, &actions, nullptr, argv,
                                          environment.data());
    posix_spawn_file_actions_destroy(&actions);
    if (spawn_result != 0) return false;
    int status = 0;
    return waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

#endif
