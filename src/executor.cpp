#include "executor.h"
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
#include <chrono>
#include <cstdio>
using namespace std;

using TimePoint = chrono::steady_clock::time_point;

enum class WaitResult { Finished, TimedOut, Failed };

// Milliseconds left until the deadline, 0 if it has passed
static int millisecondsLeft(TimePoint deadline){
    TimePoint now = chrono::steady_clock::now();
    if (now >= deadline) return 0;
    // duration_cast rounds down
    return chrono::duration_cast<chrono::milliseconds>(deadline - now).count() + 1;
}

static void runChild(char* argv[], int readEnd, int writeEnd){
    close(readEnd);

    // own process group, so a timeout can kill everything the command started
    if (setpgid(0, 0) == -1){
        perror("setpgid");
        _exit(1);
    }

    if (dup2(writeEnd, STDOUT_FILENO) == -1 || dup2(writeEnd, STDERR_FILENO) == -1){
        perror("dup2");
        _exit(1);
    }
    if (writeEnd != STDOUT_FILENO && writeEnd != STDERR_FILENO) close(writeEnd);

    execvp(argv[0], argv);
    // this region only runs if exec fails
    perror("execvp failed");
    _exit(1);
}

// Reads until the pipe is closed or the deadline passes
static WaitResult readOutput(int readEnd, string& output, TimePoint deadline){
    char buf[4096];
    while (millisecondsLeft(deadline) > 0){
        pollfd waitFor;
        waitFor.fd = readEnd;
        waitFor.events = POLLIN;
        int ready = poll(&waitFor, 1, millisecondsLeft(deadline));
        if (ready == -1){
            if (errno == EINTR) continue;
            perror("poll");
            return WaitResult::Failed;
        }
        if (ready == 0) continue;

        ssize_t n = read(readEnd, buf, sizeof(buf));
        if (n == -1){
            if (errno == EINTR || errno == EAGAIN) continue;
            perror("read");
            return WaitResult::Failed;
        }
        if (n == 0) return WaitResult::Finished;  // EOF
        output.append(buf, n);
    }
    return WaitResult::TimedOut;
}

// Waits until the child exits or the deadline passes
static WaitResult waitForExit(pid_t pid, int& status, TimePoint deadline){
    while (millisecondsLeft(deadline) > 0){
        pid_t finished = waitpid(pid, &status, WNOHANG);
        if (finished == pid) return WaitResult::Finished;
        if (finished == -1 && errno != EINTR){
            perror("waitpid");
            return WaitResult::Failed;
        }
        usleep(2000);
    }
    return WaitResult::TimedOut;
}

// Kills the process group and reaps the child
static bool killCommand(pid_t pid, int& status){
    // the group may not exist yet, so fall back to the child
    if (kill(-pid, SIGKILL) == -1 && kill(pid, SIGKILL) == -1){
        perror("kill");
        return false;
    }
    while (waitpid(pid, &status, 0) == -1){
        if (errno == EINTR) continue;
        perror("waitpid");
        return false;
    }
    return true;
}

bool executeCommand(char* argv[], ExecutionResult& result, int timeoutMs){
    result = ExecutionResult();

    int fd[2];
    if (pipe(fd) == -1){
        perror("pipe");
        return false;
    }
    int readEnd = fd[0];
    int writeEnd = fd[1];

    if (fcntl(readEnd, F_SETFL, O_NONBLOCK) == -1){
        perror("fcntl");
        close(readEnd);
        close(writeEnd);
        return false;
    }

    TimePoint deadline = chrono::steady_clock::now() + chrono::milliseconds(timeoutMs);
    pid_t pid = fork();
    if (pid == -1){
        perror("fork");
        close(readEnd);
        close(writeEnd);
        return false;
    }
    if (pid == 0){
        runChild(argv, readEnd, writeEnd);  // never returns
    }
    close(writeEnd);

    // the child can close its output and keep running, so both waits need the deadline
    WaitResult waitResult = readOutput(readEnd, result.output, deadline);
    if (waitResult == WaitResult::Finished){
        waitResult = waitForExit(pid, result.status, deadline);
    }

    if (waitResult != WaitResult::Finished){
        if (!killCommand(pid, result.status)) waitResult = WaitResult::Failed;
    }

    // close after the kill, otherwise the child could die from SIGPIPE first
    close(readEnd);

    result.timedOut = (waitResult == WaitResult::TimedOut);
    return waitResult != WaitResult::Failed;
}
