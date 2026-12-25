#pragma once
#include <string>

const int DEFAULT_TIMEOUT_MS = 5000;

struct ExecutionResult {
    std::string output;  // stdout and stderr
    int status = 0;      // from waitpid()
    bool timedOut = false;
};

// Returns false if a system call failed. A timeout still returns true.
bool executeCommand(char* argv[], ExecutionResult& result, int timeoutMs = DEFAULT_TIMEOUT_MS);
