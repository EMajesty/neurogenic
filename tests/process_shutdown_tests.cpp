#include <chrono>
#include <csignal>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace {
void verify_signal(const char *executable, int signal) {
        const auto child = fork();
        if (child < 0)
            throw std::runtime_error("fork failed");
        if (child == 0) {
            // Do not inherit a workstation's persisted output preference.
            // Explicit null audio still exercises the real shutdown path.
            execl(executable, executable, "--headless", "--audio", "",
                  "--no-reopen-last", "--synth", "--run-for", "30",
                  static_cast<char *>(nullptr));
            _exit(127);
        }
        // Allow bounded control-thread startup to install sigaction handlers.
        std::this_thread::sleep_for(std::chrono::seconds(2));
        if (kill(child, signal) != 0)
            throw std::runtime_error("signal delivery failed");
        for (int attempt = 0; attempt < 100; ++attempt) {
            int status{};
            const auto result = waitpid(child, &status, WNOHANG);
            if (result == child) {
                if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
                    throw std::runtime_error("application did not shut down cleanly");
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        (void)kill(child, SIGKILL);
        (void)waitpid(child, nullptr, 0);
        throw std::runtime_error("application did not stop within five seconds");
}
} // namespace

int main(int argc, char **argv) {
    try {
        if (argc != 2)
            throw std::runtime_error("expected neurogenic executable path");
        verify_signal(argv[1], SIGINT);
        verify_signal(argv[1], SIGTERM);
        std::cout << "neurogenic.process-shutdown-tests.v1 passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "process shutdown test failed: " << error.what() << '\n';
        return 1;
    }
}
