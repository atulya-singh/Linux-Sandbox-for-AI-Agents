#include "executor.h"
#include <fcntl.h>
#include <signal.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <iostream>
using namespace std;

static bool allPassed = true;

static void check(bool passed, string description){
    if (passed) return;
    cerr << "FAILED: " << description << '\n';
    allPassed = false;
}

static ExecutionResult runShell(string script, int timeoutMs = DEFAULT_TIMEOUT_MS){
    string shell = "sh";
    string option = "-c";
    char* argv[] = {shell.data(), option.data(), script.data(), nullptr};
    ExecutionResult result;
    check(executeCommand(argv, result, timeoutMs), "executeCommand should return true");
    return result;
}

static void checkExitCode(ExecutionResult result, int expected){
    check(!result.timedOut, "command should not time out");
    check(WIFEXITED(result.status), "command should exit normally");
    check(WEXITSTATUS(result.status) == expected, "exit code should be " + to_string(expected));
}

static void checkTimedOut(ExecutionResult result){
    check(result.timedOut, "command should time out");
    check(WIFSIGNALED(result.status) && WTERMSIG(result.status) == SIGKILL,
          "command should be killed with SIGKILL");
}

static long long nowMs(){
    auto now = chrono::steady_clock::now().time_since_epoch();
    return chrono::duration_cast<chrono::milliseconds>(now).count();
}

static void testSuccess(){
    ExecutionResult result = runShell("echo out; echo err >&2");
    checkExitCode(result, 0);
    check(result.output == "out\nerr\n", "stdout and stderr should both be captured");

    checkExitCode(runShell("exit 3"), 3);
}

static void testUnknownCommand(){
    string name = "no-such-command-exists";
    char* argv[] = {name.data(), nullptr};
    ExecutionResult result;
    check(executeCommand(argv, result), "executeCommand should return true");
    checkExitCode(result, 1);
    check(result.output.find("execvp failed") != string::npos, "exec error should be captured");
}

static void testTimeout(){
    long long start = nowMs();
    ExecutionResult result = runShell("echo before; sleep 30; echo after", 500);
    long long elapsed = nowMs() - start;

    checkTimedOut(result);
    check(result.output == "before\n", "output from before the timeout should be kept");
    check(elapsed >= 499 && elapsed < 3000, "should stop after about 500 ms");
}

static void testDefaultTimeout(){
    long long start = nowMs();
    ExecutionResult result = runShell("sleep 30");
    long long elapsed = nowMs() - start;

    checkTimedOut(result);
    check(elapsed >= 4999 && elapsed < 8000, "should stop after about 5 seconds");
}

// exec >&- 2>&- closes stdout and stderr
static void testClosedOutput(){
    ExecutionResult slow = runShell("echo hi; exec >&- 2>&-; sleep 30", 500);
    checkTimedOut(slow);
    check(slow.output == "hi\n", "output from before closing should be kept");

    checkExitCode(runShell("exec >&- 2>&-; sleep 0.2; exit 7"), 7);
}

static void testLargeOutput(){
    ExecutionResult result = runShell("head -c 5000000 /dev/zero");
    checkExitCode(result, 0);
    check(result.output.size() == 5000000, "all 5,000,000 bytes should be captured");
}

static void testEndlessOutput(){
    ExecutionResult result = runShell("while true; do echo x; done", 300);
    checkTimedOut(result);
    check(!result.output.empty(), "some output should be captured");
}

// The file only appears if the background process survives the timeout
static void testBackgroundProcessIsKilled(){
    const char* file = "background_process_survived.txt";
    remove(file);
    checkTimedOut(runShell("(sleep 1; touch background_process_survived.txt) & wait", 300));
    usleep(1500 * 1000);
    check(access(file, F_OK) == -1, "background process should be killed too");
    remove(file);
}

static int countOpenFiles(){
    int count = 0;
    for (int fd = 0; fd < 256; fd++){
        if (fcntl(fd, F_GETFD) != -1) count++;
    }
    return count;
}

static void testNothingLeftBehind(){
    int openBefore = countOpenFiles();
    runShell("echo hi");
    runShell("sleep 30", 300);
    check(countOpenFiles() == openBefore, "all file descriptors should be closed");

    // ECHILD means no children, not even zombies
    check(waitpid(-1, nullptr, WNOHANG) == -1 && errno == ECHILD, "no child should be left");
}

static void ignoreAlarm(int){}

// SIGALRM every 5 ms makes system calls fail with EINTR
static void testInterruptedSystemCalls(){
    struct sigaction action = {};
    action.sa_handler = ignoreAlarm;
    sigaction(SIGALRM, &action, nullptr);
    itimerval every5ms = {{0, 5000}, {0, 5000}};
    setitimer(ITIMER_REAL, &every5ms, nullptr);

    ExecutionResult finished = runShell("echo a; sleep 0.3; echo b");
    checkExitCode(finished, 0);
    check(finished.output == "a\nb\n", "all output should be captured");
    checkTimedOut(runShell("sleep 30", 300));

    itimerval off = {};
    setitimer(ITIMER_REAL, &off, nullptr);
}

int main(int argc, char* argv[]){
    string name = argc > 1 ? argv[1] : "";
    if (name == "Success") testSuccess();
    else if (name == "UnknownCommand") testUnknownCommand();
    else if (name == "Timeout") testTimeout();
    else if (name == "DefaultTimeout") testDefaultTimeout();
    else if (name == "ClosedOutput") testClosedOutput();
    else if (name == "LargeOutput") testLargeOutput();
    else if (name == "EndlessOutput") testEndlessOutput();
    else if (name == "BackgroundProcessIsKilled") testBackgroundProcessIsKilled();
    else if (name == "NothingLeftBehind") testNothingLeftBehind();
    else if (name == "InterruptedSystemCalls") testInterruptedSystemCalls();
    else {
        cerr << "Usage: " << argv[0] << " <test name>" << '\n';
        return 1;
    }
    return allPassed ? 0 : 1;
}
